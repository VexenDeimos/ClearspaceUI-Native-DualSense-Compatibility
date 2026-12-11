#include "SFSE/SFSE.h"
#include "Hid.h"
#include "BuildProfile.h"
#include "NavFeedback.h"
#include <Xinput.h>
#include <bcrypt.h>
#include <array>
#include <atomic>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <vector>
#include <string>
#undef ERROR
namespace {
using GetState=DWORD(WINAPI*)(DWORD,XINPUT_STATE*);
using PollHelper=bool(*)(XINPUT_STATE*);
static_assert(sizeof(XINPUT_STATE)==16);
std::atomic<GetState> original{};
std::atomic_bool installed{},active{};
struct Runtime {
    std::mutex lock;clearcompat::Hid input;clearcompat::Packet packet;
    bool reportedMissing{},reportedXInput{},reportedFirst{};
    std::optional<clearcompat::TraceState> lastTrace;
    unsigned traceCount{};
};
Runtime& runtime(){static auto* r=new Runtime;return *r;}
// Only InventoryDoll calls this wrapper. Never register a virtual controller
// or alter Starfield's own input, glyph platform, or SAD's input processing.
DWORD WINAPI translated(DWORD slot,XINPUT_STATE* state) noexcept {
    const auto f=original.load(std::memory_order_acquire);
    if(!f)return ERROR_DEVICE_NOT_CONNECTED;
    const auto result=f(slot,state);
    if(!state||slot!=0)return result;
    try{
        auto& r=runtime();std::scoped_lock lock(r.lock);
        // This is an explicitly native-Sony-only companion. An unrelated
        // XInput slot (including an idle virtual pad) must not starve it.
        // If no fresh, unambiguous Sony sample exists, preserve real XInput.
        if(!r.reportedFirst){r.reportedFirst=true;REX::INFO("Clearspace compatibility: InventoryDoll poll reached bridge; XInput slot 0 result {}",result);}
        auto p=r.input.poll();
        if(!clearcompat::canSupply(slot,p.has_value())){
            r.packet.invalidate();r.lastTrace.reset();clearcompat::clearNavigation();
            if(active.exchange(false)||!r.reportedMissing){r.reportedMissing=true;REX::WARN("Clearspace compatibility: no fresh unique native Sony report; original XInput result {}",result);}
            return result;
        }
        r.reportedMissing=false;
        if(result==ERROR_SUCCESS&&!r.reportedXInput){r.reportedXInput=true;REX::WARN("Clearspace compatibility: XInput slot 0 also responds; native Sony input preferred for InventoryDoll only (disable companion for emulated input)");}
        XINPUT_STATE x{};x.dwPacketNumber=r.packet.update(*p);
        x.Gamepad.wButtons=p->buttons;x.Gamepad.bLeftTrigger=p->lt;x.Gamepad.bRightTrigger=p->rt;
        x.Gamepad.sThumbLX=p->lx;x.Gamepad.sThumbLY=p->ly;x.Gamepad.sThumbRX=p->rx;x.Gamepad.sThumbRY=p->ry;
        *state=x;
        clearcompat::publishNavigation(*p);
        if(!active.exchange(true))REX::INFO("Clearspace compatibility: supplying native Sony state to InventoryDoll only");
        const auto trace=clearcompat::traceState(*p);
        if((!r.lastTrace||*r.lastTrace!=trace)&&r.traceCount<250){
            ++r.traceCount;DWORD fgPid=0;GetWindowThreadProcessId(GetForegroundWindow(),&fgPid);
            REX::INFO("Clearspace compatibility: native sample buttons=0x{:04X} LT={} RT={} LX={} LY={} RX={} RY={} foreground={}",p->buttons,p->lt,p->rt,p->lx,p->ly,p->rx,p->ry,fgPid==GetCurrentProcessId());
        }
        r.lastTrace=trace;
        return ERROR_SUCCESS;
    }catch(...){return result;}
}
constexpr const wchar_t* modules[]={L"xinput1_4.dll",L"xinput1_3.dll",L"xinput9_1_0.dll"};
std::string sha256(const std::vector<std::uint8_t>& data){
    BCRYPT_ALG_HANDLE a=nullptr;std::array<unsigned char,32> hash{};
    if(BCryptOpenAlgorithmProvider(&a,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return {};
    auto status=BCryptHash(a,nullptr,0,const_cast<PUCHAR>(data.data()),static_cast<ULONG>(data.size()),hash.data(),static_cast<ULONG>(hash.size()));
    BCryptCloseAlgorithmProvider(a,0);if(status<0)return {};
    constexpr char hex[]="0123456789abcdef";std::string out;for(auto v:hash){out+=hex[v>>4];out+=hex[v&15];}return out;
}
bool region(const void* p,std::size_t n,HMODULE mod){
    MEMORY_BASIC_INFORMATION m{};
    if(!VirtualQuery(p,&m,sizeof(m))||m.AllocationBase!=mod||m.State!=MEM_COMMIT||m.Type!=MEM_IMAGE||(m.Protect&(PAGE_GUARD|PAGE_NOACCESS)))return false;
    auto a=reinterpret_cast<std::uintptr_t>(p),b=reinterpret_cast<std::uintptr_t>(m.BaseAddress);
    return a>=b&&a-b<=m.RegionSize&&n<=m.RegionSize-(a-b);
}
bool exchange(void* volatile* slot,void* expected,void* replacement){
    DWORD old{};if(!VirtualProtect(const_cast<void**>(slot),sizeof(void*),PAGE_READWRITE,&old))return false;
    auto prev=InterlockedCompareExchangePointer(slot,replacement,expected);
    DWORD ignored{};if(!VirtualProtect(const_cast<void**>(slot),sizeof(void*),old,&ignored))REX::WARN("Clearspace compatibility: could not restore pointer protection");
    return prev==expected;
}
bool install(){
    using namespace clearcompat;
    auto mod=GetModuleHandleW(L"InventoryDoll.dll");if(!mod){REX::WARN("Clearspace compatibility: InventoryDoll.dll not loaded; inactive");return false;}
    std::array<wchar_t,32768> path{};auto len=GetModuleFileNameW(mod,path.data(),static_cast<DWORD>(path.size()));
    if(!len||len>=path.size())return false;
    std::ifstream f(std::filesystem::path(path.data()),std::ios::binary|std::ios::ate);
    if(!f)return false;
    const auto end=static_cast<std::streamoff>(f.tellg());
    if(end<0||!supportedSize(static_cast<std::size_t>(end))){REX::WARN("Clearspace compatibility: unreviewed DLL file size {}; inactive",static_cast<long long>(end));return false;}
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(end));f.seekg(0);if(!f.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))return false;
    auto hash=sha256(bytes);REX::INFO("Clearspace compatibility: InventoryDoll SHA256 {}",hash);
    const auto* selected=selectProfile(bytes.size(),hash);
    if(!selected){REX::WARN("Clearspace compatibility: unreviewed DLL; inactive");return false;}
    const auto& profile=*selected;
    REX::INFO("Clearspace compatibility: recognized build {}",profile.label);
    auto base=reinterpret_cast<std::uint8_t*>(mod);
    if(!region(base,4096,mod))return false;
    auto dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE||dos->e_lfanew<0||static_cast<std::size_t>(dos->e_lfanew)>4096-sizeof(IMAGE_NT_HEADERS64))return false;
    auto nt=reinterpret_cast<const IMAGE_NT_HEADERS64*>(base+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64||nt->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC||nt->OptionalHeader.SizeOfImage!=profile.imageSize||nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress!=profile.importRva)return false;
    auto matches=[&](const ByteReference& ref){return region(base+ref.rva,ref.bytes.size(),mod)&&std::memcmp(base+ref.rva,ref.bytes.data(),ref.bytes.size())==0;};
    for(const auto& ref:profile.inputRefs)if(!matches(ref)){
        REX::WARN("Clearspace compatibility: live input reference mismatch at RVA 0x{:X}; inactive",ref.rva);return false;
    }
    if(!region(base+profile.nameRva,15,mod)||std::memcmp(base+profile.nameRva,"XInputGetState",15)!=0||!region(base+profile.resolverIat,sizeof(void*),mod)||!region(base+profile.cacheRva,9,mod)||!region(base+profile.initRva,1,mod)){
        REX::WARN("Clearspace compatibility: live data reference mismatch; inactive");return false;
    }
    auto* cache=reinterpret_cast<void* volatile*>(base+profile.cacheRva);
    // The reviewed leaf poll helper only initializes/resolves XInput and
    // calls GetState for slots 0..3. Let it initialize its own cache rather
    // than intercepting a lazy GetProcAddress call or writing its init flag.
    if(!*cache && base[profile.initRva]==0){
        XINPUT_STATE probe{};
        const auto poll=reinterpret_cast<PollHelper>(base+profile.inputRefs[0].rva);
        const bool connected=poll(&probe);
        REX::INFO("Clearspace compatibility: original poll initialized its cache; original XInput connected {}",connected);
    }
    const auto current=*cache;
    if(!current){REX::WARN("Clearspace compatibility: original XInput resolver left no cache; inactive");return false;}
    if(base[profile.initRva]!=1){REX::WARN("Clearspace compatibility: unexpected original init flag; inactive");return false;}
    bool known=false;
    for(auto name:modules){auto h=GetModuleHandleW(name);if(h&&reinterpret_cast<void*>(GetProcAddress(h,"XInputGetState"))==current){known=true;break;}}
    if(!known){REX::WARN("Clearspace compatibility: unexpected XInput cache; inactive");return false;}
    original.store(reinterpret_cast<GetState>(current),std::memory_order_release);
    if(!exchange(cache,current,reinterpret_cast<void*>(&translated))){REX::WARN("Clearspace compatibility: cache exchange failed; inactive");return false;}
    REX::INFO("Clearspace compatibility: direct verified XInput cache bridge ACTIVE (InventoryDoll only)");
    installed.store(true,std::memory_order_release);
    clearcompat::installNavigationFeedback(base,profile);
    REX::INFO("Clearspace compatibility: reviewed {}; no original files or executable instructions changed",profile.label);return true;
}
void message(SFSE::MessagingInterface::Message* m){
    if(!m||(m->type!=SFSE::MessagingInterface::kPostLoad&&m->type!=SFSE::MessagingInterface::kPostDataLoad)||installed.load(std::memory_order_acquire))return;
    try{if(!install())REX::WARN("Clearspace compatibility: no bridge installed");}catch(...){REX::WARN("Clearspace compatibility: setup exception; inactive");}
}
}
SFSE_PLUGIN_LOAD(const SFSE::LoadInterface* sfse){
    if(!sfse)return false;SFSE::Init(sfse);
    REX::INFO("Clearspace compatibility: v1.0.1; standard and MOS build profiles");
    if(sfse->RuntimeVersion()!=SFSE::RUNTIME_SF_1_16_244){REX::WARN("Clearspace compatibility: unsupported game runtime; inactive");return true;}
    if(const auto* m=SFSE::GetMessagingInterface();!m||!m->RegisterListener(message))REX::WARN("Clearspace compatibility: messaging unavailable");return true;
}
