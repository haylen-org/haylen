#include <gtest/gtest.h>

#include <array>
#include <functional>
#include <limits>
#include <optional>
#include <stdexcept>
#include <thread>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/input/ControlKind.hpp"
#include "haylen/input/DeviceProvider.hpp"
#include "haylen/input/DevicesClient.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/math/Vec4.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::input {

// The devices that plugins add through `haylen.input.Devices`, such as a wheel: the app reads their controls by the paths of the input once the next stage `haylen.stage.input` ran, whatever thread their plugin writes from, rumbles them and stops reading them once they leave.
class InputDevicesTest : public ::testing::Test {
  protected:
    // A wheel that records the rumbles that reach it.
    class Wheel final : public DeviceProvider {
      public:
        struct Rumble {
            float low = 0.0F;
            float high = 0.0F;
            float seconds = 0.0F;
        };

        void rumble(float low, float high, float seconds) override {
            rumbles.push_back({.low = low, .high = high, .seconds = seconds});
        }

        std::vector<Rumble> rumbles;
    };

    static constexpr std::uint32_t kSteer = 0;
    static constexpr std::uint32_t kHorn = 1;
    static constexpr std::uint32_t kShifter = 2;

    void SetUp() override {
        engine = &fixture.engine();
        devices = DevicesClient(engine->findObject(core::Names::intern(DevicesClient::kName)));
        lifetimes = core::LifetimesClient(engine->findObject(core::Names::intern(core::LifetimesClient::kName)));
        owner = lifetimes.create({.parent = 0, .next = nullptr});
    }

    void TearDown() override {
        lifetimes.end(owner);
    }

    [[nodiscard]] HaylenHandle addWheel(std::string_view layout = "wheel") {
        const std::array<HaylenInputDevicesControl, 3> controls{
            DevicesClient::Control::toC({.name = "steer", .kind = ControlKind::Axis}),
            DevicesClient::Control::toC({.name = "horn", .kind = ControlKind::Button}),
            DevicesClient::Control::toC({.name = "shifter", .kind = ControlKind::Vector2}),
        };
        return devices.add(wheel.getClient(), {.layout = layout, .name = "Test Wheel", .controls = controls}, owner);
    }

    [[nodiscard]] static HaylenInputDevicesValue valueOf(std::uint32_t control, math::Vec4 value) noexcept {
        return DevicesClient::Value::toC({.control = control, .value = value});
    }

    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    [[nodiscard]] const Input& input() const {
        return engine->getService<Input>();
    }

    // The app redraws on change, so a device that holds a value asks for the frames itself.
    test::EngineFixture fixture{{{"haylen.json", R"({"name": "Devices", "identifier": "com.haylen.app.tests", "window": {"redraw": "onChange"}})"}}};
    core::Engine* engine = nullptr;
    DevicesClient devices;
    core::LifetimesClient lifetimes;
    HaylenOwner owner = 0;
    Wheel wheel;
};

// A plugin that writes from a thread of its own reaches the app in the next stage, and a button presses once, holds and lets go.
TEST_F(InputDevicesTest, ReadsTheControlsThatAPluginWritesFromItsOwnThread) {
    const HaylenHandle id = addWheel();
    // clang-format off
    std::thread plugin([this, id] {
        const std::array<HaylenInputDevicesValue, 3> values{valueOf(kSteer, {-0.5F, 0.0F, 0.0F, 0.0F}), valueOf(kHorn, {1.0F, 0.0F, 0.0F, 0.0F}), valueOf(kShifter, {0.0F, 1.0F, 0.0F, 0.0F})};
        devices.write(id, values);
    });
    // clang-format on
    plugin.join();
    EXPECT_FALSE(input().findControl("<wheel>/steer"));

    fixture.frames(1);
    const DeviceState* state = input().findDevice(id);
    ASSERT_NE(state, nullptr);
    EXPECT_EQ(state->name, "Test Wheel");
    const std::optional<Input::ControlValue> steer = input().findControl("<wheel>/steer");
    ASSERT_TRUE(steer);
    EXPECT_EQ(steer->kind, ControlKind::Axis);
    EXPECT_FLOAT_EQ(steer->value.x, -0.5F);
    EXPECT_EQ(input().findControl("<wheel>/shifter")->value, (math::Vec4{0.0F, 1.0F, 0.0F, 0.0F}));
    EXPECT_FALSE(input().findControl("<wheel>/clutch"));
    EXPECT_FALSE(input().findControl("<pedals>/brake"));
    EXPECT_TRUE(input().isControlPressed("<wheel>/horn"));
    EXPECT_TRUE(input().isControlDown("<wheel>/horn"));

    fixture.frames(1);
    EXPECT_FALSE(input().isControlPressed("<wheel>/horn"));
    EXPECT_TRUE(input().isControlDown("<wheel>/horn"));
    EXPECT_TRUE(engine->isDrawing());

    const std::array<HaylenInputDevicesValue, 3> rest{valueOf(kSteer, {}), valueOf(kHorn, {}), valueOf(kShifter, {})};
    devices.write(id, rest);
    fixture.frames(1);
    EXPECT_TRUE(input().isControlReleased("<wheel>/horn"));
    EXPECT_FALSE(input().isControlDown("<wheel>/horn"));

    fixture.frames(core::Engine::kSettleFrames + 2);
    EXPECT_FALSE(engine->isDrawing());
}

