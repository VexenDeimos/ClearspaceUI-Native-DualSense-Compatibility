#include "RE/Starfield.h"
#include "SFSE/SFSE.h"
#include "NavFeedback.h"
#include "NavFeedbackPolicy.h"
#include "BuildProfile.h"
#include <Windows.h>
#include <atomic>
#include <cmath>
#include <cstring>
#include <optional>
#undef ERROR
namespace clearcompat {
namespace {
using Value=RE::Scaleform::GFx::Value;
using Root=RE::Scaleform::GFx::ASMovieRootBase;
using Frame=void(*)(RE::IMenu*,void*);
std::atomic<Frame> original{};
std::atomic_bool enabled{};
thread_local NavIntent intent{};
thread_local ULONGLONG stamp{};
thread_local bool neutral{};
thread_local bool inside{};
std::atomic_uint samples{},restored{},skipped{},observations{},missing{};
bool foreground(){DWORD pid{};GetWindowThreadProcessId(GetForegroundWindow(),&pid);return pid==GetCurrentProcessId();}
bool escapeDown(){return (GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0;}
std::optional<int> number(const Value& v){
    double n{};
    if(v.IsInt())n=v.GetInt();else if(v.IsUInt())n=v.GetUInt();else if(v.IsNumber())n=v.GetNumber();else return {};
    if(!std::isfinite(n)||n< -1000000||n>1000000||std::trunc(n)!=n)return {};
    return static_cast<int>(n);
}
std::optional<int> memberInt(const Value& v,const char* name){Value out;if(!v.GetMember(name,&out))return {};return number(out);}
std::optional<bool> memberBool(const Value& v,const char* name){Value out;if(!v.GetMember(name,&out))return {};if(out.IsBoolean())return out.GetBoolean();if(auto n=number(out))return *n!=0;return {};}
bool objectMember(const Value& v,const char* name,Value& out){return v.GetMember(name,&out)&&out.IsObject();}
bool gridFocused(Value& menu,Value& list){
    if(memberBool(list,"disableInput")!=false||memberBool(menu,"ModGamepadConnected")!=true)return false;
    for(auto name:{"ModSearchTextActive","ModInspectActive","ModItemPreviewActive","ModMosPadFocusActive"})
        if(memberBool(menu,name)==true)return false;
    Value stage,focus,contained;
    if(!objectMember(list,"stage",stage)||!objectMember(stage,"focus",focus))return false;
    return list.Invoke("contains",&contained,&focus,1)&&contained.IsBoolean()&&contained.GetBoolean();
}
// Never retain a GFx Value or smart pointer across a frame callback.
// Only scalar indices and opaque identity addresses leave this function; never dereference saved addresses.
struct Snapshot { const void* menu{}; const void* movie{}; const void* root{}; GridSample grid{}; };
struct Pending { Snapshot before{}; NavIntent direction{}; ULONGLONG started{}; bool observed{}; };
thread_local std::optional<Pending> pending;
std::optional<Snapshot> read(RE::IMenu* self,const char*& reason){
    reason="no live menu/movie/root";
    if(!self||!self->uiMovie||!self->uiMovie->asMovieRoot)return {};
    auto* movie=self->uiMovie.get();auto* root=movie->asMovieRoot.get();
    Value top,list;
    reason="root.Menu_mc unavailable";
    if(!root->GetVariable(&top,"root.Menu_mc")||!top.IsObject())return {};
    reason="ModNavRequest unavailable";
    const auto r=memberInt(top,"ModNavRequest");
    if(!r)return {};
    reason="ItemList_mc unavailable";
    if(!objectMember(top,"ItemList_mc",list))return {};
    reason="grid focus or input eligibility lost";
    if(!gridFocused(top,list))return {};
    reason="grid index/count/columns unavailable or invalid";
    const auto i=memberInt(list,"selectedIndex"),n=memberInt(list,"entryCount"),c=memberInt(list,"ModColumns");
    if(!i||!n||!c)return {};
    Snapshot out{self,movie,root,{*i,*n,*c,*r}};
    if(!out.grid.valid())return {};
    return out;
}
bool dispatch(RE::IMenu* self,const Snapshot& expected){
    if(!self||self!=expected.menu||!self->uiMovie||self->uiMovie.get()!=expected.movie||!self->uiMovie->asMovieRoot||self->uiMovie->asMovieRoot.get()!=expected.root)return false;
    auto* root=self->uiMovie->asMovieRoot.get();
    Value top,list;
    if(!root->GetVariable(&top,"root.Menu_mc")||!top.IsObject()||!objectMember(top,"ItemList_mc",list)||!gridFocused(top,list))return false;
    if(memberInt(list,"selectedIndex")!=expected.grid.index||memberInt(list,"entryCount")!=expected.grid.count||memberInt(list,"ModColumns")!=expected.grid.columns||memberInt(top,"ModNavRequest")!=expected.grid.request)return false;
    Value args[3];root->CreateString(&args[0],"ScrollingEvent::playFocusSound");args[1]=Value(true);args[2]=Value(true);
    if(!args[0].IsString())return false;
    Value event;root->CreateObject(&event,"Shared.AS3.Events.ScrollingEvent",args,3);
    if(!event.IsObject())return false;
    // Existing original AS3 listener handles this event. No added listener,
    // callback object, raw Wwise call, permanent task or global UI lookup.
    return list.Invoke("dispatchEvent",nullptr,&event,1);
}
void observeFrame(RE::IMenu* self){
    const auto nav=intent;const auto sampleTime=stamp;const auto isNeutral=neutral;
    intent=NavIntent::none;stamp=0;neutral=false; // consume this poll, not the pending scalar request
    const auto now=GetTickCount64();
    if(!freshAt(now,sampleTime)||(!isNeutral&&nav==NavIntent::none)||!foreground()||escapeDown()){
        pending.reset();return;
    }
    if(!pending&&nav==NavIntent::none)return;
    const char* reason="unknown";
    const auto current=read(self,reason);
    if(!current){
        if(missing.fetch_add(1)<20)REX::INFO("Clearspace feedback: live grid sample unavailable ({}); pending={}",reason,pending.has_value());
        pending.reset();return;
    }
    if(pending){
        auto& old=*pending;
        const auto same=old.before.menu==current->menu&&old.before.movie==current->movie&&old.before.root==current->root;
        const auto decision=observePending(old.before.grid,current->grid,old.direction,nav,isNeutral,same,now,old.started);
        if(!old.observed){
            old.observed=true;
            if(observations.fetch_add(1)<30)REX::INFO("Clearspace feedback: next live frame index {} -> {}, request {} -> {}, age {} ms",old.before.grid.index,current->grid.index,old.before.grid.request,current->grid.request,now-old.started);
        }
        if(decision==PendingDecision::emit){
            const auto previous=old.before.grid.index;
            const auto horizontal=horizontalStick(old.direction);
            pending.reset(); // exactly one dispatch for this request, even if re-entered
            if(dispatch(self,*current)){
                if(restored.fetch_add(1)<120)REX::INFO("Clearspace feedback: frame-local {} focus dispatched {} -> {}, request at dispatch={}",horizontal?"horizontal stick":"vertical",previous,current->grid.index,current->grid.request);
            }else{enabled.store(false);REX::WARN("Clearspace feedback: dispatch unavailable; optional correction disabled");}
            return;
        }
        if(decision==PendingDecision::wait)return;
        if(skipped.fetch_add(1)<25)REX::INFO("Clearspace feedback: pending request cancelled index {} -> {}, request {} -> {}, same context={}",old.before.grid.index,current->grid.index,old.before.grid.request,current->grid.request,same);
        pending.reset();
        // Do not re-arm on a possibly stale nonzero request in the same frame.
        return;
    }
    if(matchesRequest(current->grid,nav)){
        pending=Pending{*current,nav,now,false};
        if(samples.fetch_add(1)<40)REX::INFO("Clearspace feedback: armed pending {} request index={} request={}",horizontalStick(nav)?"horizontal stick":"vertical",current->grid.index,current->grid.request);
    }
}
void frame(RE::IMenu* self,void* arg){
    const auto f=original.load(std::memory_order_acquire);
    if(inside||!enabled.load(std::memory_order_acquire)){f(self,arg);return;}
    inside=true;
    struct Exit{~Exit(){inside=false;}} exit;
    // All GFx inspection and dispatch happens BEFORE the original game call,
    // using the live self argument on each invocation. No UI access after it.
    try{observeFrame(self);}catch(...){pending.reset();enabled.store(false);REX::WARN("Clearspace feedback: optional frame correction disabled after exception");}
    f(self,arg); // exactly once; original exceptions are not swallowed
}
bool region(const void* p,std::size_t size,const void* base,bool executable=false){
    MEMORY_BASIC_INFORMATION m{};
    if(!VirtualQuery(p,&m,sizeof(m))||m.AllocationBase!=base||m.State!=MEM_COMMIT||m.Type!=MEM_IMAGE||(m.Protect&(PAGE_GUARD|PAGE_NOACCESS)))return false;
    if(executable&&!(m.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY)))return false;
    auto a=reinterpret_cast<std::uintptr_t>(p),b=reinterpret_cast<std::uintptr_t>(m.BaseAddress);
    return a>=b&&a-b<=m.RegionSize&&size<=m.RegionSize-(a-b);
}
}
void clearNavigation() noexcept{intent=NavIntent::none;stamp=0;neutral=false;pending.reset();}
void publishNavigation(const Pad& p) noexcept{
    if(!enabled.load(std::memory_order_relaxed))return;
    intent=navIntent(p);neutral=neutralForNavigation(p);stamp=GetTickCount64();
    if(intent==NavIntent::none&&!neutral)pending.reset();
}
void installNavigationFeedback(std::uint8_t* base,const BuildProfile& profile) noexcept{
    if(!GetModuleHandleW(L"StarfieldDualSense.dll")){REX::INFO("Clearspace feedback: SAD not loaded; optional correction inactive");return;}
    try{
        auto* game=reinterpret_cast<std::uint8_t*>(GetModuleHandleW(nullptr));
        if(!game)return;
        for(const auto& ref:profile.navRefs){
            if(!region(base+ref.rva,ref.bytes.size(),base,true)||std::memcmp(base+ref.rva,ref.bytes.data(),ref.bytes.size())!=0){
                REX::WARN("Clearspace feedback: live InventoryMenu frame reference mismatch at RVA 0x{:X}; inactive",ref.rva);return;}
        }
        // Original mod already owns the game vtable slot. Verify that ownership
        // and the exact original frame pointer before touching only its cache.
        auto* vslot=game+profile.gameVtableRva;auto* slot=reinterpret_cast<void* volatile*>(base+profile.frameCacheRva);
        auto* expected=game+profile.gameFrameRva;
        if(!region(vslot,sizeof(void*),game)||!region(base+profile.frameCacheRva,sizeof(void*),base)||!region(expected,1,game,true)||
           *reinterpret_cast<void**>(vslot)!=base+profile.frameWrapperRva||*slot!=expected){
            REX::WARN("Clearspace feedback: original InventoryMenu frame ownership unavailable; inactive");return;}
        DWORD old{};if(!VirtualProtect(const_cast<void**>(slot),sizeof(void*),PAGE_READWRITE,&old))return;
        original.store(reinterpret_cast<Frame>(expected),std::memory_order_release);
        auto previous=InterlockedCompareExchangePointer(slot,reinterpret_cast<void*>(&frame),expected);
        DWORD ignored{};if(!VirtualProtect(const_cast<void**>(slot),sizeof(void*),old,&ignored))REX::WARN("Clearspace feedback: could not restore cache protection");
        if(previous!=expected){REX::WARN("Clearspace feedback: original frame cache exchange declined; inactive");return;}
        enabled.store(true,std::memory_order_release);
        REX::INFO("Clearspace feedback: vertical and horizontal-stick frame-local InventoryMenu correction armed; pre-frame access only, no permanent task or GFx listener");
    }catch(...){REX::WARN("Clearspace feedback: optional frame installation failed");}
}
}
