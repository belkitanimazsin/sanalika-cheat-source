#include "stage_scanner.hpp"
#include "offsets.hpp"

#include <array>
#include <cmath>
#include <cstring>
#include <unordered_set>

namespace sanalika {

namespace {

// UTF-8 bytes for the obfuscated Player SpriteObject class "§衊§" and chat bubble "§箭§".
constexpr std::string_view kPlayerClassName    = "\xC2\xA7\xE8\xA1\x8A\xC2\xA7";
constexpr std::string_view kNameplateClassName = "\xC2\xA7\xE7\xAE\xAD\xC2\xA7";
constexpr std::size_t kMaxStageNodes = 25000;
constexpr std::size_t kMaxDepth = 32;

[[nodiscard]] std::wstring Utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) {
        return {};
    }
    const int needed = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (needed <= 0) {
        return {};
    }
    std::wstring out(static_cast<std::size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), needed);
    return out;
}

struct RawSObject {
    std::uint32_t vftable = 0;
    std::uint32_t parent = 0;
    std::uint32_t nextSibling = 0;
    std::uint32_t firstChild = 0;
    std::uint32_t flags = 0;
    float a = 1.0f;
    float b = 0.0f;
    float c = 0.0f;
    float d = 1.0f;
    std::int32_t txTwips = 0;
    std::int32_t tyTwips = 0;
    std::uint32_t scriptObject = 0;
};

[[nodiscard]] bool ReadSObject(const ProcessReader& reader, std::uint32_t addr, std::uint32_t expectedVft, RawSObject& out) noexcept {
    std::array<std::uint8_t, 0xA8> buf{};
    if (!reader.ReadBytes(addr, buf.data(), buf.size())) {
        return false;
    }
    std::memcpy(&out.vftable, buf.data() + 0x00, 4);
    if (out.vftable != expectedVft) {
        return false;
    }
    std::memcpy(&out.parent, buf.data() + AirOffsets::kSObjParent, 4);
    std::memcpy(&out.nextSibling, buf.data() + AirOffsets::kSObjNextSibling, 4);
    std::memcpy(&out.firstChild, buf.data() + AirOffsets::kSObjFirstChild, 4);
    std::memcpy(&out.flags, buf.data() + AirOffsets::kSObjFlags, 4);
    std::memcpy(&out.a, buf.data() + AirOffsets::kSObjMatA, 4);
    std::memcpy(&out.b, buf.data() + AirOffsets::kSObjMatB, 4);
    std::memcpy(&out.c, buf.data() + AirOffsets::kSObjMatC, 4);
    std::memcpy(&out.d, buf.data() + AirOffsets::kSObjMatD, 4);
    std::memcpy(&out.txTwips, buf.data() + AirOffsets::kSObjMatTxTwips, 4);
    std::memcpy(&out.tyTwips, buf.data() + AirOffsets::kSObjMatTyTwips, 4);
    std::memcpy(&out.scriptObject, buf.data() + AirOffsets::kSObjScriptObject, 4);

    if (!std::isfinite(out.a) || !std::isfinite(out.d)) {
        out.a = 1.0f;
        out.d = 1.0f;
    }
    return true;
}

} // namespace

void StageScanner::Reset() noexcept {
    stageSObj_ = 0;
    charLayerSObj_ = 0;
    vtableNameCache_.clear();
}

bool StageScanner::ValidateStage(const ProcessReader& reader) const noexcept {
    if (stageSObj_ == 0) {
        return false;
    }
    std::uint32_t vft = 0;
    if (!reader.Read(stageSObj_, vft)) {
        return false;
    }
    return vft == reader.AirBase() + AirOffsets::kSObjectVftRva;
}

