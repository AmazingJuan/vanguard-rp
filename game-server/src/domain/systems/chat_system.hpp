#pragma once

#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace rp::domain {

struct Vec3 {
    float x{0.f};
    float y{0.f};
    float z{0.f};

    float distanceSq(const Vec3& other) const noexcept {
        const float dx = x - other.x;
        const float dy = y - other.y;
        const float dz = z - other.z;
        return dx * dx + dy * dy + dz * dz;
    }
};

struct ProximityRecipient {
    int playerId;
    Vec3 position;
    int virtualWorld;
    int interior;
};

enum class ChatType : std::uint8_t {
    Normal = 0,
    Me,
    Do,
    OocLocal,
    Shout,
    Whisper
};

class ChatSystem {
public:
    static constexpr float kDefaultRadius = 20.0f;

    /// Chat colour (0xRRGGBBAA): actions, descriptions and tone stand out.
    static constexpr std::uint32_t colourOf(ChatType type) noexcept {
        switch (type) {
            case ChatType::Me: return 0xC2A2DAFF;
            case ChatType::Do: return 0x9CCF6FFF;
            case ChatType::OocLocal: return 0x97A2B6FF;
            case ChatType::Shout: return 0xFFD37AFF;
            case ChatType::Whisper: return 0x8FB8E8FF;
            case ChatType::Normal: break;
        }
        return 0xE8E6E1FF;
    }

    static std::string formatMessage(
        ChatType type,
        const std::string& characterName,
        const std::string& text) {
        switch (type) {
            case ChatType::Normal:
                return characterName + " dice: " + text;
            case ChatType::Me:
                return "* " + characterName + " " + text;
            case ChatType::Do:
                return "* " + text + " (( " + characterName + " ))";
            case ChatType::OocLocal:
                return "(( [OOC] " + characterName + ": " + text + " ))";
            case ChatType::Shout:
                return characterName + " grita: ¡" + text + "!";
            case ChatType::Whisper:
                return characterName + " susurra: " + text;
        }
        return text;
    }

    static std::vector<int> filterRecipientsInRange(
        const ProximityRecipient& sender,
        const std::vector<ProximityRecipient>& candidates,
        float radius = kDefaultRadius) {
        const float radiusSq = radius * radius;
        std::vector<int> out;
        out.reserve(candidates.size());

        for (const auto& c : candidates) {
            if (c.virtualWorld != sender.virtualWorld || c.interior != sender.interior) {
                continue;
            }
            if (sender.position.distanceSq(c.position) <= radiusSq) {
                out.push_back(c.playerId);
            }
        }
        return out;
    }
};

}  // namespace rp::domain
