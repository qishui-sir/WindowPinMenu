using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Threading;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Markup;
using System.Windows.Media;
using System.Windows.Threading;
using System.Windows.Shapes;
using System.Windows.Media.Imaging;

[assembly:AssemblyTitle("窗口置顶管理面板")]
[assembly:AssemblyVersion("@VERSION@.0")]

internal static class Ui {
    public static bool English=System.Globalization.CultureInfo.CurrentUICulture.TwoLetterISOLanguageName!="zh";
    public static string T(string zh,string en){return English?en:zh;}
    public static string AppName { get { return T("窗口置顶","WindowPinMenu"); } }
}

internal class PanelUI {
    Window win;
    ScrollViewer view;
    StackPanel top, normal;
    Grid board;
    Canvas overlay;
    TextBlock status;
    CheckBox keep;
    readonly DispatcherTimer timer=new DispatcherTimer{Interval=TimeSpan.FromMilliseconds(1050)};
    readonly DispatcherTimer edge=new DispatcherTimer{Interval=TimeSpan.FromMilliseconds(40)};
    DateTime noteUntil;
    List<Item> items=new List<Item>();
    Border source; Point start;
    bool busy,dragging,dropTop,validDrop;
    int index;
    T El<T>(string name) where T:FrameworkElement{return (T)win.FindName(name);}
    static Brush Color(string hex){var b=(SolidColorBrush)new BrushConverter().ConvertFromString(hex);b.Freeze();return b;}
    readonly Brush blue=Color("#0868BE"), muted=Color("#586979"), faint=Color("#8192A5");
    static TextBlock Text(string s,double size,Brush fg){
        return new TextBlock{Text=s,FontSize=size,Foreground=fg,VerticalAlignment=VerticalAlignment.Center,TextTrimming=TextTrimming.CharacterEllipsis};
    }
    void ApplyLanguage(bool english){
        Ui.English=english;
        win.Title=Ui.AppName;
        win.Language=XmlLanguage.GetLanguage(english?"en-US":"zh-CN");
        win.FontFamily=new FontFamily(english?"Segoe UI, Microsoft YaHei UI":"Microsoft YaHei UI");
        El<TextBlock>("Heading").Text=Ui.T("窗口排序","Window order");
        El<TextBlock>("Hint").Text=Ui.T("拖动窗口调整层级，越靠上越靠前","Drag to reorder. The first window stays in front.");
        El<TextBlock>("PinnedLabel").Text=Ui.T("已置顶","Pinned");
        El<TextBlock>("NormalLabel").Text=Ui.T("普通窗口","Unpinned");
        El<TextBlock>("PinHint").Text=Ui.T("拖到这里置顶","Drop here to pin");
        El<TextBlock>("NormalEmpty").Text=Ui.T("拖到这里取消置顶","Drop here to unpin");
        var settings=El<Button>("Settings");
        El<TextBlock>("SettingsLabel").Text=Ui.T("设置","Settings");
        AutomationProperties.SetName(settings,Ui.T("设置","Settings"));
        settings.ToolTip="语言 / Language";
        var refresh=El<Button>("Refresh");
        refresh.ToolTip=Ui.T("刷新窗口列表 (F5)","Refresh windows (F5)");
        AutomationProperties.SetName(refresh,Ui.T("刷新窗口列表","Refresh windows"));
        keep.Content=Ui.T("固定置顶顺序","Lock pin order");
        keep.ToolTip=Ui.T("切换窗口时，保留本工具置顶的窗口之间的顺序","Keep windows pinned by WindowPinMenu in this order when switching apps.");
        noteUntil=DateTime.MinValue;
    }
    ContextMenu LanguageMenu(){
        var menu=new ContextMenu{PlacementTarget=El<Button>("Settings"),
            Placement=System.Windows.Controls.Primitives.PlacementMode.Bottom,
            MinWidth=166,VerticalOffset=4,FontFamily=win.FontFamily,FontSize=13};
        menu.Items.Add(new MenuItem{Header="语言 / Language",IsEnabled=false});
        menu.Items.Add(new Separator());
        foreach(bool english in new[]{false,true}){
            bool choice=english;
            var option=new MenuItem{Header=choice?"English":"简体中文",IsChecked=choice==Ui.English};
            option.Click+=delegate{
                if(Desk.Language(choice?2:1)<=0){
                    Note(Ui.T("无法保存语言设置","Could not save language"),true);
                    return;
                }
                ApplyLanguage(choice);
                Refresh(true);
            };
            menu.Items.Add(option);
        }
        return menu;
    }
    public PanelUI(){
        using(var stream=Assembly.GetExecutingAssembly().GetManifestResourceStream("Panel.xaml"))
            win=(Window)XamlReader.Load(stream);
        view=El<ScrollViewer>("View");top=El<StackPanel>("Pinned");normal=El<StackPanel>("Normal");
        board=El<Grid>("Board");overlay=El<Canvas>("Overlay");status=El<TextBlock>("Status");keep=El<CheckBox>("Lock");
        int initial=Desk.Language(0);
        ApplyLanguage(initial>0?initial==2:Ui.English);
        El<Button>("Settings").Click+=delegate{LanguageMenu().IsOpen=true;};
        win.Height=Math.Min(SystemParameters.WorkArea.Height-26,win.Height);
        win.SourceInitialized+=delegate{Desk.Mark(new WindowInteropHelper(win).Handle);};
        win.Activated+=delegate{win.Topmost=true;};
        win.Deactivated+=delegate{Cancel();win.Topmost=false;};
        win.Closed+=delegate{timer.Stop();edge.Stop();};
        win.Loaded+=delegate{
            keep.IsChecked=Desk.Send(4,(IntPtr)2,0)==1;
            Refresh(true);timer.Start();
        };
        El<Button>("Refresh").Click+=delegate{Refresh(true);Note(Ui.T("已刷新窗口列表","Windows refreshed"),false);};
        keep.Click+=delegate{
            int res=Desk.Send(4,(IntPtr)(keep.IsChecked==true?1:0),0);
            keep.IsChecked=res==1;
            Note(res<0?Ui.T("后台工具未运行","Background app not running"):
                res==1?Ui.T("已固定置顶顺序","Pin order locked"):Ui.T("已恢复自由切换","Pin order unlocked"),res<0);
        };
        win.PreviewKeyDown+=OnKey;
        win.PreviewMouseMove+=Motion;
        win.PreviewMouseLeftButtonUp+=Release;
        win.LostMouseCapture+=delegate{if(source!=null && Mouse.Captured!=win)Cancel();};
        timer.Tick+=delegate{
            if(!Desk.Ready()){win.Close();return;}
            if(source==null && !busy && win.WindowState!=WindowState.Minimized){
                int lang=Desk.Language(0);
                bool changed=lang>0 && Ui.English!=(lang==2);
                if(changed)ApplyLanguage(lang==2);
                Refresh(changed);
            }
        };
        edge.Tick+=delegate{
            if(!dragging)return;
            var p=Mouse.GetPosition(board);
            if(p.Y<30 && p.Y>=0)view.ScrollToVerticalOffset(view.VerticalOffset-15);
            else if(p.Y>board.ActualHeight-30 && p.Y<board.ActualHeight)view.ScrollToVerticalOffset(view.VerticalOffset+15);
            else return;
            UpdateDrag(p);
        };
    }
    void Note(string msg,bool error){
        status.Text=msg;status.ToolTip=msg;status.Foreground=error?Color("#AC321E"):blue;noteUntil=DateTime.UtcNow.AddSeconds(3);
    }
    void Refresh(bool force){
        if(source!=null || busy)return;
        var next=Desk.Read(items);
        if(force || items.Count!=next.Count || !next.Zip(items,(a,b)=>a.Same(b)).All(v=>v)){
            var focused=Keyboard.FocusedElement as Border;
            var old=focused==null?null:focused.Tag as Item;
            items=next;DrawGroup(top,true);DrawGroup(normal,false);
            if(old!=null)FocusItem(old,false);
        }
        if(DateTime.UtcNow>=noteUntil) {
            status.Foreground=muted;status.Text=Ui.T("双击切换窗口","Double-click to switch");
            status.ToolTip=Ui.T("Alt + ↑ / ↓ 调整顺序，空格键切换置顶","Alt + ↑ / ↓ to reorder, Space to pin or unpin");
        }
    }
    void DrawGroup(StackPanel list,bool pinned){
        list.Children.Clear();
        var rows=items.Where(i=>i.Top==pinned).ToList();
        El<TextBlock>(pinned?"TopCount":"NormalCount").Text=rows.Count.ToString();
        El<FrameworkElement>(pinned?"TopEmpty":"NormalEmpty").Visibility=rows.Count==0?Visibility.Visible:Visibility.Collapsed;
        for(int j=0;j<rows.Count;j++)list.Children.Add(Row(rows[j],j));
    }
    Border Row(Item item,int n){
        Border row=new Border{Tag=item,Height=60,CornerRadius=new CornerRadius(5),Background=Brushes.Transparent,BorderThickness=new Thickness(1),Focusable=true,Cursor=Cursors.Hand,ToolTip=item.Title+Ui.T("\n拖动排序 · 双击切换 · Alt + ↑ / ↓ 移动","\nDrag to reorder · Double-click to switch · Alt + ↑ / ↓ to move")};
        AutomationProperties.SetName(row,(item.Top?Ui.T("已置顶","Pinned "):Ui.T("普通窗口","Unpinned "))+(n+1)+Ui.T("，",", ")+item.Title);
        var g=new Grid{Margin=new Thickness(8,0,6,0)};
        row.Child=g;
        foreach(int size in new int[]{22,40,0,72})g.ColumnDefinitions.Add(new ColumnDefinition{Width=size==0?new GridLength(1,GridUnitType.Star):new GridLength(size)});
        var grip=new StackPanel{VerticalAlignment=VerticalAlignment.Center};
        for(int y=0;y<3;y++){
            var pair=new StackPanel{Orientation=Orientation.Horizontal};
            for(int x=0;x<2;x++)pair.Children.Add(new Ellipse{Width=3,Height=3,Fill=faint,Margin=new Thickness(1.5)});
            grip.Children.Add(pair);
        }
        g.Children.Add(grip);
        var img=new Image{Width=28,Height=28,Source=item.Icon,HorizontalAlignment=HorizontalAlignment.Left};
        RenderOptions.SetBitmapScalingMode(img,BitmapScalingMode.HighQuality);Grid.SetColumn(img,1);g.Children.Add(img);
        var desc=new StackPanel{VerticalAlignment=VerticalAlignment.Center,Margin=new Thickness(0,0,6,0)};
        Grid.SetColumn(desc,2);g.Children.Add(desc);
        var title=Text(item.Title,13.5,Color("#162638"));title.FontWeight=FontWeights.DemiBold;
        desc.Children.Add(title);
        var subtitle=Text((item.Top?Ui.T("第 "+(n+1)+" 层  ·  ","Layer "+(n+1)+"  ·  "):"")+item.App+(item.Min?Ui.T("  ·  已最小化","  ·  Minimized"):""),12,muted);
        subtitle.Margin=new Thickness(0,3,0,0);desc.Children.Add(subtitle);
        var btn=new Button{Content=item.Top?Ui.T("取消置顶","Unpin"):Ui.T("置顶","Pin"),FontSize=12,Height=30,Padding=new Thickness(4,0,4,0),Width=item.Top?70:54,
            HorizontalAlignment=HorizontalAlignment.Right,Foreground=item.Top?muted:blue,
            BorderBrush=item.Top?Color("#DBE3EA"):Color("#C7E2FB"),Background=item.Top?Brushes.White:Color("#F0F7FF")};
        AutomationProperties.SetName(btn,btn.Content+" "+item.Title);
        Grid.SetColumn(btn,3);g.Children.Add(btn);
        btn.Click+=delegate{Move(item,!item.Top,0);};
        row.MouseEnter+=delegate{if(!dragging)row.Background=Color("#F0F6FD");};
        row.MouseLeave+=delegate{row.Background=Brushes.Transparent;};
        row.GotKeyboardFocus+=delegate{row.BorderBrush=blue;};
        row.LostKeyboardFocus+=delegate{row.BorderBrush=null;};
        row.MouseLeftButtonDown+=delegate(object s,MouseButtonEventArgs e){
            if(busy || btn.IsMouseOver || source!=null)return;
            e.Handled=true;row.Focus();
            if(e.ClickCount==2){Desk.Activate(item);return;}
            start=e.GetPosition(board);source=row;
            if(!Mouse.Capture(win,CaptureMode.Element))source=null;
        };
        return row;
    }
    void FocusItem(Item item,bool scroll){
        foreach(Border row in top.Children.Cast<Border>().Concat(normal.Children.Cast<Border>()))
            if(((Item)row.Tag).H==item.H){if(win.IsActive)row.Focus();if(scroll)row.BringIntoView();break;}
    }
    void OnKey(object sender,KeyEventArgs e){
        Key k=e.Key==Key.System?e.SystemKey:e.Key;
        if(k==Key.Escape){if(source!=null)Cancel();else win.Close();e.Handled=true;return;}
        if(k==Key.F5){Refresh(true);e.Handled=true;return;}
        var row=Keyboard.FocusedElement as Border;
        var item=row==null?null:row.Tag as Item;
        if(item==null || source!=null || busy)return;
        if(k==Key.Space){Move(item,!item.Top,0);e.Handled=true;}
        else if(k==Key.Enter){Desk.Activate(item);e.Handled=true;}
        else if(k==Key.Up||k==Key.Down){
            int delta=k==Key.Up?-1:1;
            if(Keyboard.Modifiers==ModifierKeys.Alt){
                var group=items.Where(r=>r.Top==item.Top).ToList();
                int to=group.IndexOf(item)+delta;
                if(to>=0 && to<group.Count)Move(item,item.Top,to);
                else if(to<0 && !item.Top)Move(item,true,top.Children.Count);
                else if(to>=group.Count && item.Top)Move(item,false,0);
            }else{
                int to=items.IndexOf(item)+delta;
                if(to>=0&&to<items.Count)FocusItem(items[to],true);
            }
            e.Handled=true;
        }
    }
    void Motion(object sender,MouseEventArgs e){
        if(source==null)return;
        if(e.LeftButton!=MouseButtonState.Pressed){Cancel();return;}
        Point p=e.GetPosition(board);
        if(!dragging && (p-start).Length<5)return;
        if(!dragging){
            dragging=true;source.Opacity=0.35;Mouse.OverrideCursor=Cursors.SizeAll;
            overlay.Visibility=Visibility.Visible;edge.Start();
        }
        UpdateDrag(p);
    }
    double Y(FrameworkElement el){return el.TranslatePoint(new Point(0,0),board).Y;}
    void UpdateDrag(Point p){
        validDrop=p.X>=0 && p.X<board.ActualWidth && p.Y>=0 && p.Y<board.ActualHeight;
        overlay.Visibility=validDrop?Visibility.Visible:Visibility.Collapsed;
        if(!validDrop)return;
        dropTop=p.Y<Y(El<StackPanel>("NormalGroup"));
        var list=dropTop?top:normal;
        index=0;double line=Y(list)+list.ActualHeight;
        foreach(Border r in list.Children){
            if(r==source)continue;
            if(p.Y<Y(r)+r.ActualHeight/2){line=Y(r);break;}index++;
        }
        if(list.Children.Count==0){var blank=El<FrameworkElement>(dropTop?"TopEmpty":"NormalEmpty");line=Y(blank)+blank.ActualHeight-4;}
        var marker=El<Border>("Marker");marker.Width=Math.Max(0,list.ActualWidth);
        Canvas.SetLeft(marker,list.TranslatePoint(new Point(),board).X);Canvas.SetTop(marker,Math.Max(0,Math.Min(board.ActualHeight-3,line-1)));
        var badge=El<Border>("Badge");
        El<TextBlock>("DropText").Text=Ui.T((dropTop?"置顶":"普通")+"  ·  第 "+(index+1)+" 位",
            (dropTop?"Pinned":"Unpinned")+"  ·  #"+(index+1));
        Canvas.SetLeft(badge,Math.Max(2,Math.Min(p.X+13,board.ActualWidth-124)));
        Canvas.SetTop(badge,Math.Max(1,Math.Min(p.Y+15,board.ActualHeight-36)));
    }
    void Cancel(){
        if(source!=null)source.Opacity=1;
        source=null;dragging=false;edge.Stop();Mouse.OverrideCursor=null;overlay.Visibility=Visibility.Collapsed;
        if(Mouse.Captured==win)Mouse.Capture(null);
    }
    void Release(object sender,MouseButtonEventArgs e){
        if(source==null)return;
        if(dragging)UpdateDrag(e.GetPosition(board));
        var item=(Item)source.Tag;
        bool apply=validDrop&&dragging;
        Cancel();e.Handled=true;
        if(apply)Move(item,dropTop,index);
    }
    async void Move(Item item,bool dest,int position){
        if(busy)return;
        var peers=items.Where(i=>i.Top==dest&&i.H!=item.H).ToList();
        int pos=Math.Max(0,Math.Min(peers.Count,position));
        if(item.Top==dest && items.Where(i=>i.Top==dest).ToList().IndexOf(item)==pos)return;
        busy=true;
        string error=null;
        try{
            error=await Desk.Move(item,dest,pos==0?null:peers[pos-1]);
        }catch{error=Ui.T("窗口状态已变化，请重试","Window changed. Try again.");}
        busy=false;
        if(!win.IsLoaded)return;
        Refresh(true);
        int actual=items.Where(i=>i.Top==dest).ToList().FindIndex(i=>i.H==item.H);
        if(error==null && actual!=pos)error=Ui.T("窗口层级受应用限制","App controls window order");
        Note(error??(dest?Ui.T("已置顶 · 第 "+(pos+1)+" 层","Pinned · Layer "+(pos+1)):
            item.Top?Ui.T("已取消置顶","Unpinned"):Ui.T("已调整窗口顺序","Order updated")),error!=null);
        FocusItem(item,true);
    }
    [STAThread] public static void Main(){
        bool first;
        using(var mutex=new Mutex(true,@"Local\WindowLayers.3CA3E7AF",out first)){
            if(Desk.Ready() && Desk.Language(0)==0){
                MessageBox.Show(Ui.T("请从托盘退出旧版窗口置顶，再打开新版管理面板。",
                    "Exit the older version from the system tray, then reopen WindowPinMenu."),Ui.AppName);
                return;
            }
            if(!first){Desk.Reveal();return;}
            if(!Desk.Ready()){
                string path=System.IO.Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"WindowPinMenu.exe");
                if(File.Exists(path))Process.Start(path,"/background");
                for(int i=0;i<40&&!Desk.Ready();i++)Thread.Sleep(60);
                if(!Desk.Ready()){MessageBox.Show(Ui.T("未找到配套的窗口置顶后台程序。","Could not start the WindowPinMenu background app."),Ui.AppName);return;}
            }
            var app=new Application();
            var panel=new PanelUI();
            app.Run(panel.win);
        }
    }
}
