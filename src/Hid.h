#pragma once
#include "Input.h"
#include <Windows.h>
#include <array>
namespace clearcompat {
class Hid {
public:
    std::optional<Pad> poll();
    void reset() noexcept;
private:
    bool open();
    void close() noexcept;
    HANDLE handle_=INVALID_HANDLE_VALUE,event_=nullptr;
    OVERLAPPED ov_{};
    std::array<std::uint8_t,78> buffer_{};
    DWORD length_=0;
    bool pending_=false;
    ULONGLONG nextOpen_=0,lastSample_=0,opened_=0;
    std::optional<Pad> last_;
};
}
