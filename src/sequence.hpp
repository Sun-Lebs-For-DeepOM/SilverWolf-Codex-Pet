#pragma once
// All times are seconds. The clip clock is separate from the selected
// desktop mode so interrupting a pose never drops the user's work link.
enum class Act { None, Wave, RunLeft, RunRight, Lift, Jump, Cheer, Call, Fail, LookLeft, LookRight, Demo, WorkDemo };
inline float ramp(float t,float start,float end){return smooth((t-start)/(end-start));}
inline float gate(float t,float a,float b,float c,float d){return ramp(t,a,b)*(1-ramp(t,c,d));}
inline float blendf(float a,float b,float f){return a+(b-a)*f;}
inline float pulse(float v){return .5f+.5f*cosf(v);}
inline float span(Act a){
    switch(a){
    case Act::Jump:return 1.28f;
    case Act::Wave:return 1.92f;
    case Act::RunLeft:case Act::RunRight:return 2.05f;
    case Act::Lift:return 2.32f;
    case Act::Fail:return 3.06f;
    case Act::Demo:return 18.5f;
    case Act::WorkDemo:return 5.07f;
    case Act::Cheer:return 2.06f;
    case Act::Call:return 2.28f;
    case Act::LookLeft:case Act::LookRight:return 1.92f;
    default:return 0;
    }
}
struct Take{
    Act id;
    float time;
    static Take preview(float t){
        if(t<5.07f)return {Act::WorkDemo,t};
        if(t<7.12f)return {Act::RunRight,t-5.07f};
        if(t<9.17f)return {Act::RunLeft,t-7.12f};
        if(t<11.49f)return {Act::Lift,t-9.17f};
        if(t<12.77f)return {Act::Jump,t-11.49f};
        if(t<14.83f)return {Act::Cheer,t-12.77f};
        if(t<16.75f)return {Act::LookLeft,t-14.83f};
        return {Act::Wave,t-16.75f};
    }
};
struct Sequence{
    Act act=Act::None;
    float age=0,clock=0,phase=0,dragAge=0,release=10,hold=0,run=0,heading=0;
    float dx=0,dy=0,dragV=0,dragY=0,runHold=0,pace=0,fallSpeed=0;
    bool grabbed=false;
    void start(Act a){act=a;age=0;if(a==Act::Demo||a==Act::WorkDemo)clock=0;}
    void grab(){
        if(!grabbed){start(Act::None);dragAge=0;release=10;grabbed=true;}
    }
    void move(float x,float y){grab();dx+=x;dy+=y;}
    void drop(){
        if(!grabbed)return;
        grabbed=false;release=0;fallSpeed=clamp(abs(dragY)*.16f+hold*.63f+run*.64f,.38f,1.f);
        runHold=0;dx=dy=0;
    }
    bool live()const{return grabbed||age<span(act)||release<.77f||run>.002f||hold>.002f;}
    float travel()const{
        if(act!=Act::RunLeft&&act!=Act::RunRight)return 0;
        // Direction and feet stop before the body turns back.
        float u=clamp((age-.16f)/1.68f,0.f,1.f);
        float f=u<.125f?4*u*u:u>.875f?.875f-4*(1-u)*(1-u):u-.0625f;
        return f/.875f*(act==Act::RunLeft?-1.f:1.f);
    }
    Take advance(float dt){
        age+=dt;release+=dt;
        if(age>=span(act))act=Act::None;
        if(grabbed)dragAge+=dt;
        float elapsed=max(.009f,dt);
        float f=1-expf(-elapsed*18.f);
        dragV+=f*(clamp(dx/elapsed,-5.f,5.f)-dragV);
        dragY+=f*(clamp(dy/elapsed,-5.f,5.f)-dragY);
        dx=dy=0;
        if(grabbed&&abs(dragV)>.24f&&abs(dragV)>.85f*abs(dragY))runHold=.185f;
        else runHold=max(0.f,runHold-dt);
        Take a=act==Act::Demo?Take::preview(age):Take{act,age};
        bool jog=a.id==Act::RunLeft||a.id==Act::RunRight;
        float dir=heading>=0?1.f:-1.f;
        if(jog)dir=a.id==Act::RunRight?1.f:-1.f;
        else if(abs(dragV)>.18f)dir=copysignf(1.f,dragV);
        float runGoal=jog?gate(a.time,.02f,.25f,1.79f,2.03f):float(grabbed&&runHold>0);
        run=jog?runGoal:approach(run,runGoal,dt*(runGoal>run?7.8f:6.9f));
        heading=approach(heading,dir*run,dt*10);
        float lifted=a.id==Act::Lift?gate(a.time,.1f,.32f,1.55f,1.79f):float(grabbed)*(1-run);
        hold=approach(hold,lifted,dt*7.4f);
        hold=min(hold,1-run);
        pace=approach(pace,jog?1.f:clamp(.66f+abs(dragV)*.25f,.68f,1.34f),dt*6);
        phase=fmodf(phase+dt*(10.75f*pace),6.2831853f);
        return a;
    }
    // Re-stage the eight original drawings in depth, with holds between
    // bursts. The last typing beat blends into the next upright display.
    void terminal(Pose& p,float dt){
        if(p.work<.002f){clock=0;return;}
        if(p.work>.62f)clock=fmodf(clock+dt,4.55f);
        float t=clock,w=p.work;
        p.upright=1-ramp(t,.30f,.78f)+ramp(t,4.11f,4.55f);
        p.spread=gate(t,.36f,.74f,.82f,1.09f);
        p.keying=gate(t,.82f,1.16f,1.94f,2.21f)+gate(t,3.35f,3.67f,4.03f,4.38f);
        p.stroke=ramp(t,2.10f,2.67f);
        p.traces=gate(t,2.12f,2.37f,2.66f,2.96f);
        p.lockOn=gate(t,2.52f,2.78f,2.91f,3.10f);
        p.confirm=gate(t,2.91f,3.07f,3.36f,3.57f);
        p.reach=gate(t,1.91f,2.14f,2.26f,2.61f);
        p.checkPose=gate(t,2.44f,2.69f,3.33f,3.65f);
        p.unfold=gate(t,.28f,.64f,.96f,1.39f);
        p.keyR=p.keying*powf(pulse((t-1.21f)*21.1f),1.65f);
        p.keyL=p.keying*powf(pulse((t-1.34f)*22.45f),1.45f);
        p.indexAngle=1.02f*p.upright+1.73f*p.keying+.7f*p.reach-.69f*p.checkPose;
        const float up=p.upright,open=p.spread,hit=p.reach,win=p.confirm,keys=p.keying;
        const float focus=p.lockOn+win;
        p.panelX=-.66f-.918f*up+.136f*keys-.22f*hit-.15f*p.traces-.17f*focus+.032f*sinf(t*6.f);
        p.panelY=2.31f+.507f*up+.165f*open-.197f*keys+.116f*focus+.037f*sinf(5.8f*t)-.019f*(p.keyL+p.keyR);
        p.panelW=1.055f-.352f*up+.112f*open-.076f*focus;
        p.panelH=.539f+.271f*up-.033f*keys+.112f*focus;
        p.panelPitch=.434f-.36f*up+.143f*keys-.35f*focus-.15f*hit;
        p.panelYaw=-.165f-.28f*up+.12f*keys+.159f*open-.069f*hit;
        p.panelRoll=-.073f-.094f*up+.048f*keys+.067f*open-.108f*hit+.043f*win;
        p.turnHead+=w*(-.27f*up+.11f*open-.071f*keys-.27f*hit-.155f*p.traces+.074f*win);
        p.nod+=w*(.043f+.109f*keys+.057f*hit-.062f*open-.098f*win+.038f*p.keyR);
        p.twist+=w*(-.216f*up+.12f*open-.175f*hit-.17f*p.traces+.081f*win);
        p.forward+=w*(.118f*keys+.072f*hit-.078f*open-.068f*win);
        p.lean+=w*(.057f*up-.072f*open+(.034f+.035f*sinf(t*7.1f))*keys+.103f*hit-.065f*p.traces-.087f*win);
        p.gazeX+=w*(-.129f*up-.134f*hit+.121f*keys*sinf(7.1f*t));
        p.gazeY-=w*(.092f*keys+.045f*up);
        p.bend+=w*(.085f+.31f*keys+.23f*hit+.14f*open);
        p.smile+=win*w*.51f;
        p.breath+=w*(.041f*open+.037f*win-.033f*(p.keyL+p.keyR));
        p.tap=t;
        p.swipe=p.traces;
    }
    void animate(Pose& p,Take a,float dt){
        terminal(p,dt);
        float t=a.time;
        const float step=sinf(phase),bias=cosf(phase);
        p.run=run;p.heading=heading;p.hang=hold;p.stride=step;
        p.wind=run*(.86f+.12f*sinf(phase*2-1));
        p.kick=sinf((grabbed?dragAge:t)*9.35f);
        p.swing=hold*(a.id==Act::Lift?.94f*sinf(5.37f*t):clamp(dragV*.39f,-1.f,1.f));
        p.forward+=.376f*run-.067f*hold;
        p.twist+=.16f*run*step;
        p.nod+=run*(-.241f+.033f*sinf(2*phase))+.092f*hold;
        p.turnHead-=heading*.305f;
        p.lean+=.034f*run*bias+.116f*p.swing;
        p.tilt+=.089f*p.swing+.037f*hold*p.kick;
        p.shock=hold*(.37f+.57f*(1-ramp(grabbed?dragAge:t,.28f,.66f)));
        p.air=.122f*hold;
        float landing=a.id==Act::Lift?t-1.56f:release;
        float impact=a.id==Act::Lift?1.f:fallSpeed;
        if(a.id==Act::Jump||a.id==Act::Cheer){
            const bool happy=a.id==Act::Cheer;
            float z=t-(happy?.43f:.0f);
            float u=clamp((z-.214f)/.539f,.0f,1.f);
            float height=4*u*(1-u);
            p.bend+=gate(z,.0f,.15f,.16f,.258f);
            p.air+=height*(happy?.4f:.355f);
            p.cheer=happy?gate(t,.13f,.43f,1.43f,1.87f):0;
            p.sparkle=p.cheer;
            p.smile=p.cheer;
            p.blink=max(p.blink,happy?gate(t,.41f,.62f,1.26f,1.49f):0.f);
            p.lean+=p.cheer*(.089f+.046f*sinf(9*t));
            p.twist-=.117f*p.cheer;
            p.nod-=.124f*height;
            p.shock+=happy?0:.19f*height;
            landing=z-.745f;impact=1.f;
        }
        if(landing>=0&&landing<.66f){
            p.land=impact*gate(landing,.0f,.113f,.126f,.363f);
            p.bend+=p.land;
            p.hop+=impact*.056f*gate(landing,.127f,.288f,.30f,.48f);
            p.dust=landing<.45f?max(.002f,landing/.45f):0;
            p.nod+=.127f*p.land;
        }
        if(a.id==Act::Fail){
            p.shock=gate(t,.08f,.29f,.47f,.56f);
            p.sit=gate(t,.35f,.88f,2.22f,2.86f);
            p.dizzy=gate(t,.76f,1.02f,1.67f,2.20f);
            p.blink=max(p.blink,gate(t,.45f,.65f,1.97f,2.21f));
            p.bend+=gate(t,.2f,.43f,.59f,.82f)*.45f+gate(t,2.24f,2.52f,2.61f,2.92f)*.81f;
            p.nod+=p.sit*(.189f+.076f*sinf(9*t))-.16f*p.shock;
            p.forward+=.22f*p.sit;
            p.lean+=.103f*p.sit*sinf(t*5);
        }else if(a.id==Act::Call){
            p.call=gate(t,.08f,.4f,1.62f,2.05f);
            p.prompt=gate(t,.32f,.56f,1.64f,1.91f);
            p.lean-=.084f*p.call;
            p.turnHead+=.11f*sinf(t*5)*p.call;
        }else if(a.id==Act::LookLeft||a.id==Act::LookRight){
            float side=(a.id==Act::LookLeft?-1.f:1.f)*gate(t,.07f,.44f,1.16f,1.72f);
            p.turnHead+=.59f*side;
            p.twist+=.18f*side;
            p.lean-=.09f*side;
            p.nod+=side*.065f*sinf(t*6);
            p.gazeX+=.17f*side;
        }
        // Sagittal rotations in the model's local forward plane. Contact and
        // recovery use different knee angles; boots articulate at the ankle.
        float bend=p.bend,air=p.air,fly=max(0.f,air-.122f*hold);
        p.forward+=.152f*bend;
        p.pelvis=-.31f*bend*bend-.035f*bend-1.33f*p.sit+air
                +run*(-.081f-.124f*cosf(phase*2-.25f));
        const float gait[8][3]={{.708f,-1.04f,-.552f},{1.235f,-.312f,-.16f},
            {1.01f,.451f,.281f},{.806f,.094f,.079f},{.457f,-.426f,-.014f},
            {-.128f,-.93f,-.482f},{-.536f,-1.135f,-.741f},{.044f,-1.76f,-1.09f}};
        float lowest=5;
        for(int j=0;j<2;j++){
            float side=j==0?1.f:-1.f;
            float cycle=phase*(8.f/6.2831853f)+4*j;
            int n=int(cycle);float a=cycle-n;
            auto sample=[&](int k){
                float p0=gait[(n+7)%8][k],p1=gait[n%8][k],p2=gait[(n+1)%8][k],p3=gait[(n+2)%8][k];
                return run*(p1+.5f*a*((p2-p0)+a*(2*p0-5*p1+4*p2-p3+a*(3*(p1-p2)+p3-p0))));
            };
            float thigh=sample(0),shin=sample(1),boot=sample(2);
            thigh+=hold*(.34f+.346f*side*p.kick)+bend*.7f+fly*(2.67f+.51f*side);
            shin+=hold*(-.488f+.34f*side*p.kick)-bend*.69f-fly*(1.724f-.15f*side);
            boot+=hold*(-.52f+.21f*side*p.kick)-fly*1.25f;
            thigh=blendf(thigh,1.73f+.15f*side,p.sit);
            shin=blendf(shin,1.30f+.14f*side,p.sit);
            boot=blendf(boot,1.47f,p.sit);
            float ky=j?1.198f:1.155f,kz=j?-.012f:.077f,az=j?-.044f:.05f;
            float ankleY=1.932f+(ky-1.932f)*cosf(thigh)+kz*sinf(thigh)+(.34f-ky)*cosf(shin)+(az-kz)*sinf(shin);
            float sole=ankleY-.335f*cosf(boot)+(boot>0?-.245f:.436f)*sinf(boot);
            lowest=min(lowest,sole);
            float tuck=run+.74f*hold+.47f*p.sit+fly;
            if(j==0){p.thighR=thigh;p.shinR=shin;p.footR=boot;p.tuckR=tuck;}
            else {p.thighL=thigh;p.shinL=shin;p.footL=boot;p.tuckL=tuck;}
        }
        float contact=1-ramp(abs(step),.632f,.966f);
        p.pelvis=blendf(p.pelvis,.004f-lowest,run*contact);
        p.pelvis=max(p.pelvis,-lowest+.001f);
        p.pelvis=max(p.pelvis,-1.217f);
    }
};
