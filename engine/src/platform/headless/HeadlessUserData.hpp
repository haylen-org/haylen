#pragma once

#include <atomic>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/platform/UserDataProvider.hpp"

namespace haylen::platform {

// The user data of the headless runtime, which keeps the files of each app in a folder of its own under the folder of the run and counts the commits that a platform which saves on request would make.
class HeadlessUserData final : public UserDataProvider {
  public:
    explicit HeadlessUserData(std::filesystem::path folder) : root(std::move(folder)) {}

    [[nodiscard]] std::string_view getDirectory(std::string_view identifier) override {
        const std::u8string path = (root / std::string(identifier)).u8string();
        directory.assign(path.begin(), path.end());
        return directory;
    }

    void persist() override {
        ++persists;
    }

    [[nodiscard]] std::string_view getRefusal() noexcept override {
        return refusal;
    }

    // Keeps the user data from the apps that start afterwards with the sentence, as a web page whose user data another tab holds does, or gives it back with an empty text.
    void setRefusal(std::string value) {
        refusal = std::move(value);
    }

    [[nodiscard]] int getPersists() const noexcept {
        return persists.load();
    }

  private:
    std::filesystem::path root;
    std::string directory;
    std::string refusal;
    std::atomic<int> persists = 0;
};

} // namespace haylen::platform
