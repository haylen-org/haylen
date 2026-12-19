#pragma once

#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/io/Package.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/port/Provision.hpp"
#include "platform/Process.hpp"
#include "platform/RuntimePlugin.hpp"
#include "platform/SystemDisplaysService.hpp"
#include "platform/SystemService.hpp"
#include "platform/UserDataService.hpp"

namespace haylen::test {

// A platform with nothing but what every port must give: what it is, the folders of the user data of its apps and one screen.
class MinimalRuntime final {
  public:
    // The runtime of the platform, which leaves out the service that the name gives, if any, and follows the system as the following says.
    [[nodiscard]] static platform::Process::Runtime get(std::string_view missing = {}, platform::RuntimePlugin::Following following = {}) {
        // clang-format off
        return {.name = "tests", .provide = [missing, following](platform::RuntimePlugin& runtime) { provide(runtime, missing, following); }, .openBundledPackage = &MinimalRuntime::openBundledPackage};
        // clang-format on
    }

  private:
    static constexpr math::Rect kScreen{0.0F, 0.0F, 1920.0F, 1080.0F};

    static void provide(platform::RuntimePlugin& runtime, std::string_view missing, const platform::RuntimePlugin::Following& following) {
        const auto system = std::make_shared<platform::SystemService>("minimal", [] { return platform::SystemInfo{.os = platform::SystemInfo::Os::Port}; }, [] { return false; }, [] { return false; });
        const auto userData = std::make_shared<platform::UserDataService>([](std::string_view identifier) { return std::filesystem::path("data") / std::string(identifier); }, nullptr, nullptr);
        const auto displays = std::make_shared<platform::SystemDisplaysService>([] { return std::vector<platform::Display>{{.id = "screen", .bounds = kScreen, .workArea = kScreen, .scale = 1.0F, .primary = true}}; }, [] { return std::string("screen"); }, [] { return kScreen; });
        std::vector<port::Provision> provisions{port::Provision::of(system), port::Provision::of(userData), port::Provision::of(displays)};
        for (port::Provision& provision : provisions) {
            if (provision.service != missing) {
                runtime.provide(std::move(provision));
            }
        }

        runtime.setFollowing(following);
    }

    static std::shared_ptr<io::Package> openBundledPackage() {
        throw std::runtime_error("The minimal platform ships no package.");
    }
};

} // namespace haylen::test
