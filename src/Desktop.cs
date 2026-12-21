using System;
using System.IO;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
using System.Windows;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Diagnostics;
using System.Threading;
using System.Linq;
using System.Threading.Tasks;

internal class Item {
    public IntPtr H;
    public uint Pid;
    public bool Top, Min;
    public string Title, App, ProcessName;
    public ImageSource Icon;
    public bool Valid {get{uint p;return Desk.GetWindowThreadProcessId(H,out p)!=0 && p==Pid && Desk.IsWindowVisible(H);}}
    public bool Same(Item b) {return H==b.H && Pid==b.Pid && Title==b.Title && Top==b.Top && Min==b.Min;}
}
internal static class Desk {
    const string user="user32.dll";
    const string host="WindowPinMenuHost.3CA3E7AF";
    const string prop="WindowPinMenu.Panel.3CA3E7AF";
    const uint flags=0x4213;
    delegate bool Callback(IntPtr w,IntPtr arg);
    [DllImport(user)] static extern bool EnumWindows(Callback cb,IntPtr arg);
    [DllImport(user)] internal static extern uint GetWindowThreadProcessId(IntPtr w,out uint p);
    [DllImport(user)] internal static extern bool IsWindowVisible(IntPtr w);
    [DllImport(user)] static extern bool IsIconic(IntPtr w);
    [DllImport(user,CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr w,StringBuilder s,int n);
    [DllImport(user,CharSet=CharSet.Unicode)] static extern int GetWindowText(IntPtr w,StringBuilder s,int n);
    [DllImport(user)] static extern int GetWindowLongW(IntPtr w,int i);
    [DllImport(user)] static extern IntPtr GetClassLongPtrW(IntPtr w,int i);
    [DllImport(user)] static extern IntPtr GetWindow(IntPtr w,int mode);
    [DllImport(user,CharSet=CharSet.Unicode)] static extern IntPtr FindWindow(string cls,string title);
    [DllImport(user,CharSet=CharSet.Unicode)] static extern bool SetProp(IntPtr w,string key,IntPtr value);
    [DllImport(user,CharSet=CharSet.Unicode)] static extern IntPtr GetProp(IntPtr w,string key);
    [DllImport(user)] static extern IntPtr SendMessageTimeoutW(IntPtr w,uint msg,IntPtr wp,IntPtr lp,uint f,uint timeout,out IntPtr result);
    [DllImport(user)] static extern bool SetWindowPos(IntPtr w,IntPtr after,int x,int y,int width,int height,uint f);
    [DllImport(user)] static extern bool SetForegroundWindow(IntPtr w);
    [DllImport(user)] static extern bool ShowWindowAsync(IntPtr w,int cmd);
    [DllImport("dwmapi.dll")] static extern int DwmGetWindowAttribute(IntPtr w,int a,out int r,int size);
    [DllImport(user)] static extern IntPtr LoadIconW(IntPtr module,IntPtr name);
    static uint me=(uint)Process.GetCurrentProcess().Id;
    public static IntPtr Panel;
    public static void Mark(IntPtr h){Panel=h;SetProp(h,prop,(IntPtr)1);}
    public static void Reveal() {
        EnumWindows(delegate(IntPtr h,IntPtr l){
            if(GetProp(h,prop)==IntPtr.Zero) return true;
            if(IsIconic(h))ShowWindowAsync(h,9);
            SetForegroundWindow(h);return false;
        },IntPtr.Zero);
    }
    public static void Activate(Item i) {
        if(!i.Valid)return;
        if(IsIconic(i.H))ShowWindowAsync(i.H,9);
        SetForegroundWindow(i.H);
    }
    public static int Send(int code, IntPtr arg, int value) {
        IntPtr answer,h=FindWindow(host,null);
        if(h==IntPtr.Zero || SendMessageTimeoutW(h,(uint)(0x8000+code),arg,(IntPtr)value,2,600,out answer)==IntPtr.Zero)return -1;
        return (int)answer;
    }
    public static bool Ready(){return Send(6,IntPtr.Zero,0)==2;}
    // The tray process saves the selection and updates live title bar menus.
    public static int Language(int choice){return Send(7,(IntPtr)choice,0);}
    public static bool Top(IntPtr w){return (GetWindowLongW(w,-20)&8)!=0;}
    static ImageSource GetIcon(IntPtr w) {
        IntPtr icon;
        SendMessageTimeoutW(w,127,(IntPtr)1,IntPtr.Zero,2,45,out icon);
        if(icon==IntPtr.Zero)icon=GetClassLongPtrW(w,-14);
        if(icon==IntPtr.Zero)SendMessageTimeoutW(w,127,(IntPtr)2,IntPtr.Zero,2,45,out icon);
        if(icon==IntPtr.Zero)icon=GetClassLongPtrW(w,-34);
        if(icon==IntPtr.Zero)icon=LoadIconW(IntPtr.Zero,(IntPtr)32512);
        try{var src=Imaging.CreateBitmapSourceFromHIcon(icon,Int32Rect.Empty,BitmapSizeOptions.FromEmptyOptions());src.Freeze();return src;}catch{return null;}
    }
    public static List<Item> Read(List<Item> prior) {
        List<Item> list=new List<Item>();
        EnumWindows(delegate(IntPtr w,IntPtr a) {
            uint p; int cloaked;
            if(!IsWindowVisible(w) || GetWindowThreadProcessId(w,out p)==0 || p==me || GetProp(w,prop)!=IntPtr.Zero)return true;
            int ex=GetWindowLongW(w,-20);
            if((ex&0x08000000)!=0 || ((ex&128)!=0 && (ex&0x40000)==0 && (GetWindowLongW(w,-16)&0x80000)==0))return true;
            if(DwmGetWindowAttribute(w,14,out cloaked,4)==0 && cloaked!=0)return true;
            var buf=new StringBuilder(640);
            if(GetWindowText(w,buf,640)==0)return true;
            string title=buf.ToString().Trim();
            if(title.Length==0)return true;
            GetClassName(w,buf,640);string c=buf.ToString();
            if(c=="Progman" || c=="WorkerW" || c=="Shell_TrayWnd" || c=="Shell_SecondaryTrayWnd" ||
               c=="Windows.UI.Core.CoreWindow" || c=="#32768" || c.StartsWith("OpenAI.Skydive.Taskbar."))return true;
            var old=prior.FirstOrDefault(x=>x.H==w && x.Pid==p);
            string app=old==null?"":old.ProcessName;
            if(old==null)try{using(var proc=Process.GetProcessById((int)p))app=proc.ProcessName;}catch{app=c;}
            string processName=app;
            switch(app.ToLowerInvariant()){
                case "winword":app="Microsoft Word";break;
                case "powerpnt":app="PowerPoint";break;
                case "msedge":app="Microsoft Edge";break;
                case "explorer":app=Ui.T("文件资源管理器","File Explorer");break;
                case "chrome":app="Google Chrome";break;
                case "applicationframehost":app=Ui.T("Windows 应用","Windows app");break;
                case "controlcenterdaemon":if(GetWindow(w,4)!=IntPtr.Zero || IsIconic(w))return true;break;
            }
            list.Add(new Item{H=w,Pid=p,Top=(ex&8)!=0,Min=IsIconic(w),Title=title,App=app,ProcessName=processName,Icon=old==null?GetIcon(w):old.Icon});
            return true;
        },IntPtr.Zero);
        return list;
    }
    public static async Task<string> Move(Item row, bool dest, Item prev) {
        if(!row.Valid)return Ui.T("窗口已关闭","Window closed");
        if(!Ready())return Ui.T("请重新启动窗口置顶","Restart WindowPinMenu");
        if(Top(row.H)!=dest){
            if(Send(3,row.H,dest?1:0)!=1)return Ui.T("此窗口无法更改置顶状态","Cannot change pin state");
            for(int i=0; i<24 && row.Valid && Top(row.H)!=dest;i++)await Task.Delay(40);
            if(!row.Valid || Top(row.H)!=dest)return Ui.T("应用未接受置顶操作","App rejected the change");
        }
        if(!row.Valid)return Ui.T("窗口已关闭","Window closed");
        if(prev!=null && (!prev.Valid || Top(prev.H)!=dest))return Ui.T("目标顺序变化，请重试","Order changed. Try again.");
        IntPtr after=prev!=null?prev.H:IntPtr.Zero;
        if(Panel!=IntPtr.Zero && Top(Panel)){
            SetWindowPos(Panel,IntPtr.Zero,0,0,0,0,0x213);
            if(prev==null && dest)after=Panel;
        }
        if(!SetWindowPos(row.H,after,0,0,0,0,flags))return Ui.T("应用不允许更改层级","App blocked reordering");
        await Task.Delay(130);
        Send(5,IntPtr.Zero,0);
        return null;
    }
}
