#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "gpu/Devices.hpp"
#include "haylen/core/LifetimeSource.hpp"

namespace haylen::gpu {

class DevicesTest : public ::testing::Test {
  protected:
    // A provider of checking devices, which counts the devices it made and is never ready to prepare.
    class Checking final : public Devices::Provider {
      public:
        explicit Checking(int& count) noexcept : created(count) {}

        [[nodiscard]] bool prepare(const DeviceOptions&) override {
            return false;
        }

        [[nodiscard]] std::unique_ptr<Device> create(const std::optional<Surface>&, const DeviceOptions&) override {
            ++created;
            return Devices::createChecking(Device::Api::Port, Device::Language::Port);
        }

      private:
        int& created;
    };

    [[nodiscard]] static bool isListed(Device::Api api) {
        const std::vector<Device::Api> apis = Devices::getApis();
        return std::ranges::find(apis, api) != apis.end();
    }
};

// The order tries the preferred APIs of the build first, once each, then every other API of the build in the default order, and leaves out what the build lacks.
TEST_F(DevicesTest, OrdersThePreferredApisFirst) {
    const std::vector<Device::Api> compiled = Devices::getApis();
    EXPECT_EQ(Devices::order({}), compiled);

    std::vector<Device::Api> preferred(compiled.rbegin(), compiled.rend());
    preferred.push_back(Device::Api::None);
    if (!compiled.empty()) {
        preferred.push_back(compiled.back());
    }

    const std::vector<Device::Api> ordered = Devices::order(preferred);
    EXPECT_EQ(ordered, std::vector<Device::Api>(compiled.rbegin(), compiled.rend()));
}

// Only OpenGL, OpenGL ES and WebGL2 draw through a context that the platform creates with the window.
TEST_F(DevicesTest, TellsTheApisThatDrawThroughAGlContext) {
    for (const auto& [name, api] : core::EnumNames<Device::Api>::kNames) {
        const bool gl = api == Device::Api::OpenGl || api == Device::Api::OpenGlEs || api == Device::Api::WebGl2;
        EXPECT_EQ(Devices::usesGlContext(api), gl) << name;
    }
}

// The names of the APIs go both ways, and the name that means none names no API to create.
TEST_F(DevicesTest, ReadsAndWritesTheNamesOfTheApis) {
    for (const auto& [name, api] : core::EnumNames<Device::Api>::kNames) {
        EXPECT_EQ(Devices::getApiName(api), name);
        EXPECT_EQ(Devices::findApi(name), api == Device::Api::None ? std::nullopt : std::optional<Device::Api>(api)) << name;
    }

    EXPECT_FALSE(Devices::findApi("Vulkan").has_value());
}

// Only WebGPU waits for the browser before its device can be made, and every other API is ready at once.
TEST_F(DevicesTest, PreparesTheApisThatStartAtOnce) {
    for (const auto& [name, api] : core::EnumNames<Device::Api>::kNames) {
        if (api != Device::Api::WebGpu) {
            EXPECT_TRUE(Devices::prepare(api, {})) << name;
        }
    }
}

// An API that the build did not compile fails with a sentence that names it, so the platform tries the next one.
TEST_F(DevicesTest, RefusesApisTheBuildDidNotCompile) {
    for (const auto& [name, api] : core::EnumNames<Device::Api>::kNames) {
        if (isListed(api)) {
            continue;
        }

        try {
            (void)Devices::create(api, std::nullopt, {});
            ADD_FAILURE() << "Devices made a device of \"" << name << "\".";
        } catch (const std::runtime_error& error) {
            EXPECT_EQ(std::string(error.what()), "This build has no device of the graphics API \"" + std::string(name) + "\". Add it to \"HAYLEN_GRAPHICS_APIS\" when the engine is built.");
        }
    }
}

// The checking device reports the API and runs the shader language it is given, whatever the build compiled.
TEST_F(DevicesTest, MakesTheCheckingDeviceOfAnyApi) {
    const std::unique_ptr<Device> device = Devices::createChecking(Device::Api::Port, Device::Language::Port);
    ASSERT_NE(device, nullptr);
    EXPECT_EQ(device->getApi(), Device::Api::Port);
    EXPECT_EQ(device->getLanguage(), Device::Language::Port);
}

// A provider makes the devices of its API while its owner lasts, joins the APIs in the default order, refuses a second provider of the API, and gives the API back once its owner ends.
TEST_F(DevicesTest, MakesTheDevicesOfAnAddedApiWhileItsOwnerLasts) {
    const bool compiled = isListed(Device::Api::Port);
    int created = 0;
    core::LifetimeSource owner;
    Devices::add(Device::Api::Port, std::make_unique<Checking>(created), owner.getLifetime());

    EXPECT_EQ(Devices::getApis().front(), Device::Api::Port);
    EXPECT_EQ(Devices::order({}).front(), Device::Api::Port);
    EXPECT_FALSE(Devices::prepare(Device::Api::Port, {}));
    const std::unique_ptr<Device> device = Devices::create(Device::Api::Port, std::nullopt, {});
    ASSERT_NE(device, nullptr);
    EXPECT_EQ(device->getApi(), Device::Api::Port);
    EXPECT_EQ(created, 1);
    EXPECT_THROW(Devices::add(Device::Api::Port, std::make_unique<Checking>(created), owner.getLifetime()), std::runtime_error);

    owner.end();
    EXPECT_EQ(isListed(Device::Api::Port), compiled);
}

// The API of none names no device, so no provider takes it.
TEST_F(DevicesTest, RefusesAProviderOfNoApi) {
    int created = 0;
    core::LifetimeSource owner;
    try {
        Devices::add(Device::Api::None, std::make_unique<Checking>(created), owner.getLifetime());
        ADD_FAILURE() << "A provider of no API was taken.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), "The graphics API \"none\" names no device, so no provider can make its devices.");
    }
}

} // namespace haylen::gpu
