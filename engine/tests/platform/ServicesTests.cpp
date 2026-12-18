#include <gtest/gtest.h>

#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/platform/SystemClient.hpp"
#include "haylen/platform/SystemDisplaysClient.hpp"
#include "haylen/platform/UserDataClient.hpp"
#include "haylen/port/Services.hpp"
#include "platform/Services.hpp"
#include "support/MinimalServices.hpp"

namespace haylen::platform {

TEST(ServicesTest, RefusesAPlatformWithoutItsSystemTheFoldersOfItsUserDataOrItsDisplays) {
    for (const std::string_view service : {SystemClient::kName, UserDataClient::kName, SystemDisplaysClient::kName}) {
        port::Services services = test::MinimalServices::create();
        std::erase_if(services.provisions, [service](const port::Provision& provision) { return provision.service == service; });

        Services installed;
        EXPECT_THROW(installed.install(std::move(services)), std::invalid_argument) << service;
    }
}

TEST(ServicesTest, InstallsTheServicesOfAProcessOnce) {
    Services services;
    services.install(test::MinimalServices::create());

    EXPECT_THROW(services.install(test::MinimalServices::create()), std::invalid_argument);
}

} // namespace haylen::platform
