#pragma once

#include "process_reader.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace sanalika {

struct EspEntity {
    std::uint32_t sobjectAddr = 0;
    std::uint32_t as3Addr = 0;
    float screenX = 0.0f;
    float screenY = 0.0f;
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    bool hasNameplate = false;
    bool isLocal = false;
    bool visible = true;
    std::string utf8Name;
    std::wstring name;
};

struct EspSnapshot {
    bool stageValid = false;
    std::uint32_t stageSObj = 0;
    std::uint32_t charLayerSObj = 0;
    std::size_t visitedNodes = 0;
    std::vector<EspEntity> entities;
};

class StageScanner {
public:
    void Reset() noexcept;
    [[nodiscard]] EspSnapshot Capture(const ProcessReader& reader);

private:
    [[nodiscard]] bool LocateStage(const ProcessReader& reader);
    [[nodiscard]] bool ValidateStage(const ProcessReader& reader) const noexcept;
    [[nodiscard]] std::string ReadClassName(const ProcessReader& reader, std::uint32_t as3Obj);
    [[nodiscard]] std::string ReadAvmString(const ProcessReader& reader, std::uint32_t strPtr) const;

    std::uint32_t stageSObj_ = 0;
    std::uint32_t charLayerSObj_ = 0;
    std::unordered_map<std::uint32_t, std::string> vtableNameCache_;
};

} // namespace sanalika
