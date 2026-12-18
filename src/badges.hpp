#pragma once
#include <uiautomationclient.h>
namespace codex {
inline int petKind(const wchar_t* name){
    if(!name)return 0;
    auto prefix=[&](const wchar_t* n){
        size_t count=wcslen(n);
        return !wcsncmp(n,name,count)&&(!name[count]||name[count]==L' '||name[count]==L','||name[count]==L'，');
    };
    return prefix(L"银狼·3D")?3:prefix(L"银狼")?2:1;
}
inline bool validTile(const RECT& box,const RECT& tile){
    int h=tile.bottom-tile.top,w=tile.right-tile.left;
    return w>=32&&h>=32&&h<=880&&w<=800&&fabs(double(w)/h-192./208.)<.07&&
            tile.left>=box.left&&tile.top>=box.top&&tile.bottom<=box.bottom&&tile.right<=box.right;
}
inline bool waitBadge(const wchar_t* s){
    for(auto term:{L"Needs input",L"Needs approval",L"Waiting for input",L"Waiting on approval",
        L"Waiting on user input",L"Waiting for approval",L"Waiting for user input",L"Needs attention",
        L"需要输入",L"需要你输入",L"需要你的输入",L"需要用户输入",L"等待用户输入",L"等待输入",
        L"等待你输入",L"等待你的输入",L"需要确认",L"需要批准",L"等待确认",L"等待批准",L"等待审批",
        L"需要回应",L"需要回复",L"需要你确认",L"需要你的确认",L"需要提供输入",L"需要操作",
        L"需要回應",L"需要輸入",L"需要確認",L"等待輸入",L"等待核准"})
        if(!_wcsicmp(s,term))return true;
    return false;
}
inline bool runBadge(const wchar_t* s){
    return !_wcsicmp(s,L"Running")||!_wcsicmp(s,L"Working")||!wcscmp(s,L"正在运行")||
           !wcscmp(s,L"运行中")||!wcscmp(s,L"執行中");
}
// Restrict accessibility reads to the desktop avatar and its own status icons.
// No dialog, conversation or task titles. Never invokes an accessibility action.
struct Badges {
    ComPtr<IUIAutomation> ui;
    ComPtr<IUIAutomationCondition> filter;
    ComPtr<IUIAutomationCacheRequest> cache;
    bool init(){
        static constexpr GUID cls={0xe22ad333,0xb25f,0x460c,{0x83,0xd0,0x05,0x81,0x10,0x73,0x95,0xc9}};
        if(FAILED(CoCreateInstance(cls,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&ui))))return false;
        ComPtr<IUIAutomation2> timed;
        if(SUCCEEDED(ui.As(&timed))){timed->put_ConnectionTimeout(500);timed->put_TransactionTimeout(500);}
        ComPtr<IUIAutomationCondition> img,group;
        VARIANT value{};value.vt=VT_I4;value.lVal=UIA_ImageControlTypeId;
        if(FAILED(ui->CreatePropertyCondition(UIA_ControlTypePropertyId,value,&img)))return false;
        value.lVal=UIA_GroupControlTypeId;
        if(FAILED(ui->CreatePropertyCondition(UIA_ControlTypePropertyId,value,&group)))return false;
        return SUCCEEDED(ui->CreateCacheRequest(&cache))&&SUCCEEDED(cache->AddProperty(UIA_ControlTypePropertyId))
            &&SUCCEEDED(cache->AddProperty(UIA_ClassNamePropertyId))&&SUCCEEDED(ui->CreateOrCondition(img.Get(),group.Get(),&filter));
    }
    static BOOL CALLBACK candidate(HWND hwnd,LPARAM arg){
        if(!IsWindowVisible(hwnd)||IsIconic(hwnd)||!(GetWindowLongPtrW(hwnd,GWL_EXSTYLE)&WS_EX_TOPMOST))return TRUE;
        wchar_t cls[96]{};GetClassNameW(hwnd,cls,96);
        if(wcsncmp(cls,L"Chrome_WidgetWin_",17))return TRUE;
        DWORD pid=0;GetWindowThreadProcessId(hwnd,&pid);
        HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
        if(!process)return TRUE;
        wchar_t file[4096]{};DWORD n=4096;
        BOOL ok=QueryFullProcessImageNameW(process,0,file,&n);CloseHandle(process);
        const wchar_t* name=ok?wcsrchr(file,L'\\'):nullptr;
        if(name&&(!_wcsicmp(name,L"\\ChatGPT.exe")||!_wcsicmp(name,L"\\Codex.exe")))
            reinterpret_cast<vector<HWND>*>(arg)->push_back(hwnd);
        return TRUE;
    }
    void sample(Sample& out){
        if(!filter)return;
        vector<HWND> candidates;
        EnumWindows(candidate,reinterpret_cast<LPARAM>(&candidates));
        for(HWND w:candidates){
            RECT start{},tile{};DWORD owner=0;
            if(!GetWindowRect(w,&start)||!GetWindowThreadProcessId(w,&owner))continue;
            int kind=0;
            ComPtr<IUIAutomationElement> root;
            ComPtr<IUIAutomationElementArray> elements;
            if(FAILED(ui->ElementFromHandle(w,&root))||!root)continue;
            if(FAILED(root->FindAllBuildCache(TreeScope_Descendants,filter.Get(),cache.Get(),&elements))||!elements)continue;
            int size=0;elements->get_Length(&size);
            bool avatar=false;
            vector<ComPtr<IUIAutomationElement>> badges;
            for(int i=0;i<size;++i){
                ComPtr<IUIAutomationElement> e;
                if(FAILED(elements->GetElement(i,&e))||!e)continue;
                BSTR c=nullptr;CONTROLTYPEID type=0;
                e->get_CachedClassName(&c);e->get_CachedControlType(&type);
                if(c&&(!wcsncmp(c,L"codex-avatar-button ",20)||!wcscmp(c,L"codex-avatar-button"))){
                    avatar=true;
                    BSTR name=nullptr;RECT rect{};
                    if(SUCCEEDED(e->get_CurrentName(&name))&&name&&SUCCEEDED(e->get_CurrentBoundingRectangle(&rect))){
                        kind=petKind(name);tile=rect;
                    }
                    SysFreeString(name);
                }
                if(c&&!wcscmp(c,L"sr-only")&&type==UIA_ImageControlTypeId)badges.push_back(e);
                SysFreeString(c);
            }
            if(!avatar||!IsWindowVisible(w))continue;
            out.overlay=true;
            RECT end{};
            if(kind>out.kind&&GetWindowRect(w,&end)&&EqualRect(&start,&end)){
                out.kind=kind;out.outer=start;out.tile=tile;
                if(validTile(start,tile)){
                    out.host=w;out.pid=owner;out.observed=GetTickCount64();
                }else{out.host=nullptr;out.pid=0;}
            }
            for(auto& e:badges){
                BSTR label=nullptr;
                if(SUCCEEDED(e->get_CurrentName(&label))&&label){
                    out.asking|=waitBadge(label);out.badgeRun|=runBadge(label);
                }
                SysFreeString(label);
            }
        }
    }
};
} // namespace codex
