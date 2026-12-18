#pragma once
// Only temporarily exclude the avatar rectangle. Never replace an existing
// non-default region. The backup sheet and all controls remain owned by Codex.
struct Cut {
    HWND win=nullptr;DWORD owner=0;
    RECT window{},avatar{};
    bool ownsWindow()const{
        DWORD pid=0;
        return win&&GetWindowThreadProcessId(win,&pid)&&pid==owner;
    }
    HRGN shape()const{
        RECT hole=avatar;
        OffsetRect(&hole,-window.left,-window.top);
        HRGN whole=CreateRectRgn(0,0,window.right-window.left,window.bottom-window.top);
        HRGN remove=CreateRectRgnIndirect(&hole);
        if(!whole||!remove||CombineRgn(whole,whole,remove,RGN_DIFF)<SIMPLEREGION){
            if(whole)DeleteObject(whole);whole=nullptr;
        }
        if(remove)DeleteObject(remove);
        return whole;
    }
    bool mine()const{
        if(!ownsWindow())return false;
        HRGN orig=shape(),now=CreateRectRgn(0,0,0,0);
        bool ok=orig&&now&&GetWindowRgn(win,now)>0&&EqualRgn(orig,now);
        if(orig)DeleteObject(orig);if(now)DeleteObject(now);
        return ok;
    }
    bool restore()const{
        return !mine()||SetWindowRgn(win,nullptr,TRUE)!=0;
    }
    bool same(const codex::Sample& s)const{
        return win==s.host&&owner==s.pid&&EqualRect(&window,&s.outer)&&EqualRect(&avatar,&s.tile);
    }
};
// A short, one-way anonymous pipe keeps the last cut in a small recovery
// process. A broken pipe after abnormal exit restores only an exact match.
static int recover(){
    HANDLE input=GetStdHandle(STD_INPUT_HANDLE);
    if(!input||GetFileType(input)!=FILE_TYPE_PIPE)return 1;
    Cut last{},next{};DWORD n=0;
    while(ReadFile(input,&next,sizeof(next),&n,nullptr)&&n==sizeof(next))last=next;
    if(last.win&&last.ownsWindow()&&codex::validTile(last.window,last.avatar)){
        vector<HWND> windows;
        codex::Badges::candidate(last.win,reinterpret_cast<LPARAM>(&windows));
        if(!windows.empty())last.restore();
    }
    CloseHandle(input);return 0;
}
class Rescue {
    HANDLE output=nullptr,child=nullptr;
    bool start(){
        wchar_t path[4096]{};
        if(!GetModuleFileNameW(nullptr,path,4096))return false;
        wstring arg=L"\""+wstring(path)+L"\" --restore-watch";
        SECURITY_ATTRIBUTES attr{sizeof(attr),nullptr,TRUE};
        HANDLE read=nullptr;
        if(!CreatePipe(&read,&output,&attr,4096))return false;
        SetHandleInformation(output,HANDLE_FLAG_INHERIT,0);
        STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);
        si.StartupInfo.dwFlags=STARTF_USESHOWWINDOW|STARTF_USESTDHANDLES;
        si.StartupInfo.wShowWindow=SW_HIDE;si.StartupInfo.hStdInput=read;
        SIZE_T size=0;InitializeProcThreadAttributeList(nullptr,1,0,&size);
        vector<BYTE> buffer(size);
        si.lpAttributeList=reinterpret_cast<PPROC_THREAD_ATTRIBUTE_LIST>(buffer.data());
        PROCESS_INFORMATION info{};
        if(InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&size)){
            if(UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,&read,sizeof(read),nullptr,nullptr)
                &&CreateProcessW(path,arg.data(),nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW,
                    nullptr,nullptr,&si.StartupInfo,&info)){
                child=info.hProcess;CloseHandle(info.hThread);
            }
            DeleteProcThreadAttributeList(si.lpAttributeList);
        }
        CloseHandle(read);
        if(!child){CloseHandle(output);output=nullptr;}
        return child;
    }
public:
    bool alive()const{return child&&WaitForSingleObject(child,0)==WAIT_TIMEOUT;}
    bool arm(const Cut& c){
        if(!alive()){close();if(!start())return false;}
        DWORD n=0;return WriteFile(output,&c,sizeof(c),&n,nullptr)&&n==sizeof(c);
    }
    void clear(){
        if(output){Cut empty{};DWORD n;WriteFile(output,&empty,sizeof(empty),&n,nullptr);}
    }
    void close(){
        if(output)CloseHandle(output);output=nullptr;
        if(child){WaitForSingleObject(child,300);CloseHandle(child);child=nullptr;}
    }
    ~Rescue(){close();}
};
struct Cover {
    Cut cut;Rescue rescue;
    bool enabled()const{return cut.win!=nullptr;}
    void release(){
        if(!cut.win)return;
        if(cut.restore())rescue.clear();
        else rescue.close();
        cut={};
    }
    void stop(){release();rescue.close();}
    bool attach(const codex::Sample& s){
        if(!s.fresh()||!codex::validTile(s.outer,s.tile))return false;
        if(enabled()&&cut.same(s)&&rescue.alive()&&cut.mine())return true;
        release();
        Cut next{s.host,s.pid,s.outer,s.tile};
        HRGN empty=CreateRectRgn(0,0,0,0);
        if(!empty)return false;
        int type=GetWindowRgn(s.host,empty);
        DeleteObject(empty);
        if(type!=ERROR||!rescue.arm(next))return false;
        HRGN region=next.shape();
        if(!region||!s.fresh()||!SetWindowRgn(s.host,region,TRUE)){
            if(region)DeleteObject(region);
            rescue.clear();return false;
        }
        cut=next;
        if(!cut.mine()){release();return false;}
        return true;
    }
    ~Cover(){stop();}
};
