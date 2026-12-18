// Exercise the actual renderer and handoff on an off-screen test surface,
// without initiating any request, click, or change to the desktop client.
#include "hybrid.cpp"
static int regionType(HWND w){
    HRGN r=CreateRectRgn(0,0,0,0);int type=GetWindowRgn(w,r);DeleteObject(r);return type;
}
static void test(){
    assert(codex::petKind(L"银狼·3D")==3&&codex::petKind(L"银狼·3D 正在运行")==3);
    assert(codex::petKind(L"银狼")==2&&codex::petKind(L"银狼·3Dplus")==1);
    HWND w=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"STATIC",L"Wolf test",
        WS_POPUP,-14000,-15000,720,590,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    assert(w);ShowWindow(w,SW_SHOWNOACTIVATE);
    HWND surface=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT,
        L"STATIC",L"Wolf test 2",WS_POPUP,-14000,-15000,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    assert(surface);
    {
        Hybrid h;h.born=h.last=seconds();h.win=surface;h.m.set(Role::Sync);
        h.monitor.c->epoch=1;
        codex::Sample s;
        s.host=w;s.pid=GetCurrentProcessId();s.overlay=true;s.kind=2;s.ready=true;s.active=1;
        auto sync=[&](int width=204,int height=223){
            GetWindowRect(w,&s.outer);
            int x=s.outer.left+50,y=s.outer.top+45;s.tile={x,y,x+width,y+height};
            s.observed=GetTickCount64();h.monitor.c->publish(s,1);h.due=0;h.update();
            s.done=s.failed=s.stopped=0;
        };
        sync();assert(!h.gfx&&!h.cover.enabled()&&!IsWindowVisible(surface));
        s.kind=3;sync();sync();
        assert(h.gfx&&h.drawn&&h.cover.cut.mine()&&h.cover.rescue.alive()&&IsWindowVisible(surface));
        HRGN check=CreateRectRgn(0,0,0,0);assert(GetWindowRgn(w,check)>1);
        assert(!PtInRegion(check,145,100)&&PtInRegion(check,146,300)&&PtInRegion(check,402,80));DeleteObject(check);
        for(int i=0;i<30;++i){h.last=seconds()-.046;sync();}
        assert(h.m.working()&&h.m.work>.98f);
        s.asking=true;sync();assert(h.m.needsInput&&h.reactions.calls==1);
        s.asking=false;s.done=1;sync();assert(!h.m.needsInput&&h.m.seq.act==Act::Cheer);
        for(int i=0;i<20;++i){h.last=seconds()-.14;sync();}
        assert(h.reactions.cheers==1&&h.m.working()&&h.m.seq.act==Act::None);
        s.failed=1;sync();assert(h.m.seq.act==Act::Fail);
        SetWindowPos(w,nullptr,-15000,-15000,640,500,SWP_NOZORDER|SWP_NOACTIVATE);
        h.update();assert(!h.cover.enabled()&&regionType(w)==0&&!IsWindowVisible(surface));
        sync(142,154);assert(h.cover.cut.mine()&&h.gfx->screen.size==154);
        RECT r{};GetWindowRect(surface,&r);
        assert(r.top==s.tile.top&&abs((r.left+r.right)-(s.tile.left+s.tile.right))<=1);
        h.update(POINT{s.tile.left+70,s.tile.top+50},false,true);
        assert(h.state==State::Native&&regionType(w)==0&&!IsWindowVisible(surface));
        h.update(POINT{s.tile.left+70,s.tile.top+50},true,false);
        assert(h.interact&&h.cover.cut.mine());
        h.hideUntil=0;sync();assert(h.cover.cut.mine());
        s.kind=1;sync();assert(!h.gfx&&!h.cover.enabled()&&!h.cover.rescue.alive()&&regionType(w)==0);
        s.kind=3;sync();assert(h.cover.cut.mine());
        ShowWindow(w,SW_HIDE);h.update();assert(!h.cover.enabled()&&regionType(w)==0);
        ShowWindow(w,SW_SHOWNOACTIVATE);sync();assert(h.cover.cut.mine());
        auto custom=CreateRectRgn(0,0,299,299);assert(SetWindowRgn(w,custom,TRUE));
        h.release();assert(regionType(w)==SIMPLEREGION);
        sync();assert(!h.cover.enabled()&&regionType(w)==SIMPLEREGION);
        SetWindowRgn(w,nullptr,TRUE);h.allowAt=0;sync();assert(h.cover.cut.mine());
        h.stop();assert(regionType(w)==0&&!IsWindowVisible(surface)&&!h.gfx);
        printf("PASS real D3D=%u attached=%u released=%u errors=%u. Name isolation, skin switch, controls, work, wait, cheer, failure, reposition, resize, mouse, hidden, existing region, exit.\n",
               h.drawn,h.attaches,h.released,h.issues);
        assert(h.drawn>50&&h.attaches==h.released&&!h.issues);
    }
    DestroyWindow(surface);DestroyWindow(w);
}
int main(int argc,char** argv){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(argc==2&&!strcmp(argv[1],"--restore-watch"))return recover();
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return 2;
    test();CoUninitialize();return 0;
}
