#include "bit/engine.hpp"
#include <iostream>
#include <string_view>

namespace {
class SyntheticSource final : public bit::EngineSource {
public:
    bit::SourceKind kind() const noexcept override { return bit::SourceKind::synthetic; }
    std::optional<bit::Snapshot> read() const override {
        return bit::Snapshot{1, 1, {
            {1, bit::ObjectKind::player, "Test player", std::array<float, 3>{0,0,0}},
            {2, bit::ObjectKind::companion, "Test companion", std::nullopt},
            {3, bit::ObjectKind::world_object, "Test object", std::nullopt}}};
    }
};
}
int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "bit_engine_probe synthetic | live\n";
        return 2;
    }
    const std::string_view mode(argv[1]);
    if (mode == "live") {
        bit::UnavailableSource source;
        if (source.read()) return 1;
        std::cout << "Live engine integration unavailable; no game objects read.\n";
        return 3;
    }
    if (mode != "synthetic") return 2;
    SyntheticSource source;
    bit::Registry registry;
    auto snapshot = source.read();
    if (!snapshot || !registry.apply(*snapshot)) return 1;
    std::cout << "SYNTHETIC ONLY: " << registry.size() << " test objects\n";
    for (const auto& object : snapshot->objects)
        std::cout << object.id << ": " << object.name << '\n';
    return 0;
}
