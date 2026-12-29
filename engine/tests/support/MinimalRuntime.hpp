#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/io/Package.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/port/Provision.hpp"
#include "platform/SystemDisplaysService.hpp"
#include "platform/SystemService.hpp"
#include "runtime/Process.hpp"
#include "runtime/RuntimePlugin.hpp"
#include "runtime/UserDataService.hpp"

namespace haylen::test {

// A platform with nothing but what every port must give: what it is, the folders of the user data of its apps and one screen.
class MinimalRuntime final {
  public:
    // Adds what the test gives the plugin of the runtime besides the services, such as its observers of the system.
    using Configure = std::function<void(platform::RuntimePlugin& runtime)>;

    // The runtime of the platform, which leaves out the service that the name gives, if any, runs the work of the phases that it names and lets the test configure its plugin.
    [[nodiscard]] static platform::Process::Runtime get(std::string_view missing = {}, platform::RuntimePlugin::Phases phases = {}, Configure configure = {}) {
        // clang-format off
        return {.name = "tests", .provide = [missing, phases, configure](platform::RuntimePlugin& runtime) {
            provide(runtime, missing, phases);
            if (configure) {
                configure(runtime);
            }
        }, .openBundledPackage = &MinimalRuntime::openBundledPackage};
        // clang-format on
    }

  private:
    static constexpr math::Rect2D kScreen{0.0F, 0.0F, 1920.0F, 1080.0F};

    static void provide(platform::RuntimePlugin& runtime, std::string_view missing, const platform::RuntimePlugin::Phases& phases) {
        const auto system = std::make_shared<platform::SystemService>("minimal", [] { return platform::SystemInfo{.os = platform::SystemInfo::Os::Port}; }, [] { return false; }, [] { return false; }, [] { return false; });
        const auto userData = std::make_shared<platform::UserDataService>(platform::UserDataService::Functions{.directory = [](std::string_view identifier) { return std::filesystem::path("data") / std::string(identifier); }});
        const auto displays = std::make_shared<platform::SystemDisplaysService>([] { return std::vector<platform::Display>{{.id = "screen", .bounds = kScreen, .workArea = kScreen, .pixelDensity = 1.0F, .primary = true}}; }, [] { return std::string("screen"); }, [] { return kScreen; });
        std::vector<port::Provision> provisions{port::Provision::of(system), port::Provision::of(userData), port::Provision::of(displays)};
        for (port::Provision& provision : provisions) {
            if (provision.service != missing) {
                runtime.provide(std::move(provision));
            }
        }

        runtime.setPhases(phases);
    }

    static std::shared_ptr<io::Package> openBundledPackage() {
        throw std::runtime_error("The minimal platform ships no package.");
    }
};

} // namespace haylen::test
