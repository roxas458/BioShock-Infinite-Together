#pragma once
#include "bit/gameplay.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <map>
#include <set>

namespace bit {
enum class WorldKind : std::uint32_t { door=1, container=2, item=3, switch_object=4, environment=5 };
struct WorldObject {
    std::uint32_t id{}, generation{};
    WorldKind kind{};
    std::uint32_t state{};
    std::array<float,3> position{};
    bool operator==(const WorldObject&) const = default;
};
struct WorldSnapshot {
    std::uint32_t tick{};
    std::vector<WorldObject> objects;
    bool operator==(const WorldSnapshot&) const = default;
};
constexpr std::size_t world_limit=32, world_record_size=28, world_header_size=8;
inline bool valid_world(const WorldSnapshot& s) {
    if (!s.tick || s.objects.size()>world_limit) return false;
    std::set<std::uint32_t> ids;
    for (const auto& o:s.objects) {
        if (o.id<200 || !o.generation || o.kind<WorldKind::door ||
            o.kind>WorldKind::environment || o.state>1 ||
            !ids.insert(o.id).second) return false;
        for (auto v:o.position)
            if (!std::isfinite(v) || std::abs(v)>10000000.f) return false;
    }
    return true;
}
inline std::optional<std::vector<std::uint8_t>> encode_world(const WorldSnapshot& s) {
    if (!valid_world(s)) return std::nullopt;
    std::vector<std::uint8_t> bytes;
    bytes.reserve(world_header_size+s.objects.size()*world_record_size);
    auto put=[&](std::uint32_t v){
        for (int shift:{24,16,8,0}) bytes.push_back(static_cast<std::uint8_t>(v>>shift));
    };
    put(s.tick); put(static_cast<std::uint32_t>(s.objects.size()));
    for (const auto& o:s.objects) {
        put(o.id); put(o.generation); put(static_cast<std::uint32_t>(o.kind)); put(o.state);
        for (auto v:o.position) put(std::bit_cast<std::uint32_t>(v));
    }
    return bytes;
}
inline std::optional<WorldSnapshot> decode_world(std::span<const std::uint8_t> bytes) {
    if (bytes.size()<world_header_size ||
        bytes.size()>world_header_size+world_limit*world_record_size) return std::nullopt;
    std::size_t i=0;
    auto get=[&](){
        std::uint32_t v=0;
        for (int j=0;j<4;++j) v=(v<<8)|bytes[i++];
        return v;
    };
    WorldSnapshot s{get(),{}};
    auto count=get();
    if (count>world_limit || bytes.size()!=world_header_size+count*world_record_size)
        return std::nullopt;
    for (std::uint32_t j=0;j<count;++j) {
        WorldObject o; o.id=get(); o.generation=get();
        o.kind=static_cast<WorldKind>(get()); o.state=get();
        for (auto& v:o.position) v=std::bit_cast<float>(get());
        s.objects.push_back(o);
    }
    if (!valid_world(s)) return std::nullopt;
    return s;
}
inline WorldSnapshot synthetic_world(const GameplayState& g) {
    WorldSnapshot s{g.tick,{}};
    s.objects.push_back({200,1,WorldKind::switch_object,g.shared_switch,{0,0,0}});
    s.objects.push_back({210,1,WorldKind::door,g.shared_switch,{10,0,0}});
    s.objects.push_back({211,1,WorldKind::container,g.collected_mask?1u:0u,{20,0,0}});
    s.objects.push_back({212,1,WorldKind::environment,g.shared_switch,{30,0,0}});
    for (std::uint32_t i=0;i<8;++i)
        if (!(g.collected_mask&(1u<<i)))
            s.objects.push_back({201+i,1,WorldKind::item,1,{float(i),10,0}});
    // A separate decorative object exercises disappearance and reappearance.
    if (g.tick%4<3)
        s.objects.push_back({220,g.tick/4+1,WorldKind::environment,1,{40,0,0}});
    return s;
}
inline bool consistent_world(const WorldSnapshot& s,const GameplayState& g) {
    if (!valid_world(s) || !valid_gameplay(g) || s.tick!=g.tick) return false;
    auto find=[&](std::uint32_t id)->const WorldObject* {
        for (const auto& o:s.objects) if (o.id==id) return &o;
        return nullptr;
    };
    auto check=[&](std::uint32_t id,WorldKind kind,std::uint32_t state){
        auto o=find(id);
        return o && o->generation==1 && o->kind==kind && o->state==state;
    };
    if (!check(200,WorldKind::switch_object,g.shared_switch) ||
        !check(210,WorldKind::door,g.shared_switch) ||
        !check(211,WorldKind::container,g.collected_mask?1u:0u) ||
        !check(212,WorldKind::environment,g.shared_switch)) return false;
    for (std::uint32_t i=0;i<8;++i) {
        if (g.collected_mask&(1u<<i)) { if (find(201+i)) return false; }
        else if (!check(201+i,WorldKind::item,1)) return false;
    }
    return true;
}
struct WorldDelta {
    std::vector<std::uint32_t> spawned,despawned,updated;
};
class WorldRegistry {
public:
    std::optional<WorldDelta> apply(const WorldSnapshot& s,const GameplayState& g) {
        if (s.tick<=tick_ || !consistent_world(s,g)) return std::nullopt;
        auto history=history_;
        std::map<std::uint32_t,WorldObject> next;
        WorldDelta d;
        for (const auto& o:s.objects) {
            auto old=current_.find(o.id);
            auto seen=history.find(o.id);
            bool same=old!=current_.end() && old->second.generation==o.generation;
            if (seen!=history.end() && (o.generation<seen->second ||
                (!same && o.generation==seen->second))) return std::nullopt;
            if (same && old->second.kind!=o.kind) return std::nullopt;
            history[o.id]=o.generation;
            if (history.size()>4096) return std::nullopt;
            next.emplace(o.id,o);
            if (!same) {
                d.spawned.push_back(o.id);
                if (old!=current_.end()) d.despawned.push_back(o.id);
            } else if (old->second!=o) d.updated.push_back(o.id);
        }
        for (const auto& entry:current_)
            if (!next.contains(entry.first)) d.despawned.push_back(entry.first);
        current_.swap(next); history_.swap(history); tick_=s.tick;
        return d;
    }
    std::size_t size() const { return current_.size(); }
    std::uint32_t tick() const { return tick_; }
    const WorldObject* find(std::uint32_t id) const {
        auto it=current_.find(id);
        return it==current_.end()?nullptr:&it->second;
    }
private:
    std::uint32_t tick_{};
    std::map<std::uint32_t,WorldObject> current_;
    std::map<std::uint32_t,std::uint32_t> history_;
};
}
