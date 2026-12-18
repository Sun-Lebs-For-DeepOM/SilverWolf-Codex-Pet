#pragma once
// Codex Desktop on Windows. Use the system SQLite library in read-only mode.
// Keep only opaque turn keys and timestamps in memory, never conversation data.
#include <ctime>
#include <map>
#include <deque>
namespace codex {
struct Sample{
    HWND host=nullptr;
    RECT outer{},tile{};
    DWORD pid=0;
    int kind=0; // 0 missing, 1 other pet, 2 original Silver Wolf, 3 our hybrid pet
    ULONGLONG observed=0;
    bool ready=false,overlay=false,asking=false,badgeRun=false,questionsReady=false;
    int active=0,done=0,failed=0,stopped=0;
    bool selected()const{return host&&pid&&kind==3;}
    bool fresh()const{
        DWORD id=0;RECT now{};
        return selected()&&GetTickCount64()-observed<1650&&IsWindowVisible(host)&&!IsIconic(host)
            &&GetWindowThreadProcessId(host,&id)&&id==pid&&GetWindowRect(host,&now)&&EqualRect(&now,&outer);
    }
};
struct Turn{
    string thread,id,status;
    int64_t start=0,end=0;
    string key()const{return thread+"/"+id;}
};
struct Ledger{
    map<string,Turn> current;
    map<string,int64_t> seen;
    int64_t last=0;
    Sample update(const vector<Turn>& rows,int64_t now){
        Sample out;out.ready=true;
        // A new session, wake from sleep or a clock change sets a fresh baseline.
        bool continuous=last&&now>=last&&now-last<=12;
        map<string,Turn> next;
        for(auto& t:rows){
            auto k=t.key();
            if(t.status=="inProgress"){
                if(t.start>now-86400&&t.start<=now+30)next[k]=t;
                continue;
            }
            if(t.status!="completed"&&t.status!="failed"&&t.status!="interrupted")continue;
            if(seen.count(k))continue;
            seen[k]=now;
            bool fast=t.start>=last&&t.end>=last&&t.end<=now+2;
            if(!continuous||(!current.count(k)&&!fast))continue;
            if(t.status=="completed")++out.done;
            if(t.status=="failed")++out.failed;
            if(t.status=="interrupted")++out.stopped;
        }
        for(auto i=seen.begin();i!=seen.end();)
            if(now-i->second>90)i=seen.erase(i);else ++i;
        current.swap(next);last=now;out.active=(int)current.size();
        return out;
    }
};
inline wstring envPath(const wchar_t* name){
    wchar_t path[4096]{};DWORD n=GetEnvironmentVariableW(name,path,4096);
    return n&&n<4096?path:L"";
}
inline wstring findRoot(){
    // Installer writes UTF-16LE without BOM next to the executable.
    wchar_t path[4096]{};
    DWORD n=GetModuleFileNameW(nullptr,path,4096);
    if(n && n<4096){
        wstring exe(path);
        auto cfg=exe.substr(0,exe.find_last_of(L'\\')+1)+L"codex-home.txt";
        if(auto f=_wfopen(cfg.c_str(),L"rb")){
            size_t count=fread(path,sizeof(wchar_t),4095,f);
            fclose(f);
            return wstring(path,count);
        }
    }
    auto root=envPath(L"CODEX_HOME"),profile=envPath(L"USERPROFILE");
    if(root.empty()&&!profile.empty())root=profile+L"\\.codex";
    return root;
}
inline string utf8(const wstring& s){
    int n=WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
    string result(n,'\0');
    WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),result.data(),n,nullptr,nullptr);
    return result;
}
struct sqlite3;struct sqlite3_stmt;
struct Sql{
    HMODULE dll=LoadLibraryExW(L"winsqlite3.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    template<class T>T proc(const char* name){return dll?reinterpret_cast<T>(GetProcAddress(dll,name)):nullptr;}
    using Db=sqlite3*;using St=sqlite3_stmt*;
    int (*open)(const char*,Db*,int,const char*)=proc<decltype(open)>("sqlite3_open_v2");
    int (*close)(Db)=proc<decltype(close)>("sqlite3_close");
    int (*timeout)(Db,int)=proc<decltype(timeout)>("sqlite3_busy_timeout");
    int (*prepare)(Db,const char*,int,St*,const char**)=proc<decltype(prepare)>("sqlite3_prepare_v2");
    int (*finalize)(St)=proc<decltype(finalize)>("sqlite3_finalize");
    int (*step)(St)=proc<decltype(step)>("sqlite3_step");
    int (*reset)(St)=proc<decltype(reset)>("sqlite3_reset");
    int (*bind)(St,int,const char*,int,void(*)(void*))=proc<decltype(bind)>("sqlite3_bind_text");
    int (*number)(St,int,int64_t)=proc<decltype(number)>("sqlite3_bind_int64");
    int64_t (*integer)(St,int)=proc<decltype(integer)>("sqlite3_column_int64");
    const unsigned char* (*column)(St,int)=proc<decltype(column)>("sqlite3_column_text");
    bool ok()const{return open&&close&&timeout&&prepare&&finalize&&step&&reset&&bind&&number&&integer&&column;}
    string text(St s,int n){auto p=column(s,n);return p?reinterpret_cast<const char*>(p):"";}
    bool connect(Db& db,const wstring& file){
        return ok()&&open(utf8(file).c_str(),&db,1 /* SQLITE_OPEN_READONLY */,nullptr)==0&&timeout(db,45)==0;
    }
    ~Sql(){if(dll)FreeLibrary(dll);}
};
// Codex Desktop persists async input cards as structured questions, even while
// the turn is running. Keep JSON processing inside SQLite. Return only the
// ordinal of the first unmatched card. The upper bound also supports replay.
inline constexpr char unmatched[]=
    "SELECT q.rollout_ordinal FROM thread_items q WHERE q.thread_id=?1 AND q.turn_id=?2 "
    "AND q.rollout_ordinal>=?3 AND q.rollout_ordinal<=?4 AND q.item_type='agentMessage' "
    "AND json_array_length(q.item_json,'$.questions')>0 "
    "AND NOT EXISTS (SELECT 1 FROM thread_items r WHERE r.thread_id=q.thread_id AND r.turn_id=q.turn_id "
    "AND r.item_type='userMessage' AND r.rollout_ordinal>q.rollout_ordinal AND r.rollout_ordinal<=?4 "
    "AND instr(json_extract(r.item_json,'$.content[0].text'),'<send_user_message_question_reply>')=1 "
    "AND instr(json_extract(r.item_json,'$.content[0].text'),q.item_id)>0) "
    "ORDER BY q.rollout_ordinal LIMIT 1";
inline int64_t firstOpen(Sql& sql,Sql::St stmt,const Turn& t,int64_t from,int64_t through){
    int64_t result=-2;
    if(!sql.bind(stmt,1,t.thread.c_str(),-1,nullptr)&&!sql.bind(stmt,2,t.id.c_str(),-1,nullptr)
       &&!sql.number(stmt,3,from)&&!sql.number(stmt,4,through)){
        int rc=sql.step(stmt);
        if(rc==100)result=sql.integer(stmt,0);
        if(rc==101)result=-1;
    }
    sql.reset(stmt);sql.bind(stmt,1,nullptr,0,nullptr);sql.bind(stmt,2,nullptr,0,nullptr);
    return result;
}
class Reader {
    Sql sql;
    Sql::Db history=nullptr,metadata=nullptr;
    Sql::St tail=nullptr,byKey=nullptr,eligible=nullptr;
    Sql::St latest=nullptr,question=nullptr;
    struct Cursor{int64_t through=-1,pending=-1;};
    map<string,Cursor> cursors;
    int64_t high=0;
    Ledger ledger;
    bool init(const wstring& root){
        bool ok=!root.empty()&&sql.connect(history,root+L"\\thread_history_1.sqlite")
            &&sql.connect(metadata,root+L"\\state_5.sqlite")
            &&!sql.prepare(history,"SELECT rowid,thread_id,turn_id,status,started_at,completed_at "
                "FROM (SELECT rowid,thread_id,turn_id,status,started_at,completed_at,rollout_ordinal "
                "FROM thread_turns WHERE rowid>?1 ORDER BY rowid DESC LIMIT 2048) AS t "
                "WHERE t.rowid=(SELECT max(rowid) FROM thread_turns) OR "
                "(t.status='inProgress' AND NOT EXISTS (SELECT 1 FROM thread_turns AS n "
                "WHERE n.thread_id=t.thread_id AND n.rollout_ordinal>t.rollout_ordinal)) OR completed_at>=?2",
                -1,&tail,nullptr)
            &&!sql.prepare(history,"SELECT rowid,thread_id,turn_id,status,started_at,completed_at "
                "FROM thread_turns AS t WHERE thread_id=?1 AND turn_id=?2 AND "
                "(status!='inProgress' OR NOT EXISTS (SELECT 1 FROM thread_turns AS n WHERE "
                "n.thread_id=t.thread_id AND n.rollout_ordinal>t.rollout_ordinal))",-1,&byKey,nullptr)
            &&!sql.prepare(metadata,"SELECT 1 FROM threads WHERE id=?1 AND thread_source='user' "
                "AND source='vscode' AND originator='Codex Desktop' AND archived=0 "
                "AND attached_thread_parent_id IS NULL",-1,&eligible,nullptr);
        if(ok&&!sql.prepare(history,"SELECT rollout_ordinal FROM thread_items WHERE thread_id=?1 "
                "AND turn_id=?2 ORDER BY rollout_ordinal DESC LIMIT 1",-1,&latest,nullptr))
            sql.prepare(history,unmatched,-1,&question,nullptr);
        return ok;
    }
    void disconnect(){
        for(auto s:{tail,byKey,eligible,latest,question})if(s)sql.finalize(s);
        tail=byKey=eligible=latest=question=nullptr;
        if(history)sql.close(history);
        if(metadata)sql.close(metadata);
        history=metadata=nullptr;high=0;
    }
    Turn read(Sql::St s){
        return {sql.text(s,1),sql.text(s,2),sql.text(s,3),sql.integer(s,4),sql.integer(s,5)};
    }
    bool check(const string& thread,bool& keep){
        if(sql.bind(eligible,1,thread.c_str(),-1,nullptr))return false;
        int rc=sql.step(eligible);keep=rc==100;
        sql.reset(eligible);sql.bind(eligible,1,nullptr,0,nullptr);
        return rc==100||rc==101;
    }
    void questions(Sample& out){
        if(!latest||!question)return;
        out.questionsReady=true;
        for(auto i=cursors.begin();i!=cursors.end();)
            if(!ledger.current.count(i->first))i=cursors.erase(i);else ++i;
        for(auto& [key,t]:ledger.current){
            auto& c=cursors[key];
            sql.bind(latest,1,t.thread.c_str(),-1,nullptr);sql.bind(latest,2,t.id.c_str(),-1,nullptr);
            int rc=sql.step(latest);
            int64_t end=rc==100?sql.integer(latest,0):-1;
            sql.reset(latest);sql.bind(latest,1,nullptr,0,nullptr);sql.bind(latest,2,nullptr,0,nullptr);
            if(rc!=100&&rc!=101)out.questionsReady=false;
            else if(end!=c.through){
                int64_t from=end<c.through?0:c.pending>=0?c.pending:c.through+1;
                int64_t pending=firstOpen(sql,question,t,from,end);
                if(pending>=-1)c={end,pending};
                else out.questionsReady=false;
            }
            out.asking|=c.pending>=0;
        }
    }
    bool query(Sample& out,int64_t now){
        // Small overlap handles late metadata commits. Active turns stay pinned
        // even if a burst of background work pushes them out of the tail.
        int64_t top=high;
        if(sql.number(tail,1,max<int64_t>(0,high-12))||sql.number(tail,2,now-15))return false;
        vector<Turn> candidates,rows;
        int rc=0;
        while((rc=sql.step(tail))==100){
            top=max(top,sql.integer(tail,0));
            if(sql.integer(tail,5)>=now-15||(sql.text(tail,3)=="inProgress"&&sql.integer(tail,4)>now-86400))
                candidates.push_back(read(tail));
        }
        sql.reset(tail);if(rc!=101)return false;
        for(auto& t:candidates){
            if(ledger.current.count(t.key()))continue;
            bool keep=false;if(!check(t.thread,keep))return false;
            if(keep)rows.push_back(t);
        }
        for(auto& [key,t]:ledger.current){
            if(sql.bind(byKey,1,t.thread.c_str(),-1,nullptr)||sql.bind(byKey,2,t.id.c_str(),-1,nullptr))return false;
            rc=sql.step(byKey);
            if(rc==100)rows.push_back(read(byKey));
            sql.reset(byKey);sql.bind(byKey,1,nullptr,0,nullptr);sql.bind(byKey,2,nullptr,0,nullptr);
            if(rc!=100&&rc!=101)return false;
        }
        high=top;out=ledger.update(rows,now);questions(out);return true;
    }
public:
    Reader()=default;Reader(const Reader&)=delete;
    ~Reader(){disconnect();}
    bool poll(Sample& out,const wstring& root){
        if((history||init(root))&&query(out,time(nullptr)))return true;
        disconnect();return false;
    }
};
} // namespace codex
