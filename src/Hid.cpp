#include "SFSE/SFSE.h"
#include "Hid.h"
#include <hidsdi.h>
#include <setupapi.h>
#include <vector>
#undef ERROR
namespace clearcompat {
bool Hid::open(){
    GUID guid{};HidD_GetHidGuid(&guid);
    auto set=SetupDiGetClassDevsW(&guid,nullptr,nullptr,DIGCF_PRESENT|DIGCF_DEVICEINTERFACE);
    if(set==INVALID_HANDLE_VALUE)return false;
    struct Guard{HDEVINFO h;~Guard(){SetupDiDestroyDeviceInfoList(h);}} guard{set};
    struct Handle{HANDLE h=INVALID_HANDLE_VALUE;~Handle(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}} chosen;
    DWORD len=0;unsigned count=0;
    for(DWORD i=0;;++i){
        SP_DEVICE_INTERFACE_DATA d{};d.cbSize=sizeof(d);
        if(!SetupDiEnumDeviceInterfaces(set,nullptr,&guid,i,&d))break;
        DWORD n=0;SetupDiGetDeviceInterfaceDetailW(set,&d,nullptr,0,&n,nullptr);
        if(n<sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W)||n>65536)continue;
        std::vector<std::uint8_t> storage(n);
        auto* detail=reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(storage.data());detail->cbSize=sizeof(*detail);
        if(!SetupDiGetDeviceInterfaceDetailW(set,&d,detail,n,nullptr,nullptr))continue;
        auto h=CreateFileW(detail->DevicePath,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,FILE_FLAG_OVERLAPPED,nullptr);
        if(h==INVALID_HANDLE_VALUE)continue;
        HIDD_ATTRIBUTES attr{};attr.Size=sizeof(attr);HIDP_CAPS caps{};PHIDP_PREPARSED_DATA pp=nullptr;
        bool ok=HidD_GetAttributes(h,&attr)&&attr.VendorID==0x054c&&(attr.ProductID==0x0ce6||attr.ProductID==0x0df2)&&HidD_GetPreparsedData(h,&pp);
        if(ok)ok=HidP_GetCaps(pp,&caps)==HIDP_STATUS_SUCCESS;
        if(pp)HidD_FreePreparsedData(pp);
        if(!ok||caps.UsagePage!=1||caps.Usage!=5||(caps.InputReportByteLength!=64&&caps.InputReportByteLength!=78)){CloseHandle(h);continue;}
        ++count;
        if(chosen.h==INVALID_HANDLE_VALUE){chosen.h=h;len=caps.InputReportByteLength;}else CloseHandle(h);
    }
    if(count!=1)return false;
    event_=CreateEventW(nullptr,TRUE,FALSE,nullptr);if(!event_)return false;
    handle_=chosen.h;chosen.h=INVALID_HANDLE_VALUE;length_=len;opened_=GetTickCount64();lastSample_=0;last_.reset();
    REX::INFO("Clearspace compatibility: read-only {} HID opened",len==64?"USB":"Bluetooth");return true;
}
void Hid::close() noexcept {
    if(handle_!=INVALID_HANDLE_VALUE){if(pending_){CancelIoEx(handle_,&ov_);DWORD n{};GetOverlappedResult(handle_,&ov_,&n,TRUE);}CloseHandle(handle_);}
    if(event_)CloseHandle(event_);
    handle_=INVALID_HANDLE_VALUE;event_=nullptr;pending_=false;length_=0;last_.reset();lastSample_=0;nextOpen_=GetTickCount64()+1000;
}
void Hid::reset() noexcept {if(handle_!=INVALID_HANDLE_VALUE)close();}
std::optional<Pad> Hid::poll(){
    auto now=GetTickCount64();
    if(handle_==INVALID_HANDLE_VALUE){if(now<nextOpen_)return {};nextOpen_=now+1000;if(!open())return {};}
    for(unsigned i=0;i<64;++i){
        DWORD n=0;
        if(pending_){if(!GetOverlappedResult(handle_,&ov_,&n,FALSE)){if(GetLastError()==ERROR_IO_INCOMPLETE)break;pending_=false;close();return {};}pending_=false;}
        else{ResetEvent(event_);ov_={};ov_.hEvent=event_;if(!ReadFile(handle_,buffer_.data(),length_,&n,&ov_)){if(GetLastError()==ERROR_IO_PENDING){pending_=true;break;}close();return {};}}
        if(n==length_){if(auto p=decode(std::span<const std::uint8_t>(buffer_.data(),n))){if(!last_)REX::INFO("Clearspace compatibility: native controller input ACTIVE");last_=p;lastSample_=GetTickCount64();}}
    }
    now=GetTickCount64();if((last_&&now-lastSample_>250)||(!last_&&now-opened_>2000)){close();return {};}
    return last_;
}
}
