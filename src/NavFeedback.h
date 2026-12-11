#pragma once
#include "Input.h"
#include <cstdint>
namespace clearcompat {
void publishNavigation(const Pad& p) noexcept;
void clearNavigation() noexcept;
void installNavigationFeedback(std::uint8_t* base) noexcept;
}
