#pragma once

#include <atomic>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/platform/UserDataProvider.hpp"

namespace haylen::platform::headless {

// The user data of the headless runtime, which keeps the files of each app in a folder of its own under the folder of the run, refuses it with the sentence that its device keeps, empty unless a test refuses it, as a web page whose user data another tab holds does, and counts the commits that a platform which saves on request would make.
class UserData final : public UserDataProvider {
  public:
    UserData(std::filesystem::path folder, const std::string& sentence) : root(std::move(folder)), refusal(sentence) {}

    [[nodiscard]] std::string_view getDirectory(std::string_view identifier) override {
        const std::u8string path = (root / std::string(identifier)).u8string();
        directory.assign(path.begin(), path.end());
        return directory;
    }

    // The caches of the apps lie in the folder `cache` of the run.
    [[nodiscard]] std::string_view getCacheDirectory(std::string_view identifier) override {
        const std::u8string path = (root / "cache" / std::string(identifier)).u8string();
        cacheDirectory.assign(path.begin(), path.end());
        return cacheDirectory;
    }

    void persist() override {
        ++persists;
    }

    [[nodiscard]] std::string_view getRefusal() noexcept override {
        return refusal;
    }

    // The folder of the run, which holds the folders of the apps and the folder `app-groups` of the app groups.
    [[nodiscard]] const std::filesystem::path& getFolder() const noexcept {
        return root;
    }

    [[nodiscard]] int getPersists() const noexcept {
        return persists.load();
    }

  private:
    std::filesystem::path root;
    std::string directory;
    std::string cacheDirectory;
    const std::string& refusal;
    std::atomic<int> persists = 0;
};

} // namespace haylen::platform::headless