// Two devices of one layout hold a control together: the value farthest from 0 wins, and either one holds a button down.
TEST_F(InputDevicesTest, ReadsEveryDeviceOfALayoutAsOne) {
    const HaylenHandle first = addWheel();
    const HaylenHandle second = addWheel();
    const std::array<HaylenInputDevicesValue, 1> left{valueOf(kSteer, {-0.25F, 0.0F, 0.0F, 0.0F})};
    const std::array<HaylenInputDevicesValue, 2> right{valueOf(kSteer, {0.75F, 0.0F, 0.0F, 0.0F}), valueOf(kHorn, {1.0F, 0.0F, 0.0F, 0.0F})};
    devices.write(first, left);
    devices.write(second, right);
    fixture.frames(1);

    EXPECT_EQ(input().getDevices().size(), 2U);
    EXPECT_FLOAT_EQ(input().findControl("<wheel>/steer")->value.x, 0.75F);
    EXPECT_TRUE(input().isControlDown("<wheel>/horn"));
}

// The app runs the motors of a device through the registry, which hands them to the plugin of the device and refuses a rumble out of range.
TEST_F(InputDevicesTest, RumblesTheDeviceThatTheAppNames) {
    const HaylenHandle id = addWheel();
    devices.rumble(id, 0.25F, 1.0F, 0.5F);
    ASSERT_EQ(wheel.rumbles.size(), 1U);
    EXPECT_FLOAT_EQ(wheel.rumbles[0].low, 0.25F);
    EXPECT_FLOAT_EQ(wheel.rumbles[0].high, 1.0F);
    EXPECT_FLOAT_EQ(wheel.rumbles[0].seconds, 0.5F);

    EXPECT_EQ(resultOf([&] { devices.rumble(id, 1.5F, 0.0F, 0.5F); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { devices.rumble(id, 0.5F, 0.5F, 0.0F); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(wheel.rumbles.size(), 1U);
}

// A device leaves the app in the next stage once its plugin removes it or its owner ends, and every later call with its handle fails as stale.
TEST_F(InputDevicesTest, LetsGoOfADeviceThatLeft) {
    const HaylenHandle removed = addWheel();
    const HaylenHandle owned = addWheel("pedals");
    fixture.frames(1);
    ASSERT_EQ(input().getDevices().size(), 2U);

    devices.remove(removed);
    lifetimes.end(owner);
    owner = lifetimes.create({.parent = 0, .next = nullptr});
    fixture.frames(1);
    EXPECT_TRUE(input().getDevices().empty());

    const std::array<HaylenInputDevicesValue, 1> values{valueOf(kHorn, {1.0F, 0.0F, 0.0F, 0.0F})};
    for (const HaylenHandle id : {removed, owned}) {
        EXPECT_EQ(resultOf([&] { devices.write(id, values); }), HAYLEN_RESULT_STALE);
        EXPECT_EQ(resultOf([&] { devices.rumble(id, 0.5F, 0.5F, 0.5F); }), HAYLEN_RESULT_STALE);
        EXPECT_EQ(resultOf([&] { devices.remove(id); }), HAYLEN_RESULT_STALE);
    }
}

// A device names its layout and its controls as the paths of the input write them, and its plugin writes finite values of the controls it has.
TEST_F(InputDevicesTest, RefusesWhatThePathsCannotName) {
    const std::array<HaylenInputDevicesControl, 2> twice{DevicesClient::Control::toC({.name = "horn", .kind = ControlKind::Button}), DevicesClient::Control::toC({.name = "horn", .kind = ControlKind::Axis})};
    const std::array<HaylenInputDevicesControl, 1> unnamed{DevicesClient::Control::toC({.name = "Horn", .kind = ControlKind::Button})};
    EXPECT_EQ(resultOf([&] { static_cast<void>(addWheel("Wheel")); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(devices.add(wheel.getClient(), {.layout = "wheel", .name = "Test Wheel", .controls = {}}, owner)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(devices.add(wheel.getClient(), {.layout = "wheel", .name = "Test Wheel", .controls = twice}, owner)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(devices.add(wheel.getClient(), {.layout = "wheel", .name = "Test Wheel", .controls = unnamed}, owner)); }), HAYLEN_RESULT_INVALID);

    const HaylenHandle id = addWheel();
    const std::array<HaylenInputDevicesValue, 1> missing{valueOf(3, {1.0F, 0.0F, 0.0F, 0.0F})};
    const std::array<HaylenInputDevicesValue, 1> endless{valueOf(kSteer, {std::numeric_limits<float>::infinity(), 0.0F, 0.0F, 0.0F})};
    EXPECT_EQ(resultOf([&] { devices.write(id, missing); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { devices.write(id, endless); }), HAYLEN_RESULT_INVALID);

    EXPECT_THROW(static_cast<void>(input().findControl("wheel/steer")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(input().findControl("<wheel>/")), std::invalid_argument);
}

} // namespace haylen::input
