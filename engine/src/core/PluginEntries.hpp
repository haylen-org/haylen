#pragma once

#include <memory>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/OwnedEntries.hpp"

namespace haylen::core {

class PluginCalls;

// The entries of a registry of the contract whose objects workers call, such as the decoders of images. An entry that leaves, by its removal, the end of its owner or the end of the entries, first leaves the list that the engine asks and then closes the calls of its object, so the object is free once `remove` or the end of the owner returned.
class PluginEntries final {
  public:
    PluginEntries();

    // Keeps the connection of an entry that joined its list with the calls of its object, or none for an entry without one, such as extensions of files.
    [[nodiscard]] HaylenHandle add(Connection connection, std::shared_ptr<PluginCalls> calls, const Lifetime& owner);

    // Throws `ContractError` with `HAYLEN_RESULT_STALE` for an entry that left, with a sentence that starts with `subject`, such as `The decoder 3`.
    void remove(HaylenHandle handle, std::string_view subject);
    void clear();

  private:
    struct Entry {
        Connection connection;
        std::shared_ptr<PluginCalls> calls;
    };

    static void leave(const Entry& entry);

    OwnedEntries<Entry> entries;
};

} // namespace haylen::core
