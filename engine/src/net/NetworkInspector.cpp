#include "net/NetworkInspector.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <stdexcept>

#include "haylen/core/EnumNames.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/NetworkConditions.hpp"
#include "haylen/net/StateReplicator.hpp"
#include "haylen/net/StateSchema.hpp"

namespace haylen::net {

NetworkInspector::NetworkInspector(NetPlugin& plugin, const core::TypeRegistry& types) : net(plugin), conditionsType(types.get<NetworkConditions>()) {}

void NetworkInspector::refuse(std::span<const std::string> path) {
    throw std::invalid_argument(std::format("The inspector finds nothing at \"{}.{}\".", kName, debug::Inspector::joinPath(path)));
}

void NetworkInspector::summarize(std::string& value) {
    net.getPeerWatch().readConnections(connections);
    debug::Inspector::appendCount(value, connections.size(), "connection", "connections");
}

void NetworkInspector::list(std::span<const std::string> path, debug::Inspector::Listing& listing) {
    Writer entries(listing);
    if (path.empty()) {
        listRoot(entries);
        return;
    }

    const std::span<const std::string> keys = path.subspan(1);
    const bool listed = (path.front() == kConditions && listConditions(keys, entries)) || (path.front() == kConnections && listConnections(keys, entries)) || (path.front() == kReplicators && listReplicators(keys, entries));
    if (!listed) {
        refuse(path);
    }
}

void NetworkInspector::set(std::span<const std::string> path, std::string_view text) {
    if (path.size() != 2 || path.front() != kConditions) {
        throw std::invalid_argument(std::format("The inspector edits only the values of \"{}.{}\" of the network. Change an object of a match on the player that writes it.", kName, kConditions));
    }

    const core::TypeDescriptor::Property& property = debug::PropertyInspector::find(conditionsType, path[1]);
    NetworkConditions conditions = net.getPeerWatch().getConditions();
    property.write(&conditions, debug::PropertyInspector::read(property, text));
    net.getPeerWatch().setConditions(conditions);
}

void NetworkInspector::listRoot(Writer& entries) {
    const std::optional<NetworkConditions::Profile> profile = net.getPeerWatch().getConditions().findProfile();
    net.getPeerWatch().readConnections(connections);
    entries.add(kConditions, kConditions, true).value = profile ? core::EnumNames<NetworkConditions::Profile>::name(*profile) : std::string_view("custom");
    debug::Inspector::appendCount(entries.add(kConnections, kConnections, true).value, connections.size(), "connection", "connections");
    debug::Inspector::appendCount(entries.add(kReplicators, kReplicators, true).value, countReplicators(), "replicator", "replicators");
}

bool NetworkInspector::listConditions(std::span<const std::string> keys, Writer& entries) {
    if (!keys.empty()) {
        return false;
    }

    const NetworkConditions& conditions = net.getPeerWatch().getConditions();
    properties.list(conditionsType, [&conditions](const core::TypeDescriptor::Property& property) { return property.read(&conditions); }, entries);
    return true;
}

bool NetworkInspector::listConnections(std::span<const std::string> keys, Writer& entries) {
    net.getPeerWatch().readConnections(connections);
    if (keys.empty()) {
        for (std::size_t place = 0; place < connections.size() && !entries.isFull(); ++place) {
            entries.add(std::to_string(place + 1), "connection", true).value = std::format("Player {} to {}", connections[place].localPlayer, connections[place].player);
        }

        return true;
    }

    const std::uint32_t number = debug::Inspector::readIndex(keys.front()).value_or(0);
    if (keys.size() != 1 || number == 0 || number > connections.size()) {
        return false;
    }

    listConnection(connections[number - 1], entries);
    return true;
}

void NetworkInspector::listConnection(const PeerWatch::Connection& connection, Writer& entries) {
    addNumber(entries, "localPlayer", connection.localPlayer, {});
    entries.add("role", "enum", false).value = core::EnumNames<Peer::Role>::name(connection.role);
    addNumber(entries, "player", connection.player, {});
    addNumber(entries, "roundTrip", connection.stats.roundTrip, "seconds");
    addNumber(entries, "jitter", connection.jitter, "seconds");
    addNumber(entries, "loss", connection.stats.loss, {});
    addNumber(entries, "sentRate", connection.sentRate, "bytes per second");
    addNumber(entries, "receivedRate", connection.receivedRate, "bytes per second");
    entries.add("relayed", "boolean", false).value = connection.stats.relayed ? "true" : "false";
}

void NetworkInspector::addNumber(Writer& entries, std::string_view key, double value, std::string_view unit) {
    debug::Inspector::Entry& entry = entries.add(key, "number", false);
    debug::Inspector::appendNumber(entry.value, value);
    entry.metadata.unit.assign(unit);
}

std::size_t NetworkInspector::countReplicators() const {
    std::size_t count = 0;
    net.forEachReplicator([&count](const StateReplicator&) { ++count; });
    return count;
}

StateReplicator* NetworkInspector::findReplicator(std::string_view place) const {
    const std::uint32_t wanted = debug::Inspector::readIndex(place).value_or(0);
    std::uint32_t number = 0;
    StateReplicator* found = nullptr;
    // clang-format off
    net.forEachReplicator([&](StateReplicator& replicator) {
        ++number;
        if (number == wanted) {
            found = &replicator;
        }
    });
    // clang-format on
    return found;
}

bool NetworkInspector::listReplicators(std::span<const std::string> keys, Writer& entries) {
    if (!keys.empty()) {
        const StateReplicator* replicator = findReplicator(keys.front());
        return replicator != nullptr && listReplicator(*replicator, keys.subspan(1), entries);
    }

    std::size_t place = 0;
    // clang-format off
    net.forEachReplicator([&](const StateReplicator& replicator) {
        ++place;
        if (!entries.isFull()) {
            debug::Inspector::appendCount(entries.add(std::to_string(place), "replicator", true).value, replicator.getObjects().size(), "object", "objects");
        }
    });
    // clang-format on
    return true;
}

bool NetworkInspector::listReplicator(const StateReplicator& replicator, std::span<const std::string> keys, Writer& entries) {
    if (keys.empty()) {
        entries.add("authority", "boolean", false).value = replicator.isAuthority() ? "true" : "false";
        debug::Inspector::appendCount(entries.add(kObjects, kObjects, true).value, replicator.getObjects().size(), "object", "objects");
        return true;
    }

    if (keys.front() != kObjects) {
        return false;
    }

    if (keys.size() > 1) {
        const std::optional<std::uint32_t> object = debug::Inspector::readIndex(keys[1]);
        return object && replicator.hasObject(*object) && listObject(replicator, *object, keys.subspan(2), entries);
    }

    std::vector<std::uint32_t> objects = replicator.getObjects();
    std::ranges::sort(objects);
    for (const std::uint32_t object : objects) {
        if (entries.isFull()) {
            break;
        }

        entries.add(std::to_string(object), "object", true).value = replicator.getSchema().getTypes()[replicator.getType(object)].name;
    }

    return true;
}

bool NetworkInspector::listObject(const StateReplicator& replicator, std::uint32_t object, std::span<const std::string> keys, Writer& entries) {
    const StateSchema::Type& type = replicator.getSchema().getTypes()[replicator.getType(object)];
    if (keys.empty()) {
        const std::optional<std::uint32_t> owner = replicator.getOwner(object);
        entries.add("type", "string", false).value = type.name;
        entries.add("owner", "string", false).value = owner ? std::format("Player {}", *owner) : std::string("Nobody");
        debug::Inspector::appendCount(entries.add(kFields, kFields, true).value, type.fields.size(), "field", "fields");
        return true;
    }

    if (keys.size() != 1 || keys.front() != kFields) {
        return false;
    }

    for (std::size_t field = 0; field < type.fields.size(); ++field) {
        debug::PropertyInspector::appendValue(entries.add(type.fields[field].name, core::EnumNames<StateSchema::FieldKind>::name(type.fields[field].kind), false).value, replicator.getValue(object, field));
    }

    return true;
}

} // namespace haylen::net
