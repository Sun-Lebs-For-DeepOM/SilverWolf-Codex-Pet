#include "typing.hpp"
#include <cassert>

// The live timer is not phase locked to the strokes. Check the worst
// sampling offset at the target 30 ms and the coarser Windows timer.
static int countStrokes(float step,float offset,bool tuned){
    int hits=0,previous=0;
    for(float t=offset;t<4.55f;t+=step){
        Sequence seq;seq.clock=t;
        Pose p;p.work=1;seq.terminal(p,0);
        if(tuned)typing::apply(p);
        int hand=p.keyR>.50f?1:p.keyL>.50f?-1:0;
        if(tuned)assert(!(p.keyR>.50f&&p.keyL>.50f));
        if(hand&&hand!=previous)++hits;
        previous=hand;
    }
    return hits;
}
static void verify(){
    for(float step:{.03f,.032f,.04f,.047f}){
        int fewest=100,most=0;
        for(int i=0;i<64;++i){
            int hits=countStrokes(step,i*step/64,true);
            fewest=min(fewest,hits);most=max(most,hits);
        }
        printf("sampling %.1f ms, 64 offsets: %d..%d taps\n",step*1000,fewest,most);
        assert(fewest==16&&most==16);
    }
    Motion m;m.set(Role::Work);m.work=1;
    int fast=0;
    for(int i=0;i<4550;++i){
        m.tick(.001);Pose p=m.p;typing::apply(p);
        if(!m.p.keying)assert(!memcmp(&m.p,&p,sizeof(Pose)));
        if(typing::fast(m.p))++fast;
        assert(p.work==m.p.work&&p.confirm==m.p.confirm&&p.stroke==m.p.stroke);
    }
    assert(fast>1800&&fast<2100);
    printf("4.55s cycle, burst timer for %d ms, old independent hand rates combined %.2f/s; new %.2f/s and %.2f/s\n",
        fast,(21.1+22.45)/(2*3.14159265),9./(1.975-1.058),5./(4.106-3.584));
}
int main(){
    verify();
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return 2;
    {
        Renderer gfx;Motion m;m.set(Role::Work);m.work=1;m.nextBlink=2.78;
        FILE* f=fopen("../out/work.bgra","wb");assert(f);
        // Identical 223px camera and work clock on each side, one complete loop.
        for(int i=0;i<140;++i){
            m.tick(4.55/140.);
            for(int k=0;k<2;++k){
                Pose p=m.p;
                if(k)typing::apply(p);
                p.scale=min(.302f,p.scale);p.hop-=.124f*max(0.f,1.f-abs(m.pitch)*1.1f);
                gfx.render(p,223);auto pixels=gfx.screen.pixels;
                for(int j=0;j<223;++j){
                    for(int edge:{j,223*j,223*222+j,223*j+222})assert(!pixels[edge*4+3]);
                }
                assert(fwrite(pixels,4,223*223,f)==223*223);
            }
        }
        fclose(f);puts("280 actual size comparison frames, no clipped edges");
    }
    CoUninitialize();return 0;
}
