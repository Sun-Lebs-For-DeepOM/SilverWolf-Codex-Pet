#pragma once
#include "motion.hpp"

// The renderer and fallback sheet share a single set of timed contacts.
// Times are in the original 4.55 s terminal cycle. Let the two flurries
// accelerate independently, then leave room to reach for the swipe.
namespace typing {
struct Tap {float time,weight;};
inline constexpr Tap taps[]={
    {1.058f,1.00f},{1.177f,.85f},{1.286f,.93f},{1.386f,.87f},
    {1.484f,1.00f},{1.580f,.88f},{1.678f,.94f},{1.776f,.86f},
    {1.873f,.92f},{1.975f,1.00f},
    {3.584f,.97f},{3.698f,.87f},{3.806f,.92f},{3.908f,.84f},
    {4.004f,.91f},{4.106f,1.00f}
};
inline bool fast(const Pose& p){
    return p.work>.35f&&((p.tap>.90f&&p.tap<2.11f)||(p.tap>3.44f&&p.tap<4.24f));
}
inline int interval(const Motion& m,bool rotating){
    return fast(m.p)?30:m.interval(rotating);
}
inline void apply(Pose& p){
    if(p.work<=0||p.keying<=0)return;
    const float t=p.tap,keys=p.keying,w=p.work*keys;
    // Remove the original coupled screen/head motion before replacing
    // the two independent oscillators with one alternating rhythm.
    p.panelY+=.019f*(p.keyL+p.keyR);
    p.breath+=p.work*.033f*(p.keyL+p.keyR);
    p.nod-=p.work*.038f*p.keyR;
    float right=0,left=0,accent=0,prepare=0;
    for(int i=0;i<int(size(taps));++i){
        float dt=t-taps[i].time;
        if(dt<-.19f||dt>.23f)continue;
        // Follow-through lasts longer than the downward attack. Keep
        // contact long enough to see it at desktop frame rates.
        float press=taps[i].weight*gate(dt,-.054f,-.014f,.014f,.079f);
        if(i%2)left+=press;else right+=press;
        if(i==0||i==4||i==9||i==10||i==15){
            prepare+=gate(dt,-.177f,-.093f,-.085f,-.01f);
            accent+=gate(dt,-.04f,.025f,.051f,.206f);
        }
    }
    // Hand targets in the shader are normalized to fixed forearm length.
    // Increase the reach, with a wrist flick as the index finger returns.
    p.keyR=keys*right*1.43f;
    p.keyL=keys*left*1.47f;
    p.indexAngle+=keys*(.36f*right-.15f*left);
    float side=right-left;
    // Lower the top edge by about three pixels at the 220 px pet size.
    p.panelY-=keys*(.085f+.041f*(right+left));
    p.panelRoll+=.023f*keys*side;
    p.panelPitch+=keys*(.036f*accent-.023f*prepare);
    p.nod+=w*(.044f*accent-.031f*prepare);
    p.breath+=w*(.032f*prepare-.044f*accent);
    p.forward+=w*(.028f+.033f*accent-.020f*prepare);
    p.twist+=w*(.030f*side+.034f*sinf(t*12.f));
    p.lean+=w*(.016f*side+.039f*sinf(t*9.3f));
    p.trail+=w*(.041f*prepare-.024f*accent);
}
}
