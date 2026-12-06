#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace bit {
struct PlayerState {
    std::uint32_t id{}, tick{};
    std::array<float,3> position{};
    float yaw{}, pitch{};
    bool operator==(const PlayerState&) const = default;
};
constexpr std::size_t player_payload_size=28;
static_assert(sizeof(float)==4);
inline bool valid_player(const PlayerState& s) {
    if ((s.id!=1 && s.id!=2) || !s.tick) return false;
    for (float v:s.position)
        if (!std::isfinite(v) || std::abs(v)>10000000.f) return false;
    return std::isfinite(s.yaw) && s.yaw>=0 && s.yaw<360 &&
           std::isfinite(s.pitch) && s.pitch>=-90 && s.pitch<=90;
}
inline std::optional<std::vector<std::uint8_t>> encode_player(const PlayerState& s) {
    if (!valid_player(s)) return std::nullopt;
    std::vector<std::uint8_t> result;
    result.reserve(player_payload_size);
    auto put=[&](std::uint32_t x) {
        for (int shift:{24,16,8,0}) result.push_back(static_cast<std::uint8_t>(x>>shift));
    };
    put(s.id); put(s.tick);
    for (float v:s.position) put(std::bit_cast<std::uint32_t>(v));
    put(std::bit_cast<std::uint32_t>(s.yaw));
    put(std::bit_cast<std::uint32_t>(s.pitch));
    return result;
}
inline std::optional<PlayerState> decode_player(std::span<const std::uint8_t> bytes) {
    if (bytes.size()!=player_payload_size) return std::nullopt;
    std::size_t i=0;
    auto get=[&]() {
        std::uint32_t x=0;
        for (int j=0;j<4;++j) x=(x<<8)|bytes[i++];
        return x;
    };
    PlayerState s;
    s.id=get(); s.tick=get();
    for (auto& v:s.position) v=std::bit_cast<float>(get());
    s.yaw=std::bit_cast<float>(get());
    s.pitch=std::bit_cast<float>(get());
    if (!valid_player(s)) return std::nullopt;
    return s;
}
class PlayerTrack {
public:
    explicit PlayerTrack(std::uint32_t id):id_(id){}
    bool accept(const PlayerState& s) {
        if (!valid_player(s) || s.id!=id_ || (current_ && s.tick<=current_->tick))
            return false;
        previous_=current_;
        current_=s;
        return true;
    }
    const std::optional<PlayerState>& latest() const { return current_; }
    // Sample between the last two accepted snapshots. No extrapolation.
    std::optional<PlayerState> sample(float alpha) const {
        if (!current_ || !std::isfinite(alpha)) return std::nullopt;
        if (!previous_) return current_;
        alpha=std::clamp(alpha,0.f,1.f);
        auto s=*current_;
        for (std::size_t i=0;i<3;++i)
            s.position[i]=std::lerp(previous_->position[i],current_->position[i],alpha);
        s.pitch=std::lerp(previous_->pitch,current_->pitch,alpha);
        float arc=std::remainder(current_->yaw-previous_->yaw,360.f);
        s.yaw=std::fmod(previous_->yaw+arc*alpha+360.f,360.f);
        return s;
    }
private:
    std::uint32_t id_;
    std::optional<PlayerState> previous_,current_;
};
inline PlayerState synthetic_player(std::uint32_t id,std::uint32_t tick) {
    return {id,tick,{static_cast<float>(tick)*2.f,static_cast<float>(id)*10.f,0.f},
        static_cast<float>((tick%360)*5%360),0.f};
}
}
