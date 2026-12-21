# 参与开发

欢迎通过 [Issues](https://github.com/qishui-sir/WindowPinMenu/issues) 反馈问题或提出建议。报告问题时请注明 Windows 版本、应用名称、复现步骤和预期结果。截图请遮挡私人窗口标题。

## 构建环境

- Windows 10 或 11 x64，配备 .NET Framework 4.8 和 Windows PowerShell 5.1。
- Visual Studio 2022 或 Build Tools，安装「使用 C++ 的桌面开发」工作负载，包含 MSVC x64 和 Windows SDK。
- 64 位 Python 3.10 或以上版本，不需要第三方 Python 依赖。

在仓库根目录运行以下命令。

```powershell
python build.py
```

构建程序读取 `VERSION`，将带版本号的源码副本和中间文件写入 `build/<版本>/`，把 MSI 放到 `dist/`。构建过程不会安装程序。请编辑 `src/` 下的原始文件。

| 文件 | 功能 |
| --- | --- |
| `src/WindowPinMenu.cpp` | 后台进程、系统菜单、快捷键和托盘 |
| `src/Desktop.cs` | 枚举窗口、调用 Windows 接口 |
| `src/Panel.xaml`、`src/Panel.cs` | 面板布局与拖放、键盘交互 |
| `src/package.py` | 生成 MSI 安装包 |

## 提交修改

1. Fork 仓库并克隆自己的副本，从 `main` 新建一个短期分支，如 `git switch -c fix/window-order`。
2. 修改源码，运行构建。测试前请从托盘退出旧版，避免单实例机制把操作转发给旧进程。
3. 在 `build/<版本>/` 中运行 `WindowLayers.exe`。用两个测试窗口检查置顶、取消置顶、拖动排序、关闭面板和退出后台。涉及安装包的修改，请在独立测试环境验证安装与卸载。
4. 用 `git diff` 检查修改，提交相关文件并推送分支，向本仓库的 `main` 发起 Pull Request。请注明实际测试过的系统和场景。

## 版本约定

修复问题递增补丁号，增加兼容功能递增次版本号，不兼容改动递增主版本号。发布时由维护者更新 `VERSION`、README 和更新日志。Git 标签采用 `v主版本.次版本.补丁号`，例如 `v2.0.0`。

## 安装包回归测试

请在可还原的 Windows 测试环境中验证。每次发布使用新的版本号，同一版本的修复测试使用同一个 MSI 文件。

1. 首次安装后，确认桌面只有一个「WinPinMenu」快捷方式，目标为安装目录下的 `WindowLayers.exe`。
2. 记录快捷方式的修改时间，再次双击 MSI。确认图标数量和修改时间不变。
3. 分别移走桌面快捷方式、删除测试账户 `HKCU\Software\WindowPinMenu\2.0` 下的 `InstallLocation` 值、移走已关闭的面板程序。每次重新运行 MSI，检查缺失项是否恢复。
4. 分别从 v2.0.0、v2.0.1 和 v2.1.0 升级。开启登录自启并退出后台，再安装新版。确认旧安装记录已移除，登录自启保留，桌面上的「窗口置顶 2.0」已替换为唯一的「WinPinMenu」。也要测试旧版图标已删除的情况。
5. 卸载后检查测试账户的桌面、启动文件夹和程序目录，确认安装程序没有触发修复。

补丁版本沿用已有组件标识和安装路径。v2.1.1 仅在从旧版升级时清理原名称的桌面快捷方式，登录自启快捷方式独立管理。修改组件布局时，需要重新评估 `RemoveExistingProducts` 的执行顺序。

## 中英文切换回归测试

1. 在中文和英文 Windows 测试账户下首次打开面板，检查默认语言。将面板缩到最小宽度，检查标题和设置按钮是否重叠。
2. 置顶两个测试窗口，固定顺序。点击面板右上角的「设置」，选择 English。检查面板、拖动提示、托盘菜单以及已经打开的测试窗口的标题栏菜单，确认顺序和勾选状态保持不变。
3. 退出后台并重新启动，确认仍为英文。右键单击托盘图钉，从 Settings 选择「简体中文」。检查面板、托盘提示和使用说明是否同步切换，再次重启验证。

语言偏好由后台进程保存在 `HKCU\Software\WindowPinMenu\Preferences` 的 `Language` 字符串值中。面板通过 `WM_APP + 7` 查询或切换语言。
