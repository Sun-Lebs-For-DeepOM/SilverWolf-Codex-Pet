#include "typing.hpp"
#include "follow.hpp"
#include "cover.hpp"
#include <wtsapi32.h>
#include <dbt.h>
#include <powrprof.h>
#include <cassert>
constexpr wchar_t className[]=L"WolfHybrid.Renderer.14";
constexpr wchar_t label[]=L"银狼·3D 联动";
constexpr GUID displaySetting={0x6fe69556,0x704a,0x47a0,{0x8f,0x24,0xc2,0x8d,0x93,0x6f,0xda,0x47}};
constexpr UINT trayMsg=WM_APP+10,stopMsg=WM_APP+11,resumeMsg=WM_APP+12;
static UINT shellRestart;
enum class State{Starting,Standby,Running,Native,Busy,Paused,Unavailable,Closed};
static const wchar_t* statusName(State s){
    static const wchar_t* names[]={L"启动中",L"等待选择银狼·3D",L"实时渲染中",L"原生交互中",
       L"等待原生窗口就绪",L"已暂停，使用原生动画",L"暂用原生动画",L"已退出"};
    return names[int(s)];
}
static wstring beside(const wchar_t* name){
    wchar_t path[4096]{};GetModuleFileNameW(nullptr,path,4096);
    wstring s=path;return s.substr(0,s.find_last_of(L'\\')+1)+name;
}
static bool motionAllowed(){
    BOOL allowed=TRUE;
    return !SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&allowed,0)||allowed;
}
static POINT cursor(){POINT p{};GetCursorPos(&p);return p;}
static int tileSize(const RECT& pet){return pet.bottom-pet.top;}
static Pose poseForPet(const Motion& m){
    Pose p=m.p;
    typing::apply(p);
    // Match the WebP exporter at rest. Preserve headroom at large pitch.
    p.scale=min(.302f,p.scale);p.hop-=.124f*max(0.f,1.f-abs(m.pitch)*1.1f);
    return p;
}
struct Hybrid {
    HWND win=nullptr;
    HPOWERNOTIFY display=nullptr;
    NOTIFYICONDATAW tray{};
    bool trayOk=false,paused=false,off=false,locked=false,closing=false,menu=false,rotating=false;
    bool animated=true,interact=false;
    int timerPeriod=0;POINT down{};
    float yaw=.018f,pitch=.035f;
    double last=0,due=0,allowAt=0,nextReport=0,born=0,hideUntil=0;
    ULONGLONG lastSeen=0;
    unsigned drawn=0,attaches=0,released=0,issues=0;
    codex::Monitor monitor;
    codex::Reactions reactions;
    codex::Sample sample;
    Motion m;
    Cover cover;
    unique_ptr<Renderer> gfx;
    State state=State::Starting;
    bool previousWait=false;
    bool on()const{return !paused&&!off&&!locked&&animated&&!closing;}
    void schedule(int ms){
        if(timerPeriod==ms||closing)return;
        KillTimer(win,1);timerPeriod=ms;
        if(ms)SetTimer(win,1,ms,nullptr);
    }
    void report(){
        FILE* f=_wfopen(beside(L"runtime.txt").c_str(),L"wt, ccs=UTF-8");
        if(!f)return;
        PROCESS_MEMORY_COUNTERS_EX mem{};mem.cb=sizeof(mem);
        GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&mem),sizeof(mem));
        fwprintf(f,L"pid=%lu\nstatus=%ls\nselected=%d\nkind=%d\noverlay=%d\ncovered=%d\nrenderer=%d\navatar=%ld x %ld\n",
            GetCurrentProcessId(),statusName(state),int(sample.selected()),sample.kind,int(sample.overlay),int(cover.enabled()),int(!!gfx),
            sample.tile.right-sample.tile.left,sample.tile.bottom-sample.tile.top);
        fwprintf(f,L"frames=%u\nattaches=%u\nreleases=%u\nissues=%u\ndb_ready=%d\nquestions_ready=%d\nactive_turns=%d\nneeds_input=%d\n",
            drawn,attaches,released,issues,int(sample.ready),int(sample.questionsReady),sample.active,int(sample.asking));
        fwprintf(f,L"cheers=%u\nfailures=%u\nreminders=%u\ninterrupted=%u\npending=%u\nseconds=%.1f\nworking_set_MiB=%.1f\n",
            reactions.cheers,reactions.failures,reactions.calls,reactions.cancels,unsigned(reactions.pending.size()),seconds()-born,mem.WorkingSetSize/1048576.);
        fclose(f);
    }
    void tip(){
        wstring text=wstring(label)+L" · "+statusName(state);
        if(state==State::Running&&sample.asking)text+=L" · 等待回应";
        lstrcpynW(tray.szTip,text.c_str(),128);
        if(trayOk)Shell_NotifyIconW(NIM_MODIFY,&tray);
    }
    void change(State next,bool event=false){
        bool changed=next!=state||previousWait!=sample.asking;
        state=next;previousWait=sample.asking;
        if(changed)tip();
        double now=seconds();
        if(changed||event||now>=nextReport){
            report();nextReport=now+(now-born<25?5:90);
        }
    }
    void addTray(){
        tray={};tray.cbSize=sizeof(tray);tray.uID=1;tray.hWnd=win;tray.uCallbackMessage=trayMsg;
        tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;tray.hIcon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1));
        trayOk=false;tip();trayOk=Shell_NotifyIconW(NIM_ADD,&tray);
    }
    void open(HWND w){
        win=w;born=last=seconds();m.set(Role::Sync);
        addTray();display=RegisterPowerSettingNotification(win,&displaySetting,DEVICE_NOTIFY_WINDOW_HANDLE);
        WTSRegisterSessionNotification(win,NOTIFY_FOR_THIS_SESSION);
        animated=motionAllowed();monitor.enable(on());schedule(180);report();
    }
    void release(){
        if(rotating){rotating=false;if(GetCapture()==win)ReleaseCapture();}
        if(cover.enabled())++released;
        cover.release();
        if(IsWindowVisible(win))ShowWindow(win,SW_HIDE);
        last=seconds();due=0;
    }
    void retire(){
        release();cover.stop();
        if(gfx){gfx.reset();m.set(Role::Sync);reactions.clear(m);}
    }
    void stop(){
        if(closing)return;
        closing=true;KillTimer(win,1);monitor.enable(false);
        retire();
        if(trayOk)Shell_NotifyIconW(NIM_DELETE,&tray);
        if(display)UnregisterPowerSettingNotification(display);
        WTSUnRegisterSessionNotification(win);change(State::Closed,true);
    }
    void listen(){
        monitor.enable(on());
        if(!on()){
            retire();sample={};lastSeen=0;change(State::Paused);
            schedule(paused||locked||off?0:1000);
        }else{last=seconds();schedule(140);}
    }
    void zero(){m.yaw=.018f;m.pitch=.035f;m.tilt=0;m.speed=0;due=0;}
    void popup(){
        if(menu)return;
        menu=true;release();
        HMENU h=CreatePopupMenu();
        auto item=[&](int n,const wchar_t* t){AppendMenuW(h,MF_STRING|(n?0:MF_GRAYED),n,t);};
        item(0,L"银狼·3D   /   Codex 联动 1.5.0");item(0,statusName(state));
        if(sample.selected()){
            wstring msg=sample.asking?L"等待你确认或回复":sample.ready?L"进行中的任务   "+to_wstring(sample.active):L"状态记录暂不可用";
            item(0,msg.c_str());
        }
        AppendMenuW(h,MF_SEPARATOR,0,nullptr);
        item(1,paused?L"启用实时 3D":L"暂停实时 3D，保留原生动画");
        item(2,L"恢复正面视角");
        item(0,L"按住 Shift 拖动可旋转视角");
        AppendMenuW(h,MF_SEPARATOR,0,nullptr);
        item(3,L"退出联动，恢复原生动画");
        SetForegroundWindow(win);POINT p=cursor();
        UINT cmd=TrackPopupMenuEx(h,TPM_RIGHTBUTTON|TPM_NONOTIFY|TPM_RETURNCMD,p.x,p.y,win,nullptr);
        DestroyMenu(h);menu=false;PostMessageW(win,WM_NULL,0,0);
        if(cmd==1){paused=!paused;listen();}
        if(cmd==2)zero();
        if(cmd==3)DestroyWindow(win);
    }
    void draw(double now){
        auto tile=sample.tile;
        int sz=tileSize(tile);
        int x=(tile.left+tile.right-sz)/2,y=tile.top;
        POINT p=cursor();float dx=(p.x-x)/float(sz)-.5f,dy=(p.y-y)/float(sz)-.3f;
        float focus=rotating||abs(remainderf(m.yaw,6.2831853f))>1.4f?0.f:1.f-smooth((sqrtf(dx*dx+dy*dy)-.6f)/3.8f);
        m.targetX=focus*clamp(dx*.36f,-.36f,.36f);m.targetY=focus*clamp(-dy*.32f,-.17f,.17f);
        m.tick(now-last);last=now;
        gfx->render(poseForPet(m),sz);++drawn;
        if(!sample.fresh()){release();return;}
        if(!cover.enabled()){
            // A new overlay is drawn and positioned while still hidden.
            gfx->screen.present(win,x,y);
            if(!cover.attach(sample)){release();allowAt=now+.45;change(State::Busy);return;}
            ++attaches;
            if(!SetWindowPos(win,HWND_TOPMOST,x,y,sz,sz,SWP_NOACTIVATE|SWP_SHOWWINDOW|SWP_NOOWNERZORDER))
                throw runtime_error("overlay");
        }else gfx->screen.present(win,x,y);
        due=now+typing::interval(m,rotating)*.001;
    }
    void update(POINT pt={-30000,-30000},bool shift=false,bool clicking=false){
        if(menu||closing)return;
        bool ok=motionAllowed();if(ok!=animated){animated=ok;listen();}
        if(!on())return;
        codex::Sample next{};
        if(!monitor.read(next))return;
        bool newObservation=lastSeen!=next.observed;
        bool shouldReport=sample.kind!=next.kind||sample.active!=next.active||sample.ready!=next.ready;
        sample=next;lastSeen=next.observed;
        double now=seconds();
        if(!sample.selected()){
            retire();change(State::Standby,shouldReport);schedule(270);return;
        }
        bool stale=!sample.fresh();
        if(cover.enabled()&&(stale||!cover.cut.same(sample)||!cover.rescue.alive()||(newObservation&&!cover.cut.mine())))release();
        RECT hoverArea=sample.tile;InflateRect(&hoverArea,18,18);
        bool turn=rotating||shift;
        // Ordinary mouse interactions go to the unmodified native pet. Hold
        // Shift for the dedicated orbit gesture on the 3D overlay.
        if(!turn&&(PtInRect(&hoverArea,pt)||(clicking&&!cover.enabled())))hideUntil=now+.18;
        bool native=!turn&&now<hideUntil;
        bool wait=stale||native||now<allowAt;
        bool event=reactions.apply(m,sample,wait||rotating);
        if(wait){
            release();change(stale?State::Busy:native?State::Native:state,event||shouldReport);
            schedule(native?33:110);return;
        }
        if(interact!=turn){
            LONG_PTR style=GetWindowLongPtrW(win,GWL_EXSTYLE);
            SetWindowLongPtrW(win,GWL_EXSTYLE,turn?style&~WS_EX_TRANSPARENT:style|WS_EX_TRANSPARENT);
            interact=turn;
        }
        if(!gfx){gfx=make_unique<Renderer>();last=seconds();due=0;}
        // Allow for Win32 timer jitter instead of skipping an entire tap.
        if(!cover.enabled()||now+(typing::fast(m.p)?.003:0.)>=due||event)draw(now);
        if(cover.enabled())change(State::Running,event||shouldReport);
        RECT approach=sample.tile;InflateRect(&approach,145,145);
        schedule(!cover.enabled()?95:rotating||PtInRect(&approach,pt)?16:typing::interval(m,false));
    }
    void tick(){
        try{
            bool shift=sample.selected()&&(GetAsyncKeyState(VK_SHIFT)&0x8000);
            bool clicking=sample.selected()&&((GetAsyncKeyState(VK_LBUTTON)&0x8000)||(GetAsyncKeyState(VK_RBUTTON)&0x8000));
            update(cursor(),shift,clicking);
        }
        catch(const exception&){
            ++issues;retire();allowAt=seconds()+5;change(State::Unavailable,true);schedule(300);
        }
    }
    LRESULT handle(UINT msg,WPARAM wp,LPARAM lp){
        if(msg==shellRestart){addTray();return 0;}
        switch(msg){
        case WM_TIMER:tick();return 0;
        case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
        case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:
            if(interact&&(GetAsyncKeyState(VK_SHIFT)&0x8000)){
                rotating=true;down=cursor();yaw=m.yaw;pitch=m.pitch;SetCapture(win);
            }else release();
            return 0;
        case WM_MOUSEMOVE:
            if(rotating){
                POINT now=cursor();int size=max(32,tileSize(sample.tile));
                m.yaw=remainderf(yaw+5.08f*(now.x-down.x)/size,6.2831853f);
                m.pitch=clamp(pitch+2.48f*(now.y-down.y)/size,-1.35f,1.35f);
                due=0;
            }
            return 0;
        case WM_LBUTTONUP:case WM_RBUTTONUP:
            rotating=false;if(GetCapture()==win)ReleaseCapture();return 0;
        case WM_CAPTURECHANGED:rotating=false;return 0;
        case WM_MBUTTONDOWN:zero();return 0;
        case WM_DISPLAYCHANGE:release();return 0;
        case WM_SETTINGCHANGE:animated=motionAllowed();listen();return 0;
        case WM_WTSSESSION_CHANGE:
            if(wp==WTS_SESSION_LOCK)locked=true;
            if(wp==WTS_SESSION_UNLOCK)locked=false;
            listen();return 0;
        case WM_POWERBROADCAST:
            if(wp==PBT_POWERSETTINGCHANGE&&lp){
                auto s=reinterpret_cast<POWERBROADCAST_SETTING*>(lp);
                if(IsEqualGUID(s->PowerSetting,displaySetting)&&s->DataLength>=4){off=s->Data[0]==0;listen();}
            }
            return TRUE;
        case trayMsg:
            if(lp==WM_RBUTTONUP||lp==WM_CONTEXTMENU)popup();
            if(lp==WM_LBUTTONDBLCLK){paused=!paused;listen();}
            return 0;
        case resumeMsg:paused=false;listen();return 0;
        case WM_QUERYENDSESSION:release();return TRUE;
        case WM_ENDSESSION:if(wp)stop();return 0;
        case stopMsg:case WM_CLOSE:DestroyWindow(win);return 0;
        case WM_DESTROY:stop();PostQuitMessage(0);return 0;
        }
        return DefWindowProcW(win,msg,wp,lp);
    }
};
static LRESULT CALLBACK dispatch(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    auto a=reinterpret_cast<Hybrid*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    if(a)return a->handle(msg,wp,lp);
    return DefWindowProcW(w,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,LPWSTR args,int){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(!wcscmp(args,L"--restore-watch"))return recover();
    bool stop=!wcscmp(args,L"--stop");
    HANDLE instance=CreateMutexW(nullptr,FALSE,L"Local\\SilverWolf.CodexHybrid.14");
    if(!instance)return 1;
    if(GetLastError()==ERROR_ALREADY_EXISTS||stop){
        if(HWND w=FindWindowW(className,label))PostMessageW(w,stop?stopMsg:resumeMsg,0,0);
        CloseHandle(instance);return 0;
    }
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return 2;
    {
        Hybrid app;
        shellRestart=RegisterWindowMessageW(L"TaskbarCreated");
        WNDCLASSW wc{};wc.hInstance=h;wc.lpszClassName=className;wc.lpfnWndProc=dispatch;
        wc.hCursor=LoadCursorW(nullptr,IDC_HAND);wc.hIcon=LoadIconW(h,MAKEINTRESOURCEW(1));
        if(!RegisterClassW(&wc))return 3;
        HWND w=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT,
            className,label,WS_POPUP,0,0,32,32,nullptr,nullptr,h,nullptr);
        if(!w)return 4;
        SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(&app));
        app.open(w);
        MSG msg{};
        while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
        app.stop();
    }
    CoUninitialize();CloseHandle(instance);return 0;
}
