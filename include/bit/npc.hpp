#pragma once
#include "bit/player.hpp"
#include <map>
#include <set>

namespace bit {
constexpr std::size_t npc_limit=20, npc_record_size=44, npc_header_size=8;
struct NpcState {
    std::uint32_t id{}, generation{};
    std::array<float,3> position{};
    float yaw{};
    Appearance appearance{};
    Animation animation{};
    bool operator==(const NpcState&) const = default;
};
struct NpcSnapshot {
    std::uint32_t tick{};
    std::vector<NpcState> actors;
    bool operator==(const NpcSnapshot&) const = default;
};
inline bool valid_npc(const NpcState& n) {
    if (n.id<100 || !n.generation || !std::isfinite(n.yaw) ||
        n.yaw<0.f || n.yaw>=360.f || !valid_appearance(n.appearance) ||
        !valid_animation(n.animation)) return false;
    for (float v:n.position)
        if (!std::isfinite(v) || std::abs(v)>10000000.f) return false;
    return true;
}
inline bool valid_npc_snapshot(const NpcSnapshot& s) {
    if (!s.tick || s.actors.size()>npc_limit) return false;
    std::set<std::uint32_t> ids;
    for (const auto& n:s.actors)
        if (!valid_npc(n) || !ids.insert(n.id).second) return false;
    return true;
}
inline std::optional<std::vector<std::uint8_t>> encode_npcs(const NpcSnapshot& s) {
    if (!valid_npc_snapshot(s)) return std::nullopt;
    std::vector<std::uint8_t> bytes;
    bytes.reserve(npc_header_size+s.actors.size()*npc_record_size);
    auto put=[&](std::uint32_t v) {
        for (int shift:{24,16,8,0}) bytes.push_back(static_cast<std::uint8_t>(v>>shift));
    };
    auto fp=[&](float v){put(std::bit_cast<std::uint32_t>(v));};
    put(s.tick); put(static_cast<std::uint32_t>(s.actors.size()));
    for (const auto& n:s.actors) {
        put(n.id); put(n.generation);
        for (float v:n.position) fp(v);
        fp(n.yaw); put(n.appearance.model); put(n.appearance.variant);
        put(static_cast<std::uint32_t>(n.animation.motion));
        fp(n.animation.phase); fp(n.animation.rate);
    }
    return bytes;
}
inline std::optional<NpcSnapshot> decode_npcs(std::span<const std::uint8_t> bytes) {
    if (bytes.size()<npc_header_size ||
        bytes.size()>npc_header_size+npc_limit*npc_record_size) return std::nullopt;
    std::size_t i=0;
    auto get=[&](){
        std::uint32_t v=0;
        for (int j=0;j<4;++j) v=(v<<8)|bytes[i++];
        return v;
    };
    auto fp=[&](){return std::bit_cast<float>(get());};
    NpcSnapshot s; s.tick=get(); auto count=get();
    if (count>npc_limit || bytes.size()!=npc_header_size+count*npc_record_size)
        return std::nullopt;
    for (std::uint32_t j=0;j<count;++j) {
        NpcState n; n.id=get(); n.generation=get();
        for (auto& v:n.position) v=fp();
        n.yaw=fp(); n.appearance.model=get(); n.appearance.variant=get();
        n.animation.motion=static_cast<Motion>(get());
        n.animation.phase=fp(); n.animation.rate=fp();
        s.actors.push_back(n);
    }
    if (!valid_npc_snapshot(s)) return std::nullopt;
    return s;
}
struct NpcDelta {
    std::vector<std::uint32_t> spawned, despawned, updated;
};
class NpcRegistry {
public:
    // Complete host snapshots; transactional rejection, session-local identity history.
    std::optional<NpcDelta> apply(const NpcSnapshot& s) {
        if (!valid_npc_snapshot(s) || s.tick<=tick_) return std::nullopt;
        auto history=history_;
        std::map<std::uint32_t,NpcState> next;
        NpcDelta d;
        for (const auto& n:s.actors) {
            auto old=current_.find(n.id);
            auto seen=history.find(n.id);
            const bool same=old!=current_.end() && old->second.generation==n.generation;
            if (seen!=history.end() && (n.generation<seen->second ||
                (!same && n.generation==seen->second))) return std::nullopt;
            history[n.id]=n.generation;
            if (history.size()>4096) return std::nullopt;
            next.emplace(n.id,n);
            if (!same) {
                d.spawned.push_back(n.id);
                if (old!=current_.end()) d.despawned.push_back(n.id);
            } else if (old->second!=n) d.updated.push_back(n.id);
        }
        for (const auto& [id,n]:current_)
            if (!next.contains(id)) d.despawned.push_back(id);
        previous_=std::move(current_);
        current_=std::move(next); history_=std::move(history); tick_=s.tick;
        return d;
    }
    std::size_t size() const { return current_.size(); }
    std::uint32_t tick() const { return tick_; }
    std::optional<NpcState> sample(std::uint32_t id,float alpha) const {
        auto n=current_.find(id);
        if (n==current_.end() || !std::isfinite(alpha)) return std::nullopt;
        auto result=n->second;
        auto old=previous_.find(id);
        if (old==previous_.end() || old->second.generation!=result.generation)
            return result;
        alpha=std::clamp(alpha,0.f,1.f);
        const auto& a=old->second;
        for (std::size_t i=0;i<3;++i)
            result.position[i]=std::lerp(a.position[i],result.position[i],alpha);
        result.yaw=blend_angle(a.yaw,result.yaw,alpha);
        if (a.appearance!=result.appearance) {
            if (alpha<0.5f) {result.appearance=a.appearance; result.animation=a.animation;}
        } else result.animation=blend_animation(a.animation,result.animation,alpha);
        return result;
    }
private:
    std::uint32_t tick_{};
    std::map<std::uint32_t,NpcState> previous_,current_;
    std::map<std::uint32_t,std::uint32_t> history_;
};
inline NpcSnapshot synthetic_npcs(std::uint32_t tick) {
    NpcSnapshot s{tick,{}};
    const auto cycle=tick/4;
    s.actors.push_back({100,1,{float(tick),30.f,0.f},float(tick%360),
        {3,0},{Motion::walk,float(tick%10)/10.f,1.f}});
    if (tick%4<3)
        s.actors.push_back({101,cycle+1,{20.f,float(tick),0.f},90.f,
            {4,0},{Motion::idle,0.f,1.f}});
    return s;
}
}
