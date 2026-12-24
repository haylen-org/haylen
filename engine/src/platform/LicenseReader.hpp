#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/platform/License.hpp"
#include "haylen/platform/NoticesClient.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::platform {

// Reads the licenses of the app from the files of its notices, which the platform hands over off the frame thread: the index `haylen-licenses.json` first and then every text that it lists. The engine that owns the job system owns the reader, and every read answers on the frame thread at a later pump.
class LicenseReader final {
  public:
    static constexpr std::string_view kIndex = "haylen-licenses.json";

    using Callback = std::function<void(std::vector<License> licenses, std::optional<core::ContractError> failure)>;

    LicenseReader(core::JobSystem& owningJobs, NoticesClient platformNotices);

    void read(Callback callback);

    // Answers the reads that ended since the last pump, and returns whether it answered any.
    bool pump();

  private:
    class Reading;

    core::JobSystem& jobs;
    NoticesClient notices;
    std::vector<std::shared_ptr<Reading>> readings;
};

} // namespace haylen::platform
