#pragma once
#include "Reference.h"
#include "NavReference.h"
#include "MosReference.h"
#include <cstddef>
#include <span>
#include <string_view>
namespace clearcompat {
struct ByteReference { std::uint32_t rva; std::span<const unsigned char> bytes; };
struct BuildProfile {
    std::string_view label, hash;
    std::uint32_t fileSize, imageSize, importRva, resolverIat, cacheRva, initRva, nameRva;
    std::array<ByteReference,4> inputRefs, navRefs;
    std::uint32_t frameWrapperRva, frameCacheRva, gameVtableRva, gameFrameRva;
};
inline constexpr BuildProfile standardProfile{
    "Clearspace UI 5.1", expectedHash,
    fileSize, imageSize, importRva, resolverIat, cacheRva, initRva, nameRva,
    {{{ref0Rva, ref0}, {ref1Rva, ref1}, {ref2Rva, ref2}, {ref3Rva, ref3}}},
    {{{navCallRva, navCall}, {navInstallRva, navInstall}, {navRequestRva, navRequest}, {navHorizontalRva, navHorizontal}}},
    0x1d540, 0x6e4a8, 0x4c83268, 0x15e7cd0
};
inline constexpr BuildProfile mosProfile{
    "Clearspace UI 5.1 + Modular Outfit System Compatch 1.1", mos::expectedHash,
    mos::fileSize, mos::imageSize, mos::importRva, mos::resolverIat, mos::cacheRva, mos::initRva, mos::nameRva,
    {{{mos::ref0Rva, mos::ref0}, {mos::ref1Rva, mos::ref1}, {mos::ref2Rva, mos::ref2}, {mos::ref3Rva, mos::ref3}}},
    {{{mos::navCallRva, mos::navCall}, {mos::navInstallRva, mos::navInstall}, {mos::navRequestRva, mos::navRequest}, {mos::navHorizontalRva, mos::navHorizontal}}},
    0x1cd20, 0x6d4a8, 0x4c83268, 0x15e7cd0
};
inline constexpr bool supportedSize(std::size_t size) noexcept {
    return size==standardProfile.fileSize || size==mosProfile.fileSize;
}
inline constexpr const BuildProfile* selectProfile(std::size_t size,std::string_view hash) noexcept {
    for(auto* p : {&standardProfile,&mosProfile})
        if(p->fileSize==size && p->hash==hash)return p;
    return nullptr;
}
}
