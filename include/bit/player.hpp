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
// Abstract model/variant IDs; these do not refer to UE3 assets.
enum class Motion : std::uint32_t { idle, walk, run, jump, crouch, crouch_walk };
struct Appearance {
    std::uint32_t model{1}, variant{};
    bool operator==(const Appearance&) const = default;
};
struct Animation {
    Motion motion{Motion::idle};
    float phase{}, rate{1.f};
    bool operator==(const Animation&) const = default;
};
inline bool valid_appearance(const Appearance& a) {
    return a.model>=1 && a.model<=16 && a.variant<=15;
}
inline bool valid_animation(const Animation& a) {
    return a.motion<=Motion::crouch_walk && std::isfinite(a.phase) &&
        a.phase>=0.f && a.phase<=1.f && std::isfinite(a.rate) &&
        a.rate>=0.f && a.rate<=4.f;
}
inline const char* motion_name(Motion m) {
    switch (m) {
    case Motion::idle: return "idle";
    case Motion::walk: return "walk";
    case Motion::run: return "run";
    case Motion::jump: return "jump";
    case Motion::crouch: return "crouch";
    case Motion::crouch_walk: return "crouch_walk";
    }
    return "unknown";
}
inline bool cyclic(Motion m) { return m!=Motion::jump; }
inline float blend_angle(float a,float b,float alpha) {
    if (alpha<=0.f) return a;
    if (alpha>=1.f) return b;
    return std::fmod(a+std::remainder(b-a,360.f)*alpha+360.f,360.f);
}
inline Animation blend_animation(Animation a,Animation b,float alpha) {
    if (alpha<=0.f) return a;
    if (alpha>=1.f) return b;
    if (a.motion!=b.motion) return alpha<0.5f?a:b;
    b.rate=std::lerp(a.rate,b.rate,alpha);
    if (cyclic(a.motion)) {
        auto arc=std::remainder(b.phase-a.phase,1.f);
        b.phase=std::fmod(a.phase+arc*alpha+1.f,1.f);
    } else b.phase=std::lerp(a.phase,b.phase,alpha);
    return b;
}
struct AnimationBlend {
    Animation from, to;
    float weight{};
};
struct PlayerState {
    std::uint32_t id{}, tick{};
    std::array<float,3> position{};
    float yaw{}, pitch{};
    float body_yaw{};
    Appearance appearance{};
    Animation animation{};
    bool operator==(const PlayerState&) const = default;
};
constexpr std::size_t player_payload_size=52;
static_assert(sizeof(float)==4);
inline bool valid_player(const PlayerState& s) {
    if ((s.id!=1 && s.id!=2) || !s.tick) return false;
    for (float v:s.position)
        if (!std::isfinite(v) || std::abs(v)>10000000.f) return false;
    return std::isfinite(s.yaw) && s.yaw>=0 && s.yaw<360 &&
           std::isfinite(s.pitch) && s.pitch>=-90 && s.pitch<=90 && std::isfinite(s.body_yaw) &&
           s.body_yaw>=0.f && s.body_yaw<360.f &&
           valid_appearance(s.appearance) && valid_animation(s.animation);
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
    put(std::bit_cast<std::uint32_t>(s.body_yaw));
    put(s.appearance.model); put(s.appearance.variant);
    put(static_cast<std::uint32_t>(s.animation.motion));
    put(std::bit_cast<std::uint32_t>(s.animation.phase));
    put(std::bit_cast<std::uint32_t>(s.animation.rate));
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
    s.body_yaw=std::bit_cast<float>(get());
    s.appearance.model=get(); s.appearance.variant=get();
    s.animation.motion=static_cast<Motion>(get());
    s.animation.phase=std::bit_cast<float>(get());
    s.animation.rate=std::bit_cast<float>(get());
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
        s.yaw=blend_angle(previous_->yaw,current_->yaw,alpha);
        s.body_yaw=blend_angle(previous_->body_yaw,current_->body_yaw,alpha);
        s.appearance=alpha<0.5f?previous_->appearance:current_->appearance;
        s.animation=previous_->appearance!=current_->appearance
            ? (alpha<0.5f?previous_->animation:current_->animation)
            : blend_animation(previous_->animation,current_->animation,alpha);
        return s;
    }
    // A renderer can consume these endpoints; no animation playback is performed here.
    std::optional<AnimationBlend> animation_blend(float alpha) const {
        if (!current_ || !std::isfinite(alpha)) return std::nullopt;
        if (!previous_) return AnimationBlend{current_->animation,current_->animation,1.f};
        alpha=std::clamp(alpha,0.f,1.f);
        if (previous_->appearance!=current_->appearance)
            return alpha<0.5f
                ? AnimationBlend{previous_->animation,previous_->animation,1.f}
                : AnimationBlend{current_->animation,current_->animation,1.f};
        if (previous_->animation.motion==current_->animation.motion) {
            auto a=blend_animation(previous_->animation,current_->animation,alpha);
            return AnimationBlend{a,a,1.f};
        }
        return AnimationBlend{previous_->animation,current_->animation,alpha};
    }
private:
    std::uint32_t id_;
    std::optional<PlayerState> previous_,current_;
};
inline PlayerState synthetic_player(std::uint32_t id,std::uint32_t tick) {
    PlayerState s{id,tick,{static_cast<float>(tick)*2.f,static_cast<float>(id)*10.f,0.f},
        static_cast<float>((tick%360)*5%360),0.f};
    s.body_yaw=s.yaw;
    s.appearance={id,0};
    s.animation={static_cast<Motion>((tick/3)%6),static_cast<float>(tick%10)/10.f,1.f};
    return s;
}
}
