#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace bit {
enum class ObjectKind { unknown, player, npc, companion, world_object };
enum class SourceKind { synthetic, unavailable };
struct Object {
    std::uint64_t id{};
    ObjectKind kind{ObjectKind::unknown};
    std::string name;
    std::optional<std::array<float, 3>> position;
};
struct Snapshot {
    std::uint64_t epoch{};
    std::uint64_t sequence{};
    std::vector<Object> objects;
};
class EngineSource {
public:
    virtual ~EngineSource() = default;
    virtual SourceKind kind() const noexcept = 0;
    virtual std::optional<Snapshot> read() const = 0;
};
class UnavailableSource final : public EngineSource {
public:
    SourceKind kind() const noexcept override { return SourceKind::unavailable; }
    std::optional<Snapshot> read() const override { return std::nullopt; }
};
struct Delta {
    std::vector<std::uint64_t> added, removed, changed;
};
class Registry {
public:
    // Complete snapshots only; rejection leaves previous state intact.
    std::optional<Delta> apply(const Snapshot& snapshot);
    const Object* find(std::uint64_t id) const noexcept;
    std::size_t size() const noexcept { return objects_.size(); }
private:
    std::map<std::uint64_t, Object> objects_;
    std::uint64_t epoch_{}, sequence_{};
    bool initialized_{};
};
}
