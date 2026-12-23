#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/debug/Inspector.hpp"
#include "haylen/debug/PropertyInspector.hpp"
#include "haylen/net/PeerWatch.hpp"

namespace haylen::net {

class NetPlugin;
class StateReplicator;

// The root `network` of the inspector: `conditions`, the simulated network, whose values the person edits, `connections`, the figures of the connection to every player, and `replicators`, with the objects of each one by their identifiers, their types, their owners and the fields that this player shows.
class NetworkInspector final : public debug::Inspector::Root {
  public:
    static constexpr std::string_view kName = "network";

    // The plugin and the types must outlive the root.
    NetworkInspector(NetPlugin& plugin, const core::TypeRegistry& types);

    void summarize(std::string& value) override;
    void list(std::span<const std::string> path, debug::Inspector::Listing& listing) override;
    void set(std::span<const std::string> path, std::string_view text) override;

  private:
    using Writer = debug::Inspector::Writer;

    static constexpr std::string_view kConditions = "conditions";
    static constexpr std::string_view kConnections = "connections";
    static constexpr std::string_view kReplicators = "replicators";
    static constexpr std::string_view kObjects = "objects";
    static constexpr std::string_view kFields = "fields";

    [[noreturn]] static void refuse(std::span<const std::string> path);
    void listRoot(Writer& entries);

    // Each lists the values under the keys of a path after its name, and returns `false` for keys that lead nowhere.
    [[nodiscard]] bool listConditions(std::span<const std::string> keys, Writer& entries);
    [[nodiscard]] bool listConnections(std::span<const std::string> keys, Writer& entries);
    [[nodiscard]] bool listReplicators(std::span<const std::string> keys, Writer& entries);
    [[nodiscard]] static bool listReplicator(const StateReplicator& replicator, std::span<const std::string> keys, Writer& entries);
    [[nodiscard]] static bool listObject(const StateReplicator& replicator, std::uint32_t object, std::span<const std::string> keys, Writer& entries);

    static void listConnection(const PeerWatch::Connection& connection, Writer& entries);
    static void addNumber(Writer& entries, std::string_view key, double value, std::string_view unit);

    // The replicator at a place that counts from 1, or null.
    [[nodiscard]] StateReplicator* findReplicator(std::string_view place) const;
    [[nodiscard]] std::size_t countReplicators() const;

    NetPlugin& net;
    const core::TypeDescriptor& conditionsType;
    debug::PropertyInspector properties;
    std::vector<PeerWatch::Connection> connections;
};

} // namespace haylen::net
