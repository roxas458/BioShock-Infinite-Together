#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace bit::net {
constexpr std::size_t max_payload = 1024;
enum class Type : std::uint8_t { hello=1, welcome=2, ping=3, pong=4, leave=5, bye=6, player_update=7, player_snapshot=8, npc_snapshot=9, gameplay_request=10, gameplay_snapshot=11, world_snapshot=12 };
struct Frame {
    Type type{};
    std::uint32_t sequence{};
    std::vector<std::uint8_t> payload;
};
using Header = std::array<std::uint8_t, 12>;
inline bool valid_type(Type type) {
    return type >= Type::hello && type <= Type::world_snapshot;
}
inline std::optional<Header> encode(const Frame& f) {
    if (!valid_type(f.type) || !f.sequence || f.payload.size() > max_payload)
        return std::nullopt;
    auto n = static_cast<std::uint32_t>(f.payload.size());
    auto s = f.sequence;
    return Header{'B','I','T',7,static_cast<std::uint8_t>(f.type),0,
        static_cast<std::uint8_t>(n>>8),static_cast<std::uint8_t>(n),
        static_cast<std::uint8_t>(s>>24),static_cast<std::uint8_t>(s>>16),
        static_cast<std::uint8_t>(s>>8),static_cast<std::uint8_t>(s)};
}
inline std::optional<Frame> decode(const Header& h) {
    if (h[0]!='B' || h[1]!='I' || h[2]!='T' || h[3]!=7 || h[5]!=0)
        return std::nullopt;
    const auto type=static_cast<Type>(h[4]);
    const auto n=(static_cast<std::uint32_t>(h[6])<<8)|h[7];
    const auto s=(static_cast<std::uint32_t>(h[8])<<24)|
        (static_cast<std::uint32_t>(h[9])<<16)|
        (static_cast<std::uint32_t>(h[10])<<8)|h[11];
    if (!valid_type(type) || !s || n>max_payload) return std::nullopt;
    return Frame{type,s,std::vector<std::uint8_t>(n)};
}
inline bool matches(const Frame& f, Type t, std::uint32_t sequence,
                    const std::vector<std::uint8_t>& payload={}) {
    return f.type==t && f.sequence==sequence && f.payload==payload;
}
}
