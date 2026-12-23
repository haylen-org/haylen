#pragma once

#include <functional>
#include <memory>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::assets {

// The callbacks that wait for the load of an asset, whatever its type. Each one takes the state of the load that ended, so a callback that waits never keeps the load alive.
class LoadListeners final {
  public:
    using Callback = std::function<void(const std::shared_ptr<void>& load)>;

    // Waits for the load to end, unless the owner ends or the connection is disconnected before.
    core::Connection add(Callback callback, core::Lifetime owner);

    // Calls back in a later frame with a load that ended already, under the same conditions.
    static core::Connection callLater(core::JobSystem& jobs, std::shared_ptr<void> load, Callback callback, core::Lifetime owner);

    // Calls every listener that waits, which may start other loads, also when one fails, and then throws the first failure, after it wrote the later ones to the log.
    void call(const std::shared_ptr<void>& load);

  private:
    class Listener;

    std::vector<std::shared_ptr<Listener>> waiting;
};

} // namespace haylen::assets
