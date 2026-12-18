using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Runtime.InteropServices.ComTypes;
using System.Linq;
using System.Diagnostics;
using System.Reflection;
using System.Text;
using System.Windows.Forms;
using System.Drawing;
using System.Collections.Generic;
[assembly: AssemblyVersion("1.5.0.0")]
[assembly: AssemblyTitle("Silver Wolf 3D Setup")]
class Setup {
    string app, link;
    const string exe="WolfHybrid.exe", config="codex-home.txt", marker="installed-v1.txt";
    static string[] art={"pet.json","silverwolf-3d.webp"};
    string FileAt(string name){return Path.Combine(app,name);}
    static string Pet(string home){return Path.Combine(home,"pets","silverwolf-3d");}
    public Setup(string local,string startup){
        app=Path.Combine(local,"SilverWolf-Codex-Pet");
        link=Path.Combine(startup,"SilverWolf-Codex-Pet.lnk");
    }
    static byte[] Data(string name){
        using(var s=Assembly.GetExecutingAssembly().GetManifestResourceStream(name))
        using(var b=new MemoryStream()){s.CopyTo(b);return b.ToArray();}
    }
    static bool Same(string path,string name){return File.Exists(path)&&File.ReadAllBytes(path).SequenceEqual(Data(name));}
    // IShellLinkW keeps paths in Unicode even when the system ANSI code page is Western.
    [ComImport, Guid("000214F9-0000-0000-C000-000000000046"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface ILink {
        void GetPath([Out,MarshalAs(UnmanagedType.LPWStr)] StringBuilder text,int size,IntPtr data,uint flags);
        void GetIDList(out IntPtr list);
        void SetIDList(IntPtr list);
        void GetDescription(IntPtr buffer,int size);
        void SetDescription([MarshalAs(UnmanagedType.LPWStr)] string value);
        void GetWorkingDirectory(IntPtr buffer,int size);
        void SetWorkingDirectory([MarshalAs(UnmanagedType.LPWStr)] string dir);
        void GetArguments(IntPtr buffer,int size);
        void SetArguments([MarshalAs(UnmanagedType.LPWStr)] string args);
        void GetHotkey(out short key);
        void SetHotkey(short key);
        void GetShowCmd(out int cmd);
        void SetShowCmd(int cmd);
        void GetIconLocation(IntPtr path,int size,out int index);
        void SetIconLocation([MarshalAs(UnmanagedType.LPWStr)] string path,int index);
        void SetRelativePath([MarshalAs(UnmanagedType.LPWStr)] string path,uint flags);
        void Resolve(IntPtr hwnd,uint flags);
        void SetPath([MarshalAs(UnmanagedType.LPWStr)] string path);
    }
    string Shortcut(bool create){
        var shell=(ILink)Activator.CreateInstance(Type.GetTypeFromCLSID(new Guid("00021401-0000-0000-C000-000000000046")));
        try{
            var file=(IPersistFile)shell;
            if(create){
                shell.SetPath(FileAt(exe));shell.SetWorkingDirectory(app);
                file.Save(link,true);
            }else file.Load(link,0);
            var path=new StringBuilder(4096);
            shell.GetPath(path,path.Capacity,IntPtr.Zero,4);
            return path.ToString();
        }finally{Marshal.ReleaseComObject(shell);}
    }
    static void Prune(string dir){
        if(Directory.Exists(dir)&&!Directory.EnumerateFileSystemEntries(dir).Any()&&
           (File.GetAttributes(dir)&FileAttributes.ReparsePoint)==0)Directory.Delete(dir);
    }
    void Install(string home,bool startup){
        if(!Directory.Exists(home)||!Path.IsPathRooted(home)||home.StartsWith(@"\\"))
            throw new IOException("请选择当前用户的本地 Codex 数据目录。");
        home=Path.GetFullPath(home);
        string pet=Pet(home);
        if(Directory.Exists(app)||File.Exists(link))throw new IOException("检测到已有程序或启动项，请先检查或卸载旧版。");
        bool existing=Directory.Exists(pet);
        if(existing&&!art.All(n=>Same(Path.Combine(pet,n),n)))throw new IOException("同名宠物内容不同，未覆盖。请先将旧文件夹移出 pets 备份。");
        var created=new Stack<string>();
        Action<string,byte[]> write=(p,b)=>{
            using(var f=new FileStream(p,FileMode.CreateNew,FileAccess.Write)){created.Push(p);f.Write(b,0,b.Length);}
        };
        try{
            Directory.CreateDirectory(app);
            write(FileAt(exe),Data(exe));
            write(FileAt(config),Encoding.Unicode.GetBytes(home));
            if(!existing){
                Directory.CreateDirectory(pet);
                foreach(var n in art.Reverse())write(Path.Combine(pet,n),Data(n));
            }
            write(FileAt(marker),Encoding.ASCII.GetBytes(existing?"shared":"owned"));
            if(startup){
                Shortcut(true);
                created.Push(link);
                if(!File.Exists(link)||!String.Equals(Shortcut(false),FileAt(exe),StringComparison.OrdinalIgnoreCase))throw new IOException("无法创建启动快捷方式。");
            }
        }catch{
            foreach(var file in created)File.Delete(file);
            if(!existing)Prune(pet);
            Prune(app);throw;
        }
    }
    void Remove(){
        string pet=Pet(File.ReadAllText(FileAt(config),Encoding.Unicode));
        if(File.Exists(FileAt(exe))&&!Same(FileAt(exe),exe))throw new IOException("程序版本不匹配，请用安装时的版本卸载。");
        if(File.Exists(link)&&String.Equals(Shortcut(false),FileAt(exe),StringComparison.OrdinalIgnoreCase))File.Delete(link);
        File.Delete(FileAt(exe));
        if(File.ReadAllText(FileAt(marker))=="owned"){
            foreach(string n in art){
                string file=Path.Combine(pet,n);
                if(Same(file,n))File.Delete(file);
            }
            Prune(pet);
        }
        foreach(string n in new[]{"runtime.txt",marker,config})File.Delete(FileAt(n));
        Prune(app);
    }
    static string DefaultHome(){
        string h=Environment.GetEnvironmentVariable("CODEX_HOME");
        return String.IsNullOrWhiteSpace(h)?Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile),".codex"):h;
    }
    void Show(){
        bool installed=File.Exists(FileAt(marker));
        var f=new Form{Text="银狼·3D   /   1.5.0",ClientSize=new Size(524,272),Font=new Font("Microsoft YaHei UI",9),StartPosition=FormStartPosition.CenterScreen,FormBorderStyle=FormBorderStyle.FixedDialog,MaximizeBox=false,AutoScaleMode=AutoScaleMode.Dpi};
        f.Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
        var title=new Label{Text="银狼·3D    /    Codex 桌宠",Font=new Font(f.Font.FontFamily,15,FontStyle.Bold),AutoSize=true,Location=new Point(20,16)};
        var desc=new Label{Text="Codex 数据目录（包含 pets 的上级目录）",AutoSize=true,Location=new Point(22,65)};
        var box=new TextBox{Text=installed?File.ReadAllText(FileAt(config),Encoding.Unicode):DefaultHome(),ReadOnly=installed,Location=new Point(24,91),Width=388};
        var browse=new Button{Text="浏览…",Enabled=!installed,Location=new Point(420,89),Size=new Size(80,29)};
        browse.Click+=delegate{using(var dialog=new FolderBrowserDialog()){dialog.SelectedPath=box.Text;if(dialog.ShowDialog()==DialogResult.OK)box.Text=dialog.SelectedPath;}};
        var login=new CheckBox{Text="登录 Windows 时启动联动程序",AutoSize=true,Location=new Point(24,134),Visible=!installed};
        var info=new Label{Text=installed?"卸载前请在托盘退出联动程序，切换到其他宠物。":"联动程序会在本机只读查询任务和确认状态，并临时覆盖宠物区域。",AutoSize=true,Location=new Point(22,172)};
        var go=new Button{Text=installed?"卸载":"安装并启动",Location=new Point(371,215),Size=new Size(129,36)};
        var start=new Button{Text="启动联动",Visible=installed,Location=new Point(224,215),Size=new Size(129,36)};
        start.Click+=delegate{try{if(!Same(FileAt(exe),exe))throw new IOException("请检查程序版本。");Process.Start(FileAt(exe));f.Close();}catch(Exception e){MessageBox.Show(e.Message);}};
        go.Click+=delegate{
            try{
                if(installed){
                    if(MessageBox.Show("移除本版安装的程序和宠物文件？","银狼·3D",MessageBoxButtons.YesNo)!=DialogResult.Yes)return;
                    Remove();MessageBox.Show("已卸载。请在 Codex 宠物页面刷新。");
                }else{
                    Install(box.Text.Trim(),login.Checked);
                    try{Process.Start(FileAt(exe));}catch(Exception e){MessageBox.Show("已安装，启动失败。"+e.Message);}
                    MessageBox.Show("请在 Codex 设置 → 宠物中刷新，选择并显示「银狼·3D」，再将鼠标移开。","安装完成");
                }
                f.Close();
            }catch(Exception e){MessageBox.Show(e.Message,"银狼·3D");}
        };
        f.Controls.AddRange(new Control[]{title,desc,box,browse,login,info,go,start});
        Application.Run(f);
    }
#if TEST
    static void Check(bool ok){if(!ok)throw new Exception("Setup test failed");}
    [STAThread] static void Main(){
        string root=Directory.CreateDirectory(Path.Combine(Path.GetTempPath(),"测试 Wolf "+Guid.NewGuid())).FullName;
        var s=new Setup(root,root);
        Environment.SetEnvironmentVariable("CODEX_HOME",root);
        Check(DefaultHome()==root);
        s.Install(root,true);
        Check(File.Exists(s.link)&&Same(s.FileAt(exe),exe)&&File.ReadAllText(s.FileAt(config),Encoding.Unicode)==root);
        Check(art.All(n=>Same(Path.Combine(Pet(root),n),n)));
        s.Remove();Check(!File.Exists(s.link)&&!Directory.Exists(s.app)&&!Directory.Exists(Pet(root)));
        Directory.CreateDirectory(Pet(root));
        foreach(var n in art)File.WriteAllBytes(Path.Combine(Pet(root),n),Data(n));
        s.Install(root,false);Check(!File.Exists(s.link));s.Remove();
        Check(art.All(n=>Same(Path.Combine(Pet(root),n),n)));
        string json=Path.Combine(Pet(root),art[0]);File.WriteAllText(json,"mine");
        try{s.Install(root,false);throw new Exception("conflict missed");}catch(IOException){}
        Check(File.ReadAllText(json)=="mine"&&!Directory.Exists(s.app));
        foreach(var n in art)File.Delete(Path.Combine(Pet(root),n));
        Prune(Pet(root));Prune(Path.Combine(root,"pets"));Prune(root);
        Console.WriteLine("PASS Unicode, custom home, startup, uninstall, shared files, conflict.");
    }
#else
    [STAThread] static void Main(){
        Application.EnableVisualStyles();
        try{new Setup(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),Environment.GetFolderPath(Environment.SpecialFolder.Startup)).Show();}
        catch(Exception e){MessageBox.Show(e.Message,"银狼·3D");}
    }
#endif
}
