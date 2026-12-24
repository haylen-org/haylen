#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Result.hpp"

namespace haylen::assets {

// Tells the asset manager which assets have their bytes on the device and brings the ones that do not before it reads them, such as the content of a protected release whose files download on demand. The content plugin adds the source of the content manager through `Manager::addSource`, and without a source every asset is on the device. The manager calls it on the frame thread.
class Source {
  public:
    using Progress = std::function<void(float)>;
    using Completion = std::function<void(core::Result<void>)>;

    virtual ~Source() = default;

    [[nodiscard]] virtual bool isLocal(std::string_view path) const = 0;

    // Brings the assets of the paths and calls `done` once, with the failure of a file that did not come down or with none once every one is on the device, after any number of calls of `progress` with the share brought from 0 to 1. Both run on the frame thread through the event loop, never inside the call.
    virtual void acquire(std::vector<std::string> paths, Progress progress, Completion done) = 0;
};

} // namespace haylen::assets
