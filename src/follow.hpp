#pragma once
#include "turns.hpp"
#include "badges.hpp"
#include <atomic>
namespace codex {
// Only the worker touches SQLite and the avatar accessibility provider.
// A generation change invalidates late samples from a previous mode.
struct Monitor{
    struct Channel{
        HANDLE wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        atomic<bool> quit{false};
        atomic<unsigned> epoch{0}; // odd = running
        SRWLOCK guard=SRWLOCK_INIT;
        Sample latest;
        unsigned version=0;
        ~Channel(){if(wake)CloseHandle(wake);}
        void publish(Sample s,unsigned gen){
            AcquireSRWLockExclusive(&guard);
            if(gen==epoch.load()){
                if(version==gen&&s.selected()&&latest.selected()){
                    s.done+=latest.done;s.failed+=latest.failed;s.stopped+=latest.stopped;
                }
                latest=s;version=gen;
            }
            ReleaseSRWLockExclusive(&guard);
        }
        void run(bool com){
            Badges icons;
            bool ready=com&&icons.init();
            unique_ptr<Reader> reader;
            wstring root;
            unsigned session=0;ULONGLONG nextCheck=0,lostAt=0;
            Sample saved;
            while(!quit.load()){
                unsigned gen=epoch.load();
                if(!(gen&1)){
                    reader.reset();WaitForSingleObject(wake,INFINITE);continue;
                }
                if(session!=gen){reader.reset();session=gen;nextCheck=0;saved={};}
                Sample s;
                if(ready)icons.sample(s);
                ULONGLONG now=GetTickCount64();
                if(s.selected()){
                    lostAt=0;
                    if(!reader){reader=make_unique<Reader>();root=findRoot();nextCheck=0;}
                    if(now>=nextCheck){
                        Sample result;
                        if(!reader->poll(result,root))root=findRoot();
                        saved=result;nextCheck=now+730;
                    }
                    s.ready=saved.ready;s.questionsReady=saved.questionsReady;s.asking|=saved.asking;
                    s.active=saved.active;s.done=saved.done;s.failed=saved.failed;s.stopped=saved.stopped;
                    saved.done=saved.failed=saved.stopped=0;
                }else{
                    if(!lostAt)lostAt=now;
                    if(s.kind||now-lostAt>1200){reader.reset();saved={};}
                }
                publish(s,gen);
                WaitForSingleObject(wake,s.selected()?370:s.overlay?1250:2300);
            }
        }
    };
    shared_ptr<Channel> c=make_shared<Channel>();
    HANDLE worker=nullptr;
    static DWORD WINAPI loop(LPVOID arg){
        unique_ptr<shared_ptr<Channel>> holder(static_cast<shared_ptr<Channel>*>(arg));
        bool com=SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
        try{(*holder)->run(com);}catch(...){/* Render and manual controls stay available. */}
        if(com)CoUninitialize();
        return 0;
    }
    void enable(bool on){
        if(!c->wake)return;
        if(on&&!worker){
            auto holder=new shared_ptr<Channel>(c);
            worker=CreateThread(nullptr,0,loop,holder,0,nullptr);
            if(!worker){delete holder;return;}
        }
        if(bool(c->epoch.load()&1)!=on){++c->epoch;SetEvent(c->wake);}
    }
    bool read(Sample& s){
        AcquireSRWLockExclusive(&c->guard);
        bool ok=(c->version&1)&&c->version==c->epoch.load();
        if(ok){s=c->latest;c->latest.done=c->latest.failed=c->latest.stopped=0;}
        ReleaseSRWLockExclusive(&c->guard);
        return ok;
    }
    ~Monitor(){
        if(!worker)return;
        c->quit=true;SetEvent(c->wake);
        WaitForSingleObject(worker,1500);CloseHandle(worker);
    }
};
struct Reactions{
    Sample state;
    deque<Act> pending;
    unsigned cheers=0,failures=0,calls=0,cancels=0;
    bool notified=false,automaticCall=false;
    double repeatAt=0;
    void clear(Motion& m){
        pending.clear();state={};notified=automaticCall=false;
        m.needsInput=m.linked=false;
    }
    bool apply(Motion& m,const Sample& s,bool busy,double now=seconds()){
        if(m.role!=Role::Sync||m.paused)return false;
        bool changed=state.ready!=s.ready||state.overlay!=s.overlay||state.active!=s.active||
                     state.asking!=s.asking||state.questionsReady!=s.questionsReady||s.stopped||s.failed||s.done;
        state=s;cancels+=s.stopped;
        for(int i=0;i<s.failed;++i)pending.push_back(Act::Fail);
        for(int i=0;i<s.done;++i)pending.push_back(Act::Cheer);
        bool linked=!s.asking&&(s.ready?s.active>0:s.badgeRun);
        if(m.linked!=linked){m.linked=linked;m.burstEnd=m.elapsed+.68;changed=true;}
        m.needsInput=s.asking;
        if(!s.asking){
            notified=false;
            if(automaticCall&&m.seq.act==Act::Call)m.seq.start(Act::None);
            automaticCall=false;
        }
        if(busy||m.seq.live())return changed;
        if(s.asking){
            if(notified&&now<repeatAt)return changed;
            m.play(Act::Call);notified=automaticCall=true;repeatAt=now+20.;++calls;return true;
        }
        if(pending.empty())return changed;
        Act a=pending.front();pending.pop_front();
        m.play(a);
        if(a==Act::Fail)++failures;else ++cheers;
        return true;
    }
};
} // namespace codex
