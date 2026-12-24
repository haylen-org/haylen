#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <string_view>

#include "haylen/io/Package.hpp"
#include "haylen/platform/NoticesProvider.hpp"

namespace haylen::platform {

// Provides `haylen.platform.Notices` for a platform that reads the files of the app at once, from the function that opens its folder `licenses`, which the first read calls. The workers of the I/O pool read through it at the same time.
class NoticesService final : public NoticesProvider {
  public:
    using Open = std::function<std::shared_ptr<io::Package>()>;

    explicit NoticesService(Open opener);

    // Reads from a folder in place of the one of the app from now on, such as the one that the player gets on its command line.
    void setFolder(const std::filesystem::path& folder);

    void read(std::string_view file, HaylenCallback contents) override;

  private:
    [[nodiscard]] std::shared_ptr<io::Package> getFiles();

    Open open;
    std::mutex mutex;
    std::shared_ptr<io::Package> files;
};

} // namespace haylen::platform
