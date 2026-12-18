#include <gtest/gtest.h>

#include <filesystem>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/io/Package.hpp"
#include "haylen/platform/SystemClient.hpp"
#include "haylen/platform/SystemDisplaysClient.hpp"
#include "haylen/platform/UserDataClient.hpp"
#include "haylen/port/Services.hpp"
#include "platform/Services.hpp"
#include "platform/SystemDisplaysService.hpp"
#include "platform/SystemService.hpp"
#include "platform/UserDataService.hpp"

namespace haylen::platform {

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
        const auto system = std::make_shared<SystemService>("minimal", [] { return SystemInfo{.os = SystemInfo::Os::Port}; }, [] { return false; }, [] { return false; });
        const auto userData = std::make_shared<UserDataService>([](std::string_view identifier) { return std::filesystem::path("data") / std::string(identifier); }, nullptr, nullptr);
        const auto displays = std::make_shared<SystemDisplaysService>([] { return std::vector<Display>{{.id = "screen", .bounds = kScreen, .workArea = kScreen, .scale = 1.0F, .primary = true}}; }, [] { return std::string("screen"); }, [] { return kScreen; });
        return {.platform = services, .provisions = {port::Provision::of(system), port::Provision::of(userData), port::Provision::of(displays)}};
    }

    // The services belong to the process, so the tests that run in one process install them once.
    static void installOnce() {
        static std::once_flag installed;
        std::call_once(installed, &MinimalServices::install);
    }

    static void install() {
        Services::install(create());
    }

  private:
    static constexpr math::Rect kScreen{0.0F, 0.0F, 1920.0F, 1080.0F};
};

TEST(ServicesTest, RefusesAPlatformWithoutItsSystemTheFoldersOfItsUserDataOrItsDisplays) {
    for (const std::string_view service : {SystemClient::kName, UserDataClient::kName, SystemDisplaysClient::kName}) {
        port::Services services = MinimalServices::create();
        std::erase_if(services.provisions, [service](const port::Provision& provision) { return provision.service == service; });

        EXPECT_THROW(Services::install(std::move(services)), std::invalid_argument) << service;
    }
}

TEST(ServicesTest, InstallsTheServicesOfAProcessOnce) {
    MinimalServices::installOnce();

    EXPECT_EQ(Services::getNativeWindow().handle, nullptr);
    EXPECT_THROW(Services::install(MinimalServices::create()), std::invalid_argument);
}

// Each capability that the platform did not register answers the way its service describes, never as an empty implementation that seems to have worked.
TEST(ServicesTest, AnswersForEveryCapabilityThePlatformLacks) {
    MinimalServices::installOnce();

    EXPECT_FALSE(Services::hasDesktop());
    EXPECT_EQ(Services::getNativeWindow().handle, nullptr);
    EXPECT_EQ(Services::getSafeAreaInsets().top, 0.0F);
    EXPECT_EQ(Services::getOrientation(), Orientation::Landscape);
    EXPECT_EQ(Services::getStatusBarHeight(), 0.0F);
    EXPECT_FALSE(Services::getFold());
    std::vector<math::Rect> cutouts{{1.0F, 1.0F, 1.0F, 1.0F}};
    Services::getCutouts(cutouts);
    EXPECT_TRUE(cutouts.empty());
}

} // namespace haylen::platform