bool StageScanner::LocateStage(const ProcessReader& reader) {
    const std::uint32_t stageVft = reader.AirBase() + AirOffsets::kStageObjectVftRva;
    const std::uint32_t sobjVft = reader.AirBase() + AirOffsets::kSObjectVftRva;

    const auto candidates = reader.ScanPrivateU32(stageVft, 8);
    for (std::uint32_t stageObj : candidates) {
        std::uint32_t sobj = 0;
        if (!reader.Read(stageObj + AirOffsets::kDisplayObjectSObj, sobj) || sobj == 0) {
            continue;
        }
        RawSObject raw{};
        if (ReadSObject(reader, sobj, sobjVft, raw) && raw.parent == 0) {
            stageSObj_ = sobj;
            return true;
        }
    }
    return false;
}

std::string StageScanner::ReadAvmString(const ProcessReader& reader, std::uint32_t strPtr) const {
    if (strPtr == 0) {
        return {};
    }
    std::array<std::uint8_t, 0x18> sbuf{};
    if (!reader.ReadBytes(strPtr, sbuf.data(), sbuf.size())) {
        return {};
    }
    std::uint32_t bufPtr = 0;
    std::uint32_t len = 0;
    std::uint32_t flags = 0;
    std::memcpy(&bufPtr, sbuf.data() + AirOffsets::kStringBufferPtr, 4);
    std::memcpy(&len, sbuf.data() + AirOffsets::kStringLength, 4);
    std::memcpy(&flags, sbuf.data() + AirOffsets::kStringFlags, 4);

    if (len == 0 || len > 128 || bufPtr == 0) {
        return {};
    }

    if ((flags & 7u) == 1u) {
        std::vector<wchar_t> wbuf(len);
        if (!reader.ReadBytes(bufPtr, wbuf.data(), len * sizeof(wchar_t))) {
            return {};
        }
        const int utf8Len = WideCharToMultiByte(CP_UTF8, 0, wbuf.data(), static_cast<int>(len), nullptr, 0, nullptr, nullptr);
        if (utf8Len <= 0) {
            return {};
        }
        std::string out(static_cast<std::size_t>(utf8Len), '\0');
        WideCharToMultiByte(CP_UTF8, 0, wbuf.data(), static_cast<int>(len), out.data(), utf8Len, nullptr, nullptr);
        return out;
    }

    std::string raw8(len, '\0');
    if (!reader.ReadBytes(bufPtr, raw8.data(), len)) {
        return {};
    }
    std::wstring w8(len, L'\0');
    for (std::size_t i = 0; i < len; ++i) {
        w8[i] = static_cast<unsigned char>(raw8[i]);
    }
    const int utf8Len = WideCharToMultiByte(CP_UTF8, 0, w8.data(), static_cast<int>(len), nullptr, 0, nullptr, nullptr);
    if (utf8Len <= 0) {
        return raw8;
    }
    std::string out(static_cast<std::size_t>(utf8Len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w8.data(), static_cast<int>(len), out.data(), utf8Len, nullptr, nullptr);
    return out;
}

std::string StageScanner::ReadClassName(const ProcessReader& reader, std::uint32_t as3Obj) {
    if (as3Obj == 0) {
        return {};
    }
    std::uint32_t vtable = 0;
    if (!reader.Read(as3Obj + AirOffsets::kScriptObjectVTable, vtable) || vtable == 0) {
        return {};
    }
    if (const auto it = vtableNameCache_.find(vtable); it != vtableNameCache_.end()) {
        return it->second;
    }
    if (vtableNameCache_.size() > 4096) {
        vtableNameCache_.clear();
    }

    std::uint32_t traits = 0;
    std::uint32_t namePtr = 0;
    std::string name;
    if (reader.Read(vtable + AirOffsets::kVTableTraits, traits) && traits != 0 &&
        reader.Read(traits + AirOffsets::kTraitsName, namePtr) && namePtr != 0) {
        name = ReadAvmString(reader, namePtr);
    }
    vtableNameCache_.emplace(vtable, name);
    return name;
}

EspSnapshot StageScanner::Capture(const ProcessReader& reader) {
    EspSnapshot snap;
    if (!ValidateStage(reader)) {
        Reset();
        if (!LocateStage(reader)) {
            return snap;
        }
    }

    snap.stageValid = true;
    snap.stageSObj = stageSObj_;

    const std::uint32_t sobjVft = reader.AirBase() + AirOffsets::kSObjectVftRva;

    struct StackNode {
        std::uint32_t node;
        std::uint32_t parent;
        float px;
        float py;
        float sx;
        float sy;
        std::size_t depth;
        bool parentVisible;
    };

    std::vector<StackNode> stack;
    stack.reserve(256);
    stack.push_back({stageSObj_, 0, 0.0f, 0.0f, 1.0f, 1.0f, 0, true});

    std::unordered_set<std::uint32_t> visited;
    visited.reserve(4096);

    std::unordered_set<std::uint32_t> namedChars;
    std::vector<EspEntity> layerCandidates;

    struct NodeMeta {
        std::uint32_t parent = 0;
        float gx = 0.0f;
        float gy = 0.0f;
        float sx = 1.0f;
        float sy = 1.0f;
        bool visible = true;
    };
    std::unordered_map<std::uint32_t, NodeMeta> metas;
    metas.reserve(4096);

    while (!stack.empty() && visited.size() < kMaxStageNodes) {
        const auto cur = stack.back();
        stack.pop_back();

        if (cur.node == 0 || cur.depth > kMaxDepth || !visited.insert(cur.node).second) {
            continue;
        }

        RawSObject raw{};
        if (!ReadSObject(reader, cur.node, sobjVft, raw)) {
            continue;
        }

        const bool selfVisible = (raw.flags & AirOffsets::kSObjVisibleMask) != 0;
        const float gx = cur.px + (static_cast<float>(raw.txTwips) / 20.0f) * cur.sx;
        const float gy = cur.py + (static_cast<float>(raw.tyTwips) / 20.0f) * cur.sy;
        const float nsx = cur.sx * raw.a;
        const float nsy = cur.sy * raw.d;

        metas.emplace(cur.node, NodeMeta{cur.parent, gx, gy, nsx, nsy, selfVisible});

        if (raw.scriptObject != 0) {
            const std::string cls = ReadClassName(reader, raw.scriptObject);
            if (cls == kPlayerClassName) {
                std::uint32_t namePtr = 0;
                if (reader.Read(raw.scriptObject + AirOffsets::kPlayerNameOffset, namePtr)) {
                    const std::string utf8Name = ReadAvmString(reader, namePtr & ~7u);
                    if (!utf8Name.empty()) {
                        std::uint32_t isMeFlag = 0;
                        (void)reader.Read(raw.scriptObject + AirOffsets::kPlayerIsMeOffset, isMeFlag);
                        snap.entities.push_back({
                            cur.node,
                            raw.scriptObject,
                            gx,
                            gy,
                            nsx,
                            nsy,
                            false,
                            (isMeFlag == 1u),
                            true,
                            utf8Name,
                            Utf8ToWide(utf8Name)
                        });
                    }
                }
            } else if (cls == kNameplateClassName && cur.parent != 0) {
                namedChars.insert(cur.parent);
            }
        }

        if (raw.nextSibling != 0) {
            stack.push_back({raw.nextSibling, cur.parent, cur.px, cur.py, cur.sx, cur.sy, cur.depth, cur.parentVisible});
        }
        if (raw.firstChild != 0) {
            stack.push_back({raw.firstChild, cur.node, gx, gy, nsx, nsy, cur.depth + 1, true});
        }
    }

    snap.visitedNodes = visited.size();
    snap.charLayerSObj = charLayerSObj_;

    for (auto& ent : snap.entities) {
        if (namedChars.contains(ent.sobjectAddr)) {
            ent.hasNameplate = true;
        }
    }

    return snap;
}

} // namespace sanalika
