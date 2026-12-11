#pragma once
#include "Input.h"
#include <algorithm>
#include <cstdint>
namespace clearcompat {
enum class NavIntent { none, up, down, stickLeft, stickRight };
constexpr bool horizontalStick(NavIntent i) noexcept {return i==NavIntent::stickLeft||i==NavIntent::stickRight;}
constexpr NavIntent navIntent(const Pad& p) noexcept {
    // D-pad horizontal already has native focus audio. Do not arm a fallback
    // for any button chord or diagonal stick input. Keep vertical rules intact.
    if(!p.buttons&&!zone(p.ly)&&!zone(p.rx)&&!zone(p.ry)&&p.lt<=100&&p.rt<=100){
        if(p.lx< -20000)return NavIntent::stickLeft;
        if(p.lx>20000)return NavIntent::stickRight;
    }
    const bool up=(p.buttons&1)||p.ly>20000;
    const bool down=(p.buttons&2)||p.ly< -20000;
    if((p.buttons&~std::uint16_t{3})||zone(p.lx)||zone(p.rx)||zone(p.ry)||p.lt>100||p.rt>100||up==down)return NavIntent::none;
    return up?NavIntent::up:NavIntent::down;
}
struct GridSample {
    int index{},count{},columns{},request{};
    constexpr bool valid()const noexcept {return count>0&&count<=1000000&&columns>0&&columns<=1000&&index>=0&&index<count;}
};
// Only a verified directional request and its expected selection change.
// Horizontal fallback is restricted to stick-only intent, never D-pad.
// The native writer can leave the same request visible after the grid moves.
// Up repeat request 9 and repeat cadence are deliberately outside this test.
constexpr bool needsFocusSound(GridSample before,GridSample after,NavIntent intent) noexcept {
    if(!before.valid()||!after.valid()||before.count!=after.count||before.columns!=after.columns||before.index==after.index||(after.request!=0&&after.request!=before.request))return false;
    if(intent==NavIntent::up&&before.request==1)return after.index==std::max(0,before.index-before.columns);
    if(intent==NavIntent::down&&before.request==2)return after.index==std::min(before.count-1,before.index+before.columns);
    if(intent==NavIntent::stickLeft&&before.request==3)return after.index==before.index-1;
    if(intent==NavIntent::stickRight&&before.request==4)return after.index==before.index+1;
    return false;
}
constexpr bool neutralForNavigation(const Pad& p) noexcept {
    return !p.buttons && !zone(p.lx) && !zone(p.ly) && !zone(p.rx) && !zone(p.ry) && p.lt<=100 && p.rt<=100;
}
constexpr bool freshAt(std::uint64_t now,std::uint64_t then,std::uint64_t maxAge=100) noexcept {
    return then!=0&&now>=then&&now-then<=maxAge;
}
constexpr bool matchesRequest(GridSample sample,NavIntent intent) noexcept {
    return sample.valid()&&((intent==NavIntent::up&&sample.request==1)||(intent==NavIntent::down&&sample.request==2)||(intent==NavIntent::stickLeft&&sample.request==3)||(intent==NavIntent::stickRight&&sample.request==4));
}
enum class PendingDecision { wait, cancel, emit };
constexpr PendingDecision observePending(GridSample before,GridSample current,NavIntent wanted,NavIntent currentIntent,bool neutral,bool sameContext,std::uint64_t now,std::uint64_t started) noexcept {
    if(!sameContext||!freshAt(now,started)||!matchesRequest(before,wanted)||!current.valid()||(!neutral&&currentIntent!=wanted)||before.count!=current.count||before.columns!=current.columns)return PendingDecision::cancel;
    if(needsFocusSound(before,current,wanted))return PendingDecision::emit;
    // No speculative click: if a different request or unexpected move occurs, abandon it.
    if(current.index!=before.index||(current.request!=0&&current.request!=before.request))return PendingDecision::cancel;
    return PendingDecision::wait;
}
}
