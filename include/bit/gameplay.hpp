#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace bit {
enum class Action : std::uint32_t { none=0, interact=1, collect=2 };
enum class Outcome : std::uint32_t { no_action=0, accepted=1, unavailable=2 };
struct GameplayRequest {
    std::uint32_t actor{}, tick{};
    Action action{};
    std::uint32_t target{};
    bool operator==(const GameplayRequest&) const = default;
};
struct GameplayState {
    std::uint32_t tick{};
    Outcome outcome{};
    std::uint32_t target{}, shared_switch{}, collected_mask{};
    std::array<std::uint32_t,2> interaction_count{}, inventory_count{};
    bool operator==(const GameplayState&) const = default;
};
inline bool valid_request(const GameplayRequest& r) {
    return (r.actor==1 || r.actor==2) && r.tick && (
        (r.action==Action::none && r.target==0) ||
        (r.action==Action::interact && r.target==200) ||
        (r.action==Action::collect && r.target>=201 && r.target<=208));
}
inline bool valid_gameplay(const GameplayState& s) {
    if (!s.tick || s.outcome>Outcome::unavailable || s.shared_switch>1 ||
        s.collected_mask>255) return false;
    if ((s.outcome==Outcome::no_action)!=(s.target==0)) return false;
    if (s.target && (s.target<200 || s.target>208)) return false;
    if (s.outcome==Outcome::unavailable && s.target==200) return false;
    for (auto v:s.interaction_count) if (v>3602) return false;
    for (auto v:s.inventory_count) if (v>8) return false;
    unsigned count=0;
    for (unsigned i=0;i<8;++i) count+=(s.collected_mask>>i)&1u;
    return s.inventory_count[0]+s.inventory_count[1]==count;
}
template<std::size_t N>
std::vector<std::uint8_t> gameplay_pack(const std::array<std::uint32_t,N>& words) {
    std::vector<std::uint8_t> b;
    b.reserve(N*4);
    for (auto w:words) for (int shift:{24,16,8,0})
        b.push_back(static_cast<std::uint8_t>(w>>shift));
    return b;
}
template<std::size_t N>
std::optional<std::array<std::uint32_t,N>> gameplay_unpack(std::span<const std::uint8_t> b) {
    if (b.size()!=N*4) return std::nullopt;
    std::array<std::uint32_t,N> a{};
    std::size_t i=0;
    for (auto& w:a) for (int k=0;k<4;++k) w=(w<<8)|b[i++];
    return a;
}
inline std::optional<std::vector<std::uint8_t>> encode_gameplay_request(const GameplayRequest& r) {
    if (!valid_request(r)) return std::nullopt;
    return gameplay_pack(std::array{r.actor,r.tick,static_cast<std::uint32_t>(r.action),r.target});
}
inline std::optional<GameplayRequest> decode_gameplay_request(std::span<const std::uint8_t> b) {
    auto a=gameplay_unpack<4>(b);
    if (!a) return std::nullopt;
    GameplayRequest r{(*a)[0],(*a)[1],static_cast<Action>((*a)[2]),(*a)[3]};
    if (!valid_request(r)) return std::nullopt;
    return r;
}
inline std::optional<std::vector<std::uint8_t>> encode_gameplay(const GameplayState& s) {
    if (!valid_gameplay(s)) return std::nullopt;
    return gameplay_pack(std::array{s.tick,static_cast<std::uint32_t>(s.outcome),s.target,
        s.shared_switch,s.collected_mask,s.interaction_count[0],s.interaction_count[1],
        s.inventory_count[0],s.inventory_count[1]});
}
inline std::optional<GameplayState> decode_gameplay(std::span<const std::uint8_t> b) {
    auto a=gameplay_unpack<9>(b);
    if (!a) return std::nullopt;
    GameplayState s{(*a)[0],static_cast<Outcome>((*a)[1]),(*a)[2],(*a)[3],(*a)[4],
        {(*a)[5],(*a)[6]},{(*a)[7],(*a)[8]}};
    if (!valid_gameplay(s)) return std::nullopt;
    return s;
}
class GameplayAuthority {
public:
    // Only host-side session logic invokes this; peer identity is assigned by the connection.
    std::optional<GameplayState> apply(const GameplayRequest& r,std::uint32_t assigned_actor) {
        if (!valid_request(r) || r.actor!=assigned_actor || r.tick<=last_[r.actor-1] ||
            r.tick<state_.tick || r.tick>3602) return std::nullopt;
        auto next=state_;
        next.tick=r.tick; next.target=r.target; next.outcome=Outcome::no_action;
        auto index=r.actor-1;
        if (r.action==Action::interact) {
            next.shared_switch^=1u;
            ++next.interaction_count[index];
            next.outcome=Outcome::accepted;
        } else if (r.action==Action::collect) {
            auto bit=1u<<(r.target-201);
            if (next.collected_mask&bit) next.outcome=Outcome::unavailable;
            else {
                next.collected_mask|=bit;
                ++next.inventory_count[index];
                ++next.interaction_count[index];
                next.outcome=Outcome::accepted;
            }
        }
        if (!valid_gameplay(next)) return std::nullopt;
        last_[index]=r.tick; state_=next;
        return state_;
    }
private:
    GameplayState state_{};
    std::array<std::uint32_t,2> last_{};
};
inline GameplayRequest synthetic_action(std::uint32_t id,std::uint32_t tick) {
    if (id==1 && tick%6==3) return {id,tick,Action::none,0};
    if (tick%3==0) return {id,tick,Action::interact,200};
    if (tick%3==1) return {id,tick,Action::collect,201+(tick/3+(id==2 && tick%2==0?1u:0u))%8};
    return {id,tick,Action::none,0};
}
}
