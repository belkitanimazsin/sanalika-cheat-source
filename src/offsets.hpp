#pragma once

#include <cstdint>

namespace sanalika {

// Verified against live Sanalika.exe (build 1.0.206, 32-bit x86)
// and Adobe AIR.dll (FileVersion 51.4.1.2, ModuleMemorySize 0xFCF000).
// All RVAs are relative to Adobe AIR.dll base address in the target WOW64 process.
struct AirOffsets {
    static constexpr std::uint32_t kExpectedAirModuleSize = 0x00FCF000u;

    // RTTI vftable RVAs in Adobe AIR.dll (51.4.1.2)
    static constexpr std::uint32_t kStageObjectVftRva     = 0x00C4A850u;
    static constexpr std::uint32_t kSObjectVftRva         = 0x00C33FFCu;
    static constexpr std::uint32_t kTextFieldObjectVftRva = 0x00C53374u;

    // avmplus::ScriptObject (StageObject, SpriteObject, TextFieldObject)
    static constexpr std::uint32_t kScriptObjectVTable    = 0x08u; // avmplus::VTable*
    static constexpr std::uint32_t kDisplayObjectSObj     = 0x2Cu; // SObject*

    // avmplus::VTable -> Traits -> String
    static constexpr std::uint32_t kVTableTraits          = 0x14u; // avmplus::Traits*
    static constexpr std::uint32_t kTraitsName            = 0x48u; // avmplus::String*

    // avmplus::String
    static constexpr std::uint32_t kStringBufferPtr       = 0x08u; // const char* or const wchar_t*
    static constexpr std::uint32_t kStringLength          = 0x10u; // uint32_t char count
    static constexpr std::uint32_t kStringFlags           = 0x14u; // (flags & 7) == 1 => UTF-16LE

    // Flash native SObject (DisplayList node)
    static constexpr std::uint32_t kSObjParent            = 0x0Cu; // SObject*
    static constexpr std::uint32_t kSObjNextSibling       = 0x10u; // SObject*
    static constexpr std::uint32_t kSObjFirstChild        = 0x14u; // SObject*
    static constexpr std::uint32_t kSObjFlags             = 0x24u; // uint32_t (bit 0x800 == visible)
    static constexpr std::uint32_t kSObjVisibleMask       = 0x00000800u;
    static constexpr std::uint32_t kSObjMatA              = 0x2Cu; // float
    static constexpr std::uint32_t kSObjMatB              = 0x30u; // float
    static constexpr std::uint32_t kSObjMatC              = 0x34u; // float
    static constexpr std::uint32_t kSObjMatD              = 0x38u; // float
    static constexpr std::uint32_t kSObjMatTxTwips        = 0x3Cu; // int32_t (1/20 px)
    static constexpr std::uint32_t kSObjMatTyTwips        = 0x40u; // int32_t (1/20 px)
    static constexpr std::uint32_t kSObjBoundsXMin        = 0x80u; // int32_t twips
    static constexpr std::uint32_t kSObjBoundsXMax        = 0x84u; // int32_t twips
    static constexpr std::uint32_t kSObjBoundsYMin        = 0x88u; // int32_t twips
    static constexpr std::uint32_t kSObjBoundsYMax        = 0x8Cu; // int32_t twips
    static constexpr std::uint32_t kSObjScriptObject      = 0x9Cu; // avmplus::ScriptObject*

    // Sanalika Player SpriteObject ("§衊§") instance fields
    static constexpr std::uint32_t kPlayerIdOffset        = 0x00A8u; // avmplus::String*
    static constexpr std::uint32_t kPlayerIsMeOffset      = 0x011Cu; // uint32_t (1 for LocalPlayer)
    static constexpr std::uint32_t kPlayerNameOffset      = 0x0130u; // avmplus::String*
    static constexpr std::uint32_t kPlayerSpeedOffset     = 0x01C8u; // double (default 1.0)
};

} // namespace sanalika
