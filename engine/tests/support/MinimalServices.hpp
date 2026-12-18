#pragma once

#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/io/Package.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/port/Services.hpp"
#include "platform/SystemDisplaysService.hpp"
#include "platform/SystemService.hpp"
#include "platform/UserDataService.hpp"

namespace haylen::test {

// A platform with nothing but what every port must give: what it is, the folders of the user data of its apps and one screen.
class MinimalServices final : public port::PlatformService {
  public:
    void initialize() override {}

    void shutdown() noexcept override {}

    [[nodiscard]] std::shared_ptr<io::Package> openBundledPackage() override {
        throw std::runtime_error("The minimal platform ships no package.");
    }

    [[nodiscard]] static port::Services create() {
        const auto services = std::make_shared<MinimalServices>();
        const auto system = std::make_shared<platform::SystemService>("minimal", [] { return platform::SystemInfo{.os = platform::SystemInfo::Os::Port}; }, [] { return false; }, [] { return false; });
        const auto userData = std::make_shared<platform::UserDataService>([](std::string_view identifier) { return std::filesystem::path("data") / std::string(identifier); }, nullptr, nullptr);
        const auto displays = std::make_shared<platform::SystemDisplaysService>([] { return std::vector<platform::Display>{{.id = "screen", .bounds = kScreen, .workArea = kScreen, .scale = 1.0F, .primary = true}}; }, [] { return std::string("screen"); }, [] { return kScreen; });
        return {.platform = services, .provisions = {port::Provision::of(system), port::Provision::of(userData), port::Provision::of(displays)}};
    }

  private:
    static constexpr math::Rect kScreen{0.0F, 0.0F, 1920.0F, 1080.0F};
};

} // namespace haylen::test
