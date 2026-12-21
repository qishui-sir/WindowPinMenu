#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <strsafe.h>
#include <unordered_map>
#include <vector>
#include <string>
#include <cwchar>
#include <algorithm>

// A per-user title bar menu extension. No DLLs are loaded into other processes.
namespace {
constexpr wchar_t cls[] = L"WindowPinMenuHost.3CA3E7AF";
constexpr wchar_t preferences[] = L"Software\\WindowPinMenu\\Preferences";
bool english = false;
PCWSTR tr(PCWSTR zh, PCWSTR en) { return english ? en : zh; }
PCWSTR appName() { return tr(L"窗口置顶", L"WindowPinMenu"); }
void loadLanguage() {
    wchar_t value[16] = {};
    DWORD bytes = sizeof(value);
    if (RegGetValueW(HKEY_CURRENT_USER, preferences, L"Language", RRF_RT_REG_SZ, nullptr, value, &bytes) == ERROR_SUCCESS)
        english = !wcscmp(value, L"en");
    else
        english = PRIMARYLANGID(GetUserDefaultUILanguage()) != LANG_CHINESE;
}
// Keep the 2.0 startup link across patch upgrades (also used by MSI RemoveFile).
constexpr wchar_t linkName[] = L"窗口置顶 2.0 - WindowPinMenu.lnk";
constexpr UINT command = 0xBA90; // User-defined WM_SYSCOMMAND, low four bits clear
constexpr ULONG_PTR mark = 0x57504D31;
constexpr UINT trayMessage = WM_APP + 1;
constexpr UINT openPanel = WM_APP + 2, changePin = WM_APP + 3, lockOrder = WM_APP + 4;
constexpr UINT orderChanged = WM_APP + 5, panelVersion = WM_APP + 6, language = WM_APP + 7;
constexpr UINT saveTimer = 82, enforceTimer = 83;
constexpr wchar_t panelProp[] = L"WindowPinMenu.Panel.3CA3E7AF";
bool locked = false, resaving = false;
std::vector<HWND> ranking;
HWND host = nullptr;
void saveSoon() {
    if (!locked) return;
    resaving = true;
    SetTimer(host, saveTimer, 200, nullptr);
}
constexpr UINT hotkeyId = 15;
constexpr UINT checkTimer = 80;
constexpr UINT laterTimer = 81;
constexpr UINT iconId = 101;
constexpr UINT trayId = 1;
constexpr DWORD topFlag = WS_EX_TOPMOST;

HINSTANCE instance = nullptr;
UINT taskbarCreated = 0;
HICON trayIcon = nullptr;
bool hotkey = false, quitting = false;
std::wstring exePath, startupPath;
HWINEVENTHOOK hooks[3] = {};
struct Identity {
    DWORD pid = 0, tid = 0;
    explicit Identity(HWND w) { tid = GetWindowThreadProcessId(w, &pid); }
    bool matches(HWND w) const {
        Identity other(w);
        return tid && tid == other.tid && pid == other.pid;
    }
};
struct Entry {
    Identity owner;
    HMENU menu = nullptr;
    bool madeCopy = false;
    bool ours = false;
    int wanted = -1;
    ULONGLONG deadline = 0;
    explicit Entry(HWND w) : owner(w) {}
};
struct Popup {
    HWND window;
    HMENU menu;
    DWORD thread;
};
std::unordered_map<HWND, Entry> entries;
std::unordered_map<HWND, Popup> popups;
std::unordered_map<DWORD, HWND> activeMenus;

void notify(PCWSTR text) {
    NOTIFYICONDATA data = {};
    data.cbSize = sizeof(data);
    data.hWnd = host;
    data.uID = trayId;
    data.uFlags = NIF_INFO;
    data.dwInfoFlags = NIIF_INFO | NIIF_NOSOUND;
    StringCchCopy(data.szInfoTitle, ARRAYSIZE(data.szInfoTitle), appName());
    StringCchCopy(data.szInfo, ARRAYSIZE(data.szInfo), text);
    Shell_NotifyIcon(NIM_MODIFY, &data);
}
bool inStartup() {
    return !startupPath.empty() && GetFileAttributes(startupPath.c_str()) != INVALID_FILE_ATTRIBUTES;
}
bool configureStartup(bool enabled) {
    if (startupPath.empty()) return false;
    if (!enabled) return !inStartup() || DeleteFile(startupPath.c_str());
    IShellLinkW* link = nullptr;
    HRESULT status = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link));
    if (FAILED(status)) return false;
    status = link->SetPath(exePath.c_str());
    if (SUCCEEDED(status)) status = link->SetDescription(tr(L"为窗口标题栏右键菜单添加“置顶”", L"Add Always on Top to title bar menus"));
    if (SUCCEEDED(status)) status = link->SetIconLocation(exePath.c_str(), 0);
    IPersistFile* file = nullptr;
    if (SUCCEEDED(status)) status = link->QueryInterface(IID_PPV_ARGS(&file));
    if (SUCCEEDED(status)) {
        status = file->Save(startupPath.c_str(), TRUE);
        file->Release();
    }
    link->Release();
    return SUCCEEDED(status) && inStartup();
}
bool isTop(HWND w) { return (GetWindowLong(w, GWL_EXSTYLE) & topFlag) != 0; }
bool canPin(HWND w) {
    if (!w || w == host || !IsWindowVisible(w) || GetProp(w,panelProp) || w == GetShellWindow() ||
        w == GetDesktopWindow() || GetAncestor(w, GA_ROOT) != w) return false;
    DWORD pid;
    if (!GetWindowThreadProcessId(w, &pid) || pid == GetCurrentProcessId()) return false;
    if (GetWindowLong(w, GWL_STYLE) & WS_CHILD) return false;
    wchar_t name[96] = {};
    if (!GetClassName(w, name, ARRAYSIZE(name))) return false;
    for (PCWSTR ignore : {L"Shell_TrayWnd",L"Shell_SecondaryTrayWnd",L"Progman",L"WorkerW",
                         L"#32768",L"tooltips_class32",L"TaskListThumbnailWnd",L"Windows.UI.Core.CoreWindow"}) {
        if (!wcscmp(name, ignore)) return false;
    }
    return true;
}
// Only touch our own entry, even after an application rebuilds its menu.
bool isOurs(HMENU m) {
    MENUITEMINFO info = {sizeof(info)};
    info.fMask = MIIM_DATA;
    return m && GetMenuItemInfo(m, command, FALSE, &info) && info.dwItemData == mark;
}
void syncCheck(HMENU m, bool on) {
    MENUITEMINFO info = {sizeof(info)};
    info.fMask = MIIM_DATA | MIIM_STATE;
    if (m && GetMenuItemInfo(m, command, FALSE, &info) && info.dwItemData == mark &&
        ((info.fState & MFS_CHECKED) != 0) != on)
        CheckMenuItem(m, command, MF_BYCOMMAND | (on ? MF_CHECKED : MF_UNCHECKED));
}
HMENU getBar(HWND w) {
    MENUBARINFO b = {sizeof(b)};
    return GetMenuBarInfo(w, OBJID_SYSMENU, 0, &b) ? b.hMenu : nullptr;
}
PCWSTR pinLabel() {
    return hotkey ? tr(L"置顶(&T)\tCtrl+Win+T", L"Always on &Top\tCtrl+Win+T")
                  : tr(L"置顶(&T)", L"Always on &Top");
}
void attach(HWND w) {
    if (!canPin(w) || !(GetWindowLong(w, GWL_STYLE) & WS_SYSMENU)) return;
    auto known = entries.find(w);
    if (known != entries.end() && known->second.owner.matches(w) && isOurs(known->second.menu)) {
        syncCheck(known->second.menu, isTop(w));
        if (known->second.wanted < 0 && !isTop(w)) known->second.ours = false;
        return;
    }
    // GetSystemMenu may allocate a menu owned by the calling process.
    // Detect that transition so we can return to the default menu on exit.
    HMENU before = getBar(w);
    HMENU menu = GetSystemMenu(w, FALSE);
    if (menu && !IsMenu(menu)) {
        // A previous menu provider may have ended without releasing its copy.
        SetLastError(ERROR_SUCCESS);
        if (GetMenuItemCount(menu) == -1 && GetLastError() == ERROR_INVALID_MENU_HANDLE &&
            GetSystemMenu(w, FALSE) == menu && !IsMenu(menu)) {
            GetSystemMenu(w, TRUE);
            before = getBar(w);
            menu = GetSystemMenu(w, FALSE);
        }
    }
    if (!menu) return;
    HMENU after = getBar(w);
    bool madeCopy = before && after && before != after;
    if (madeCopy) {
        auto& copy = entries.try_emplace(w, w).first->second;
        if (!copy.owner.matches(w)) copy = Entry(w);
        copy.menu = menu;
        copy.madeCopy = true;
    }
    bool on = isTop(w);
    MENUITEMINFO info = {sizeof(info)};
    info.fMask = MIIM_DATA;
    if (GetMenuItemInfo(menu, command, FALSE, &info)) {
        if (info.dwItemData != mark) return; // leave a pre-existing command untouched
        syncCheck(menu, on);
    } else {
        int count = GetMenuItemCount(menu), maxPos = -1, closePos = -1;
        if (count < 1) return;
        for (int i = 0; i < count; ++i) {
            UINT item = GetMenuItemID(menu, i);
            if (item == SC_MAXIMIZE) maxPos = i;
            if (item == SC_CLOSE) closePos = i;
        }
        if (maxPos < 0 && closePos < 0) return;
        int pos = maxPos >= 0 ? maxPos + 1 : closePos;
        if (maxPos < 0 && pos > 0 && (GetMenuState(menu, pos - 1, MF_BYPOSITION) & MF_SEPARATOR)) --pos;
        wchar_t label[52] = {};
        StringCchCopy(label, ARRAYSIZE(label), pinLabel());
        info.fMask = MIIM_ID | MIIM_DATA | MIIM_STRING | MIIM_STATE;
        info.wID = command;
        info.dwItemData = mark;
        info.dwTypeData = label;
        info.fState = on ? MFS_CHECKED : MFS_UNCHECKED;
        if (!InsertMenuItem(menu, (UINT)pos, TRUE, &info)) return;
    }
    auto& item = entries.try_emplace(w, w).first->second;
    if (!item.owner.matches(w)) item = Entry(w);
    if (item.menu != menu) item.madeCopy = madeCopy;
    item.menu = menu;
    if (item.wanted < 0 && !on) item.ours = false;
}
BOOL CALLBACK discover(HWND w, LPARAM) { attach(w); return TRUE; }
void detach(HWND w, const Entry& e) {
    if (!e.owner.matches(w)) return;
    if (!e.menu || !IsMenu(e.menu) || GetSystemMenu(w, FALSE) != e.menu) return;
    if (isOurs(e.menu)) RemoveMenu(e.menu, command, MF_BYCOMMAND);
    if (e.madeCopy) GetSystemMenu(w, TRUE);
}
bool setTop(HWND w, bool on) {
    return SetWindowPos(w, on ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
        SWP_ASYNCWINDOWPOS | SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOOWNERZORDER) != 0;
}
void requestTop(HWND w, bool on) {
    if (!setTop(w, on)) {
        notify(tr(L"此窗口不允许更改置顶状态，可能有更高的运行权限。", L"Cannot change this window. It may be running as administrator."));
        return;
    }
    auto& e = entries.try_emplace(w, w).first->second;
    if (!e.owner.matches(w)) e = Entry(w);
    e.wanted = on ? 1 : 0;
    e.deadline = GetTickCount64() + 1800;
    if (on) e.ours = true;
    syncCheck(e.menu, on);
    saveSoon();
    SetTimer(host, checkTimer, 100, nullptr);
}
void toggle(HWND w) {
    if (!canPin(w)) return;
    auto i = entries.find(w);
    bool current = isTop(w);
    if (i != entries.end() && i->second.owner.matches(w) && i->second.wanted >= 0)
        current = i->second.wanted != 0;
    requestTop(w, !current);
}
void confirmRequests() {
    bool pending = false, problem = false;
    for (auto& pair : entries) {
        auto& e = pair.second;
        if (e.wanted < 0) continue;
        if (!e.owner.matches(pair.first)) { e.wanted = -1; continue; }
        bool on = isTop(pair.first);
        if (on != (e.wanted != 0)) {
            if (GetTickCount64() < e.deadline) { pending = true; continue; }
            problem = true;
        }
        e.wanted = -1;
        if (!on) e.ours = false;
        syncCheck(e.menu, on);
    }
    if (!pending) KillTimer(host, checkTimer);
    if (problem) notify(tr(L"窗口未接受置顶操作。部分应用会自行控制窗口层级。", L"This app may control its own window order."));
}
bool pinnedByUs(HWND w, const Entry& e) {
    return e.ours && e.owner.matches(w) && (isTop(w) || e.wanted == 1);
}
void clearPins(bool exiting) {
    std::vector<HWND> toClear;
    for (auto& p : entries)
        if (pinnedByUs(p.first, p.second)) toClear.push_back(p.first);
    for (HWND w : toClear) {
        if (exiting) setTop(w, false);
        else requestTop(w, false);
    }
}
bool managed(HWND w) {
    auto it = entries.find(w);
    return it != entries.end() && pinnedByUs(w,it->second) && isTop(w);
}
BOOL CALLBACK collect(HWND w, LPARAM param) {
    if (managed(w)) reinterpret_cast<std::vector<HWND>*>(param)->push_back(w);
    return TRUE;
}
void rememberOrder() {
    KillTimer(host,saveTimer);
    resaving = false;
    ranking.clear();
    if (locked) EnumWindows(collect,reinterpret_cast<LPARAM>(&ranking));
}
void applyOrder() {
    KillTimer(host,enforceTimer);
    if (!locked || resaving || ranking.size()<2) return;
    std::vector<HWND> order;
    EnumWindows(collect,reinterpret_cast<LPARAM>(&order));
    HWND prev = nullptr;
    for (HWND w : ranking) {
        if (!managed(w) || !IsWindowVisible(w) || IsIconic(w)) continue;
        auto at = std::find(order.begin(),order.end(),w);
        if (at == order.end()) continue;
        if (prev) {
            auto last = std::find(order.begin(),order.end(),prev);
            if (last != order.end() && at < last && isTop(prev)) {
                SetWindowPos(w,prev,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE|SWP_ASYNCWINDOWPOS|SWP_NOOWNERZORDER);
                std::rotate(at,at+1,last+1);
            }
        }
        prev = w;
    }
}
void showPanel() {
    std::wstring file=exePath.substr(0,exePath.find_last_of(L"\\/")+1)+L"WindowLayers.exe";
    if ((INT_PTR)ShellExecute(host,L"open",file.c_str(),nullptr,nullptr,SW_SHOWNORMAL)<=32)
        notify(tr(L"无法打开管理面板，请检查程序文件夹中的 WindowLayers.exe。", L"Cannot open the panel. Check that WindowLayers.exe is installed."));
}
// WinEvents are delivered asynchronously. Remember the owner before the popup
// is destroyed and verify both the command tag and current menu at invocation.
void CALLBACK observe(HWINEVENTHOOK, DWORD ev, HWND w, LONG obj, LONG id, DWORD tid, DWORD) {
    if (!w || quitting) return;
    switch (ev) {
    case EVENT_OBJECT_SHOW:
        if (obj == OBJID_WINDOW && id == CHILDID_SELF && (GetWindowLong(w, GWL_STYLE) & WS_SYSMENU)) {
            attach(w);
        }
        break;
    case EVENT_SYSTEM_FOREGROUND:
        attach(w);
        if (locked && managed(w) && !resaving) SetTimer(host,enforceTimer,70,nullptr);
        break;
    case EVENT_OBJECT_DESTROY:
        if (obj == OBJID_WINDOW && id == CHILDID_SELF) {
            entries.erase(w);
            ranking.erase(std::remove(ranking.begin(),ranking.end(),w),ranking.end());
        }
        break;
    case EVENT_SYSTEM_MENUSTART:
        if (obj == (LONG)OBJID_SYSMENU && entries.count(w)) activeMenus[tid] = w;
        break;
    case EVENT_SYSTEM_MENUEND:
        activeMenus.erase(tid);
        break;
    case EVENT_SYSTEM_MENUPOPUPSTART: {
        GUITHREADINFO gui = {sizeof(gui)};
        MENUBARINFO bar = {sizeof(bar)};
        GetGUIThreadInfo(tid, &gui);
        HWND owner = gui.hwndMenuOwner;
        auto active = activeMenus.find(tid);
        if (!owner && active != activeMenus.end()) owner = active->second;
        auto it = entries.find(owner);
        if (it == entries.end() || it->second.owner.tid != tid || !it->second.owner.matches(owner)) break;
        HMENU m = it->second.menu;
        if (!m) break;
        if (GetMenuBarInfo(w, OBJID_CLIENT, 0, &bar) && bar.hMenu) {
            if (bar.hMenu != m) break;
        } else if (active == activeMenus.end() || active->second != owner) break;
        if (isOurs(m)) {
            popups.insert_or_assign(w, Popup{owner, m, tid});
            syncCheck(m, isTop(owner));
        }
        break;
    }
    case EVENT_OBJECT_INVOKED: {
        if ((UINT)id != command) break;
        auto it = popups.find(w);
        if (it == popups.end() || it->second.thread != tid) break;
        Popup pop = it->second;
        popups.erase(it);
        auto item = entries.find(pop.window);
        if (item != entries.end() && item->second.owner.matches(pop.window) &&
            GetSystemMenu(pop.window, FALSE) == pop.menu && isOurs(pop.menu)) toggle(pop.window);
        break;
    }
    case EVENT_SYSTEM_MENUPOPUPEND:
        popups.erase(w);
        break;
    }
}
bool registerEvents() {
    constexpr DWORD events[][2] = {
        {EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_MENUPOPUPEND},
        {EVENT_OBJECT_INVOKED, EVENT_OBJECT_INVOKED},
        {EVENT_OBJECT_DESTROY, EVENT_OBJECT_SHOW}
    };
    for (unsigned i = 0; i < ARRAYSIZE(events); ++i) {
        hooks[i] = SetWinEventHook(events[i][0], events[i][1], nullptr, observe, 0, 0,
                                   WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
        if (!hooks[i]) return false;
    }
    return true;
}
void addTray() {
    NOTIFYICONDATA data = {};
    data.cbSize = sizeof(data);
    data.uID = trayId;
    data.hWnd = host;
    data.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    data.uCallbackMessage = trayMessage;
    data.hIcon = trayIcon;
    StringCchCopy(data.szTip, ARRAYSIZE(data.szTip), hotkey ? tr(L"窗口置顶  ·  Ctrl + Win + T", L"WindowPinMenu  ·  Ctrl + Win + T") : appName());
    if (!Shell_NotifyIcon(NIM_ADD, &data) && !Shell_NotifyIcon(NIM_MODIFY, &data))
        SetTimer(host, laterTimer, 4000, nullptr);
    else KillTimer(host, laterTimer);
}
// The tray process owns the preference. Change only the caption of each
// existing menu entry so its command ID, check mark and pin order survive.
bool setLanguage(bool useEnglish) {
    PCWSTR value = useEnglish ? L"en" : L"zh-CN";
    if (RegSetKeyValueW(HKEY_CURRENT_USER, preferences, L"Language", REG_SZ, value,
                        static_cast<DWORD>((wcslen(value)+1)*sizeof(wchar_t))) != ERROR_SUCCESS)
        return false;
    if (english == useEnglish) return true;
    english = useEnglish;
    SetWindowTextW(host, appName());
    wchar_t label[52] = {};
    StringCchCopy(label, ARRAYSIZE(label), pinLabel());
    MENUITEMINFO info = {sizeof(info)};
    info.fMask = MIIM_STRING;
    info.dwTypeData = label;
    for (const auto& pair : entries) {
        const Entry& entry = pair.second;
        if (entry.owner.matches(pair.first) && isOurs(entry.menu) && GetSystemMenu(pair.first, FALSE) == entry.menu)
            SetMenuItemInfoW(entry.menu, command, FALSE, &info);
    }
    addTray();
    return true;
}
HMENU makeTrayMenu() {
    bool any = false;
    for (auto& p : entries) if (pinnedByUs(p.first, p.second)) { any = true; break; }
    HMENU m = CreatePopupMenu();
    AppendMenu(m, MF_STRING, 6, tr(L"打开窗口管理面板(&O)", L"&Open window panel"));
    SetMenuDefaultItem(m,6,FALSE);
    HMENU settings = CreatePopupMenu();
    AppendMenu(settings, MF_STRING | MF_GRAYED, 0, L"语言 / Language");
    AppendMenu(settings, MF_STRING, 7, L"简体中文");
    AppendMenu(settings, MF_STRING, 8, L"English");
    CheckMenuRadioItem(settings, 7, 8, english ? 8 : 7, MF_BYCOMMAND);
    AppendMenu(m, MF_POPUP, reinterpret_cast<UINT_PTR>(settings), tr(L"设置(&S)", L"&Settings"));
    AppendMenu(m, MF_STRING, 1, tr(L"使用说明(&H)", L"&Help"));
    AppendMenu(m, MF_STRING | (any ? MF_ENABLED : MF_GRAYED), 2, tr(L"取消本工具的全部置顶(&C)", L"&Clear all pins"));
    AppendMenu(m, MF_SEPARATOR, 0, nullptr);
    AppendMenu(m, MF_STRING | (inStartup() ? MF_CHECKED : 0), 3, tr(L"登录时自动启动(&A)", L"Start &at sign-in"));
    AppendMenu(m, MF_STRING, 4, tr(L"打开程序所在文件夹(&F)", L"Open app &folder"));
    AppendMenu(m, MF_SEPARATOR, 0, nullptr);
    AppendMenu(m, MF_STRING, 5, tr(L"退出窗口置顶(&X)", L"E&xit WindowPinMenu"));
    return m;
}
void trayMenu() {
    HMENU m = makeTrayMenu();
    POINT pt = {};
    GetCursorPos(&pt);
    SetForegroundWindow(host);
    UINT choice = TrackPopupMenuEx(m, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, host, nullptr);
    DestroyMenu(m);
    PostMessage(host, WM_NULL, 0, 0);
    switch (choice) {
    case 7: case 8:
        if (!setLanguage(choice == 8)) notify(tr(L"未能保存语言设置。", L"Could not save the language setting."));
        break;
    case 6: showPanel(); break;
    case 1: {
        std::wstring msg = tr(L"右键单击窗口标题栏的空白处，选择“置顶”。再选一次即可取消。也可以按 Alt + 空格打开系统菜单。",
                              L"Right-click a title bar or press Alt + Space. Choose Always on Top to pin a window. Choose it again to unpin.");
        msg += hotkey ? tr(L"\n\n快捷键 Ctrl + Win + T 可直接切换当前窗口的置顶状态。", L"\n\nPress Ctrl + Win + T to pin or unpin the active window.")
                      : tr(L"\n\n快捷键 Ctrl + Win + T 已被占用。", L"\n\nCtrl + Win + T is already in use.");
        msg += tr(L"\n\n部分应用使用自定义菜单，管理员窗口可能无法操作。退出工具后会取消本工具设置的置顶。",
                  L"\n\nCustom menus and elevated windows may limit these actions. Exiting WindowPinMenu removes its pins.");
        MessageBox(host, msg.c_str(), appName(), MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND);
        break;
    }
    case 2: clearPins(false); break;
    case 3:
        if (!configureStartup(!inStartup())) notify(tr(L"未能更改自动启动。请检查当前用户的启动文件夹。", L"Could not change startup settings. Check your Startup folder."));
        break;
    case 4:
        ShellExecute(host, L"open", exePath.substr(0, exePath.find_last_of(L"\\/")).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        break;
    case 5: PostMessage(host, WM_CLOSE, 0, 0); break;
    }
}
void cleanup() {
    if (quitting) return;
    quitting = true;
    for (auto h : hooks) if (h) UnhookWinEvent(h);
    if (hotkey) UnregisterHotKey(host, hotkeyId);
    KillTimer(host, checkTimer);
    KillTimer(host, laterTimer);
    clearPins(true);
    for (auto& p : entries) detach(p.first, p.second);
    NOTIFYICONDATA data = {};
    data.cbSize = sizeof(data); data.hWnd = host; data.uID = trayId;
    Shell_NotifyIcon(NIM_DELETE, &data);
    if (trayIcon) DestroyIcon(trayIcon);
}
LRESULT CALLBACK hostProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (taskbarCreated && msg == taskbarCreated) { addTray(); return 0; }
    switch (msg) {
    case trayMessage:
        if (lp == WM_RBUTTONUP) trayMenu();
        if (lp == WM_LBUTTONUP || lp == NIN_KEYSELECT) showPanel();
        return 0;
    case openPanel: showPanel(); return 0;
    case panelVersion: return 2;
    case language: // 0 queries, 1 selects Chinese, 2 selects English
        if (wp>2 || (wp && !setLanguage(wp==2))) return 0;
        return english ? 2 : 1;
    case changePin: {
        HWND target = reinterpret_cast<HWND>(wp);
        if (!canPin(target) || (lp!=0 && lp!=1)) return 0;
        requestTop(target,lp!=0);
        return 1;
    }
    case lockOrder:
        if (wp<2) { locked=wp!=0; rememberOrder(); }
        return locked;
    case orderChanged: rememberOrder(); return 1;
    case WM_HOTKEY:
        if (wp == hotkeyId) toggle(GetForegroundWindow());
        return 0;
    case WM_TIMER:
        if (wp == checkTimer) confirmRequests();
        if (wp == laterTimer) addTray();
        if (wp == saveTimer) rememberOrder();
        if (wp == enforceTimer) applyOrder();
        return 0;
    case WM_ENDSESSION:
        if (wp) cleanup();
        return 0;
    case WM_DESTROY:
        cleanup();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(w, msg, wp, lp);
}
}
int WINAPI wWinMain(HINSTANCE module, HINSTANCE, PWSTR arg, int) {
    HWND existing = FindWindow(cls, nullptr);
    if (!_wcsicmp(arg, L"/exit")) {
        if (existing) PostMessage(existing, WM_CLOSE, 0, 0);
        return 0;
    }
    HANDLE single = CreateMutex(nullptr, FALSE, L"Local\\WindowPinMenu.3CA3E7AF");
    if (!single || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (existing && (!*arg || !_wcsicmp(arg,L"/panel"))) PostMessage(existing,openPanel,0,0);
        if (single) CloseHandle(single);
        return 0;
    }
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;
    wchar_t path[MAX_PATH] = {};
    GetModuleFileName(module, path, ARRAYSIZE(path));
    exePath = path;
    PWSTR startup = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Startup, 0, nullptr, &startup))) {
        startupPath = std::wstring(startup) + L"\\" + linkName;
        CoTaskMemFree(startup);
    }
    instance = module;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASS wc = {};
    wc.lpfnWndProc = hostProc; wc.hInstance = instance; wc.lpszClassName = cls;
    wc.hIcon = LoadIcon(instance, MAKEINTRESOURCE(iconId));
    RegisterClass(&wc);
    loadLanguage();
    host = CreateWindowEx(WS_EX_TOOLWINDOW, cls, appName(), WS_POPUP, 0, 0, 0, 0,
                          nullptr, nullptr, instance, nullptr);
    if (!host || !registerEvents()) {
        MessageBox(nullptr, tr(L"未能注册系统菜单事件，工具将退出。", L"Could not register system menu events. WindowPinMenu will exit."), appName(), MB_ICONERROR);
        if (host) DestroyWindow(host);
        CoUninitialize();
        CloseHandle(single);
        return 2;
    }
    hotkey = !!RegisterHotKey(host, hotkeyId, MOD_CONTROL | MOD_WIN | MOD_NOREPEAT, 'T');
    taskbarCreated = RegisterWindowMessage(L"TaskbarCreated");
    trayIcon = (HICON)LoadImage(module, MAKEINTRESOURCE(iconId), IMAGE_ICON,
                              GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    addTray();
    EnumWindows(discover, 0);
    if (!_wcsicmp(arg,L"/panel")) PostMessage(host,openPanel,0,0);
    if (!_wcsicmp(arg, L"/autostart") && !configureStartup(true)) notify(tr(L"未能设置自动启动。", L"Could not enable start at sign-in."));
    MSG message;
    while (GetMessage(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessage(&message);
    }
    cleanup();
    CoUninitialize();
    CloseHandle(single);
    return 0;
}
