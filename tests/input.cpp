#include "Input.h"
#include "BuildProfile.h"
#include "NavFeedbackPolicy.h"
#include <array>
#include <cstdlib>
#include <iostream>
using namespace clearcompat;
void check(bool c){if(!c){std::cerr<<"failure\n";std::exit(1);}}
template<std::size_t N> void test(){
    constexpr std::size_t o=N==64?1:2;std::array<std::uint8_t,N> r{};r[0]=N==64?1:0x31;
    for(int i=0;i<4;++i)r[o+i]=128;
    r[o+7]=8;
    auto p=decode(r);check(p&&*p==Pad{});
    constexpr std::uint16_t hats[]={1,9,8,10,2,6,4,5,0};
    for(unsigned i=0;i<9;++i){r[o+7]=i;check(decode(r)->buttons==hats[i]);}
    for(unsigned i=9;i<16;++i){r[o+7]=i;check(!decode(r));}
    constexpr std::uint16_t face[]={0x4000,0x1000,0x2000,0x8000};
    for(unsigned i=0;i<4;++i){r[o+7]=8|(0x10<<i);check(decode(r)->buttons==face[i]);}
    r[o+7]=8;constexpr std::uint16_t mask[]={0x100,0x200,0,0,0x20,0x10,0x40,0x80};
    for(unsigned i=0;i<8;++i){r[o+8]=1<<i;check(decode(r)->buttons==mask[i]);}
    r[o+8]=0; // touchpad alone remains native; no synthetic View for search
    for(unsigned i=0;i<8;++i){r[o+9]=1<<i;check(decode(r)->buttons==0);}
    r[o+9]=2;r[o+4]=100;check(decode(r)->buttons==0);
    r[o+4]=101;check(decode(r)->buttons==0x20);
    r[o+4]=255;check(decode(r)->buttons==0x20&&decode(r)->lt==255);
    r[o+7]=0;check(decode(r)->buttons==0x21); // D-pad preserved in chord
    r[o+4]=0;check(decode(r)->buttons==1); // LT released first, no search
    r[o+4]=255;r[o+9]=0;check(decode(r)->buttons==1&&decode(r)->lt==255); // touchpad released first
    r[o+7]=8;r[o+4]=0;r[o+8]=0x10;check(decode(r)->buttons==0x20); // Create search
    r[o+9]=2;check(decode(r)->buttons==0x20); // no extra action bit
    r[o+8]=0;r[o+9]=0;check(decode(r)->buttons==0);
    r[o+5]=255;r[o+9]=2;check(decode(r)->buttons==0); // RT is not a modifier
    r[o+9]=0;
    r[o+8]=0x40;r[o+7]=6;r[o+4]=255;r[o+5]=120;r[o]=0;r[o+1]=0;r[o+2]=255;r[o+3]=255;
    p=decode(r);check(p&&p->buttons==0x44&&p->lt==255&&p->rt==120&&p->lx==-32768&&p->ly==32767&&p->rx==32767&&p->ry==-32767);
    r[o+7]=8;r[o+8]=0;r[o+4]=0;check(decode(r)->buttons==0&&decode(r)->lt==0);
    r[0]=0;check(!decode(r));
}
int main(){
    check(supportedSize(461312)&&supportedSize(459776)&&!supportedSize(459775));
    check(selectProfile(461312,expectedHash)==&standardProfile);
    check(selectProfile(459776,mos::expectedHash)==&mosProfile);
    check(!selectProfile(461312,mos::expectedHash)&&!selectProfile(459776,expectedHash));
    check(!selectProfile(461312,"unknown")&&!selectProfile(459776,"")&&!selectProfile(0,expectedHash));
    check(standardProfile.inputRefs[0].rva==0x1dc20&&standardProfile.cacheRva==0x6e5a0&&standardProfile.frameCacheRva==0x6e4a8);
    check(mosProfile.inputRefs[0].rva==0x1d400&&mosProfile.cacheRva==0x6d5a0&&mosProfile.frameCacheRva==0x6d4a8);
    check(standardProfile.frameWrapperRva==0x1d540&&mosProfile.frameWrapperRva==0x1cd20);
    check(standardProfile.gameVtableRva==mosProfile.gameVtableRva&&standardProfile.gameFrameRva==mosProfile.gameFrameRva);
    for (auto* profile : {&standardProfile,&mosProfile}) {
        for(const auto& ref:profile->inputRefs)check(!ref.bytes.empty()&&ref.rva+ref.bytes.size()<profile->imageSize);
        for(const auto& ref:profile->navRefs)check(!ref.bytes.empty()&&ref.rva+ref.bytes.size()<profile->imageSize);
    }
    std::cout<<"Standard/MOS build selection, mixed hash/size rejection, and reference profile checks passed\n";
test<64>();test<78>();std::array<std::uint8_t,10> truncated{};check(!decode(truncated));
    check(axis(128)==0&&axis(0)==-32768&&axis(255)==32767);
    for(unsigned i=0;i<5;++i)for(bool a:{false,true})check(canSupply(i,a)==(i==0&&a));
    Pad nav{};check(traceState(nav)==TraceState{});
    nav.buttons=1;check(traceState(nav).buttons==1); // D-pad up
    nav.buttons=0;nav.ly=32767;check(traceState(nav).ly==1); // left stick up
    nav.buttons=0x300;nav.lt=101;nav.rt=255;check(traceState(nav).buttons==0x300&&traceState(nav).lt&&traceState(nav).rt);
    nav.lt=100;nav.rt=0;check(!traceState(nav).lt&&!traceState(nav).rt);
    check(zone(20000)==0&&zone(-20000)==0&&zone(-20001)==-1);
    Packet t;Pad p{};check(t.update(p)==1&&t.update(p)==1);p.buttons=4;check(t.update(p)==2&&t.update(p)==2);p.buttons=0;check(t.update(p)==3);t.invalidate();check(t.update(p)==4);
    check(needsFocusSound({0,30,5,2},{5,30,5,0},NavIntent::down));
    check(needsFocusSound({5,30,5,1},{0,30,5,0},NavIntent::up));
    check(!needsFocusSound({0,30,5,1},{0,30,5,0},NavIntent::up));
    check(!needsFocusSound({5,30,5,9},{0,30,5,0},NavIntent::up));
    check(needsFocusSound({5,30,5,1},{0,30,5,1},NavIntent::up));
    check(!needsFocusSound({5,30,5,1},{0,30,5,2},NavIntent::up));
    check(!needsFocusSound({5,30,5,1},{0,29,5,0},NavIntent::up));
    check(!needsFocusSound({5,30,5,1},{4,30,5,0},NavIntent::up));
    check(!needsFocusSound({5,30,5,1},{0,30,5,0},NavIntent::down));
    Pad v{};v.buttons=1;check(navIntent(v)==NavIntent::up);v.buttons=3;check(navIntent(v)==NavIntent::none);v.buttons=2;v.lt=120;check(navIntent(v)==NavIntent::none);
    using D=PendingDecision;
    constexpr GridSample start{5,30,5,1}, same{5,30,5,1}, consumed{5,30,5,0}, moved{0,30,5,0};
    check(observePending(start,same,NavIntent::up,NavIntent::up,false,true,106,100)==D::wait);
    check(observePending(start,consumed,NavIntent::up,NavIntent::up,false,true,112,100)==D::wait);
    check(observePending(start,moved,NavIntent::up,NavIntent::none,true,true,118,100)==D::emit);
    check(observePending(start,moved,NavIntent::up,NavIntent::up,false,true,200,100)==D::emit);
    check(observePending(start,moved,NavIntent::up,NavIntent::up,false,true,201,100)==D::cancel);
    check(observePending(start,moved,NavIntent::up,NavIntent::up,false,false,118,100)==D::cancel);
    check(observePending(start,moved,NavIntent::up,NavIntent::down,false,true,118,100)==D::cancel);
    check(observePending(start,moved,NavIntent::up,NavIntent::none,false,true,118,100)==D::cancel);
    check(observePending(start,{4,30,5,0},NavIntent::up,NavIntent::up,false,true,118,100)==D::cancel);
    check(observePending(start,{0,29,5,0},NavIntent::up,NavIntent::up,false,true,118,100)==D::cancel);
    check(observePending(start,{0,30,5,1},NavIntent::up,NavIntent::up,false,true,118,100)==D::emit);
    check(observePending(start,{0,30,5,2},NavIntent::up,NavIntent::up,false,true,118,100)==D::cancel);
    check(observePending({0,30,5,1},{0,30,5,0},NavIntent::up,NavIntent::up,false,true,118,100)==D::wait);
    check(observePending({0,30,5,1},{0,30,5,0},NavIntent::up,NavIntent::up,false,true,201,100)==D::cancel);
    check(observePending({0,30,5,2},{5,30,5,0},NavIntent::down,NavIntent::down,false,true,118,100)==D::emit);
    // v0.1.8 live trace: request 2 is still visible after actual movement.
    constexpr GridSample downStart{0,45,5,2}, downMoved{5,45,5,2};
    check(observePending(downStart,downStart,NavIntent::down,NavIntent::down,false,true,106,100)==D::wait);
    check(observePending(downStart,downMoved,NavIntent::down,NavIntent::down,false,true,112,100)==D::emit);
    check(observePending(downStart,{5,45,5,0},NavIntent::down,NavIntent::none,true,true,118,100)==D::emit);
    // Re-arming on a still-visible request at the NEW index cannot replay that move.
    check(observePending(downMoved,downMoved,NavIntent::down,NavIntent::down,false,true,124,118)==D::wait);
    check(observePending(downMoved,{5,45,5,0},NavIntent::down,NavIntent::none,true,true,130,118)==D::wait);
    check(observePending(downMoved,{5,45,5,0},NavIntent::down,NavIntent::none,true,true,219,118)==D::cancel);
    check(observePending(downStart,{5,45,5,1},NavIntent::down,NavIntent::down,false,true,112,100)==D::cancel);
    check(observePending(downStart,{5,45,5,2},NavIntent::down,NavIntent::up,false,true,112,100)==D::cancel);
    check(observePending(downStart,{5,45,5,2},NavIntent::down,NavIntent::down,false,false,112,100)==D::cancel);
    check(observePending(downStart,{10,45,5,2},NavIntent::down,NavIntent::down,false,true,112,100)==D::cancel);
    check(observePending(downStart,{5,44,5,2},NavIntent::down,NavIntent::down,false,true,112,100)==D::cancel);
    check(observePending({44,45,5,2},{44,45,5,2},NavIntent::down,NavIntent::down,false,true,112,100)==D::wait);
    check(observePending({42,45,5,2},{44,45,5,2},NavIntent::down,NavIntent::down,false,true,112,100)==D::emit);
    check(!matchesRequest({5,30,5,9},NavIntent::up));
    check(neutralForNavigation(Pad{}));Pad horizontal{};horizontal.buttons=4;check(!neutralForNavigation(horizontal));
    check(!freshAt(1,2)&&!freshAt(1,0));
    // Horizontal analog fallback uses the original request numbers and only
    // a real one-item move. D-pad must never enter this correction.
    Pad h{};h.lx=-20001;check(navIntent(h)==NavIntent::stickLeft);
    h.lx=20001;check(navIntent(h)==NavIntent::stickRight);
    h.lx=20000;check(navIntent(h)==NavIntent::none);
    h.lx=-20000;check(navIntent(h)==NavIntent::none);
    h.lx=25000;h.ly=25000;check(navIntent(h)==NavIntent::none);
    h.ly=0;h.buttons=8;check(navIntent(h)==NavIntent::none);
    h.lx=-25000;h.buttons=4;check(navIntent(h)==NavIntent::none);
    h.buttons=0;h.rt=101;check(navIntent(h)==NavIntent::none);
    h.rt=0;h.rx=25000;check(navIntent(h)==NavIntent::none);
    h.rx=0;h.buttons=0x1000;check(navIntent(h)==NavIntent::none);
    check(navIntent(Pad{.buttons=4})==NavIntent::none);
    check(navIntent(Pad{.buttons=8})==NavIntent::none);
    constexpr auto l=NavIntent::stickLeft,r=NavIntent::stickRight;
    constexpr GridSample hs{3,45,5,3}, hm{2,45,5,3};
    check(observePending(hs,hs,l,l,false,true,106,100)==D::wait);
    check(observePending(hs,hm,l,l,false,true,112,100)==D::emit);
    check(observePending(hs,{2,45,5,0},l,NavIntent::none,true,true,112,100)==D::emit);
    check(observePending(hs,{2,45,5,0},l,NavIntent::none,false,true,112,100)==D::cancel); // D-pad pressed
    check(observePending(hs,hm,l,r,false,true,112,100)==D::cancel);
    check(observePending(hs,hm,l,l,false,false,112,100)==D::cancel);
    check(observePending(hs,hm,l,l,false,true,201,100)==D::cancel);
    check(observePending(hs,{2,44,5,3},l,l,false,true,112,100)==D::cancel);
    check(observePending(hs,{2,45,4,3},l,l,false,true,112,100)==D::cancel);
    check(observePending(hs,{2,45,5,4},l,l,false,true,112,100)==D::cancel);
    check(observePending(hs,{4,45,5,3},l,l,false,true,112,100)==D::cancel);
    check(observePending(hs,{1,45,5,3},l,l,false,true,112,100)==D::cancel);
    check(observePending({1,45,5,4},{2,45,5,0},r,r,false,true,112,100)==D::emit);
    check(observePending({1,45,5,4},{2,45,5,4},r,r,false,true,112,100)==D::emit);
    check(observePending({0,45,5,3},{0,45,5,0},l,l,false,true,112,100)==D::wait);
    check(observePending({44,45,5,4},{44,45,5,0},r,r,false,true,112,100)==D::wait);
    check(observePending(hm,hm,l,l,false,true,118,112)==D::wait); // no duplicate on stationary index
    check(!matchesRequest({3,45,5,3},NavIntent::none));
    check(!matchesRequest({3,45,5,4},l));
    std::cout<<"USB/BT report, axes, buttons, combinations, release, malformed report, slot policy, packet and request-order tolerant vertical and stick-only horizontal navigation policy tests passed\n";
}
