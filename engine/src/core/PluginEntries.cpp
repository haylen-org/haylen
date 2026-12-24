#include "core/PluginEntries.hpp"

#include <utility>

#include "haylen/core/PluginCalls.hpp"

namespace haylen::core {

PluginEntries::PluginEntries() : entries(&PluginEntries::leave) {}

HaylenHandle PluginEntries::add(Connection connection, std::shared_ptr<PluginCalls> calls, const Lifetime& owner) {
    return entries.add({.connection = std::move(connection), .calls = std::move(calls)}, owner);
}

void PluginEntries::remove(HaylenHandle handle, std::string_view subject) {
    entries.remove(handle, subject);
}

void PluginEntries::clear() {
    entries.clear();
}

void PluginEntries::leave(const Entry& entry) {
    Connection(entry.connection).disconnect();
    if (entry.calls) {
        entry.calls->close();
    }
}

} // namespace haylen::core
