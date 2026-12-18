#pragma once
#include "gfx.hpp"
inline double seconds(){
    LARGE_INTEGER t,frequency;QueryPerformanceCounter(&t);QueryPerformanceFrequency(&frequency);
    return double(t.QuadPart)/double(frequency.QuadPart);
}
inline float smooth(float u){
    u=clamp(u,0.f,1.f);return u*u*(3-2*u);
}
inline float approach(float a,float b,float amount){return a+clamp(b-a,-amount,amount);}
#include "sequence.hpp"
enum class Role {Free,Idle,Work,Sync};
struct Motion{
    Role role=Role::Free;
    Pose p;
    Sequence seq;
    double elapsed=0,nextBlink=2.8,blinkStart=-4,raiseStart=.32,burstEnd=1.98,nextFree=24;
    float work=0,headX=0,headY=0,tail=0,speed=0,tilt=0,yaw=.018f,pitch=.035f;
    float targetX=0,targetY=0;
    struct Joint {
        float pos=0,vel=0;
        void solve(float goal,float k,float drag,float h){
            vel+=((goal-pos)*k-drag*vel)*h;
            pos+=vel*h;
        }
    };
    Joint mid,end,turnDelay,temple;
    bool paused=false,linked=false,autoWork=false,eco=true,needsInput=false;
    uint32_t randomState=0x9671af47;
    float rand01(){randomState^=randomState<<13;randomState^=randomState>>17;randomState^=randomState<<5;return float(randomState&65535)/65535.f;}
    bool working()const{return role==Role::Work||(role==Role::Free&&autoWork)||(role==Role::Sync&&linked);}
    void set(Role newRole){
        linked=needsInput=false;
        seq.start(Act::None);
        role=newRole;autoWork=false;nextFree=elapsed+19+rand01()*14;paused=false;
        raiseStart=-4;burstEnd=elapsed+.8;
    }
    void toggle(){set(working()?Role::Idle:Role::Work);}
    void play(Act a){
        seq.start(a);raiseStart=-4;paused=false;burstEnd=elapsed+.42;
    }
    void wave(){play(Act::Wave);}
    void impulse(float v){speed=clamp(speed+v,-5.f,5.f);}
    bool busy()const{return elapsed<burstEnd||(work>.001f&&work<.999f)||(work==0&&working())||(work==1&&!working());}
    int interval(bool dragging)const{
        if(seq.live()||dragging||busy()||(elapsed-blinkStart<.23)||abs(speed)>.36f)return 33;
        if(working())return eco?46:32;
        if(abs(headX-targetX)>.019f||abs(headY-targetY)>.018f)return 42;
        return eco?100:67;
    }
    float height=0;
    void camera(){
        p.yaw=yaw;p.pitch=pitch;
        float strength=max(p.run,p.hang);
        p.scale=.323f-(.022f+.061f*p.sit)*abs(sinf(pitch))-.009f*p.wave-.014f*strength-.064f*p.air-.009f*p.cheer;
        p.hop=height;
    }
    void tick(double delta){
        if(paused){camera();return;}
        float dt=float(clamp(delta,.0,.15));
        elapsed+=dt;
        p=Pose{};
        Take a=seq.advance(dt);
        if(role==Role::Free&&elapsed>=nextFree){
            autoWork=!autoWork;
            nextFree=elapsed+(autoWork?8.+4.*rand01():33.+15.*rand01());
        }
        bool on=a.id==Act::WorkDemo?a.time<4.62f:a.id==Act::None&&working();
        on=on&&!seq.grabbed&&seq.release>.32f;
        work=approach(work,on?1.f:0.f,dt*(on?2.75f:seq.grabbed?6.7f:4.2f));
        if(elapsed>=nextBlink){
            blinkStart=elapsed-.036;nextBlink=elapsed+2.7+rand01()*3.3;
        }
        float blinkAge=float(elapsed-blinkStart);
        p.blink=smooth(blinkAge/.072f)*(1-smooth((blinkAge-.093f)/.125f));
        float greet=a.id==Act::Wave?a.time-.12f:float(elapsed-raiseStart);
        p.wave=gate(greet,0,.37f,1.14f,1.58f)*(1.f-work)*(1-seq.run)*(1-seq.hold);
        p.hop=.082f*gate(greet,0,.18f,.18f,.39f)*(1.f-work)*(1-seq.run)*(1-seq.hold);
        float oldX=headX,oldY=headY;
        float follow=1-expf(-9.f*dt);
        headX+=(targetX-headX)*follow;headY+=(targetY-headY)*follow;
        float goal=-.145f*headX-.103f*p.wave+.04f*sinf(1.94f*elapsed)+.019f*sinf(2.73f*elapsed);
        goal+=.07f*seq.run*sinf(seq.phase)-.084f*seq.hold+.105f*work*sinf(seq.clock*4.45f);
        turnDelay.vel+=1.8f*(headX-oldX)-1.36f*(headY-oldY);
        temple.vel+=1.8f*(oldX-headX);
        int steps=max(1,int(ceilf(dt*120)));float h=dt/steps;
        for(int j=0;j<steps;++j){
            speed+=((goal-tail)*82.f-speed*7.4f)*h;
            tail+=speed*h;
            mid.solve(clamp(tail,-.29f,.32f),103,10.7f,h);
            end.solve(mid.pos,76,8.3f,h);
            turnDelay.solve(.4f*headX-.08f*work,92,9.6f,h);
            temple.solve(-.13f*speed-.22f*headX+.19f*tilt,158,11.3f,h);
        }
        tilt*=expf(-7.4f*dt);
        p.work=smooth(work);
        p.time=float(fmod(elapsed,3600.0));
        p.gazeX=headX*(1-p.work*.76f);p.gazeY=headY*(1-p.work*.84f);
        p.tail=clamp(tail,-.33f,.34f);p.tilt=clamp(tilt,-.095f,.095f);
        p.middle=clamp(mid.pos,-.26f,.26f);p.tip=clamp(end.pos,-.25f,.265f);
        p.trail=clamp(turnDelay.pos,-.21f,.21f);p.fringe=clamp(temple.pos,-.16f,.16f);
        p.breath=.032f*sinf(p.time*2.06f)+.007f*sinf(p.time*4.12f+.28f);
        p.lean=.018f*sinf(1.21f*p.time+.1f);
        seq.animate(p,a,dt);
        // Keep the exclamation mark after waving until Codex clears the badge.
        if(needsInput&&!seq.grabbed&&(a.id==Act::None||a.id==Act::Call))
            p.prompt=max(p.prompt,.84f+.11f*sinf(3.8f*p.time));
        height=p.hop;
        camera();
    }
};
