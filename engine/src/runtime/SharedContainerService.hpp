#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

#include "haylen/storage/SharedContainerProvider.hpp"

namespace haylen::platform {

// Provides `haylen.storage.SharedContainer` for a platform from the function that finds the folder of an app group, which throws `core::ContractError` with `denied` and the sentence of what the app lacks where the platform keeps the group from it. It checks the identifier of the group first, creates the folder when it is missing and keeps the text it answers until the next call.
class SharedContainerService final : public storage::SharedContainerProvider {
  public:
    using Find = std::function<std::filesystem::path(std::string_view group)>;

    explicit SharedContainerService(Find find);

    [[nodiscard]] std::string_view getFolder(std::string_view group) override;

  private:
    Find findFolder;
    std::string folder;
};

} // namespace haylen::platform
