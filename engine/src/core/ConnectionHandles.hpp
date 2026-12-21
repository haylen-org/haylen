#pragma once

#include <map>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"

namespace haylen::core {

// The handles that the registries of the contract answer for the entries they add, each one the connection of an entry of the C++ layer of their plugin, so a handle fails once its entry was removed or its owner ended.
class ConnectionHandles final {
  public:
    [[nodiscard]] HaylenHandle add(core::Connection connection);

    // Removes the entry of the handle. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for an entry that left, with a sentence that starts with `subject`, such as `The drawer 3 of the debug drawings`.
    void remove(HaylenHandle handle, std::string_view subject);

  private:
    std::map<HaylenHandle, core::Connection> added;
    HaylenHandle next = 1;
};

} // namespace haylen::core
