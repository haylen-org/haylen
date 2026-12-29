#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/graphics/OutputTapClient.hpp"
#include "haylen/graphics/OutputTapProvider.hpp"
#include "haylen/graphics/OutputTapsClient.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/platform/Displays.hpp"
#include "haylen/platform/DisplaysClient.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/Outputs.hpp"
#include "runtime/headless/Device.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "support/TestApplication.hpp"

namespace haylen::platform {

// The displays that plugins provide through `haylen.platform.Displays`, such as the car display of CarPlay: the engine lists them with the displays of the system, the app opens outputs on them, and their input reaches the input of the engine with the id of the display.
class DisplaysTest : public ::testing::Test {
  protected:
    // A tap of a plugin that keeps the images of the outputs it heard.
    class RecordingTap final : public graphics::OutputTapProvider {
      public:
        void tap(const graphics::OutputTapClient::Image& image) override {
            heard.push_back(image);
        }

        std::vector<graphics::OutputTapClient::Image> heard;
    };

    // A plugin that reaches the displays through the contract, as a plugin of any language does.
    class Provider final : public core::Plugin {
      public:
        void define(core::PluginDefinition& definition) override {
            definition.setId("test.car");
            definition.setName("Car");
            definition.require(DisplaysClient::kName, object);
        }

        [[nodiscard]] DisplaysClient client() const noexcept {
            return DisplaysClient(object);
        }

      private:
        HaylenObject object{};
    };

    // A fixture whose app adds the provider at every start.
    class Fixture final : public test::EngineFixture {
      public:
        explicit Fixture(Provider*& provider) : EngineFixture({}, nullptr, {}, [&provider] { return std::make_unique<test::TestApplication>(nullptr, [&provider](core::PluginSet& set) { add(set, provider); }); }) {}

      private:
        static void add(core::PluginSet& set, Provider*& provider) {
            auto made = std::make_unique<Provider>();
            provider = made.get();
            set.add(std::move(made));
        }
    };

    // A car display of 800 by 480 points at twice the pixels, whose panels cover its left part.
    [[nodiscard]] static DisplaysClient::Description describe() {
        return {.id = "test.car.dash", .plugin = "test.car", .name = "Dash", .bounds = {0.0F, 0.0F, 800.0F, 480.0F}, .workArea = {300.0F, 0.0F, 500.0F, 480.0F}, .pixelDensity = 2.0F, .refreshRate = 60.0F, .appearance = DisplaysClient::Appearance::Dark, .surfaceKind = DisplaysClient::SurfaceKind::MetalLayer, .surface = 0x1000, .next = nullptr};
    }
};

TEST_F(DisplaysTest, ListsADisplayOfAPluginAndShowsAnOutputOnItsSurface) {
    Provider* provider = nullptr;
    Fixture fixture(provider);
    fixture.frames(1);
    ASSERT_NE(provider, nullptr);
    std::vector<std::string> heard;
    core::LifetimeSource owner;
    fixture.engine().getEvents().on<Displays::DisplayConnected>([&heard](const Displays::DisplayConnected& event, core::EventBus::Event&) { heard.push_back("connected " + std::string(event.display)); }, {.owner = owner.getLifetime()});
    fixture.engine().getEvents().on<Displays::DisplayChanged>([&heard](const Displays::DisplayChanged& event, core::EventBus::Event&) { heard.push_back("changed " + std::string(event.display)); }, {.owner = owner.getLifetime()});
    fixture.engine().getEvents().on<Outputs::OutputShown>([&heard](const Outputs::OutputShown& event, core::EventBus::Event&) { heard.push_back("shown " + std::to_string(event.width)); }, {.owner = owner.getLifetime()});
    fixture.engine().getEvents().on<Outputs::OutputHidden>([&heard](const Outputs::OutputHidden&, core::EventBus::Event&) { heard.emplace_back("hidden"); }, {.owner = owner.getLifetime()});
    fixture.engine().getEvents().on<Outputs::OutputClosed>([&heard](const Outputs::OutputClosed& event, core::EventBus::Event&) { heard.push_back("closed " + std::to_string(static_cast<int>(event.ending))); }, {.owner = owner.getLifetime()});

    // The display joins the list in the next frame, after the displays of the system, with its plugin, its appearance and the headroom of standard range, which its plugin does not know.
    const HaylenHandle dash = provider->client().add(describe(), test::Owners::make(fixture.engine()));
    EXPECT_EQ(fixture.engine().getDisplays().find("test.car.dash"), nullptr);
    fixture.frames(1);
    const Display* display = fixture.engine().getDisplays().find("test.car.dash");
    ASSERT_NE(display, nullptr);
    EXPECT_EQ(display->origin, Display::Origin::Plugin);
    EXPECT_EQ(display->plugin, "test.car");
    EXPECT_EQ(display->appearance, std::optional(Theme::Dark));
    EXPECT_EQ(display->headroom, 1.0F);
    EXPECT_EQ(fixture.engine().getDisplays().getAll().back().id, "test.car.dash");

    // An output on it shows in the next frame on the surface of the display, in its pixels, with its work area and its appearance.
    const std::shared_ptr<Output> output = fixture.engine().getOutputs().open("test.car.dash", {});
    EXPECT_TRUE(fixture.device().getOutputRequests().empty());
    fixture.frames(1);
    EXPECT_EQ(output->getState(), Output::State::Shown);
    EXPECT_EQ(output->getSurfaceSize(), (math::Vec2{1600.0F, 960.0F}));
    EXPECT_EQ(output->getWorkArea(), (math::Rect2D{300.0F, 0.0F, 500.0F, 480.0F}));
    EXPECT_EQ(output->getAppearance(), std::optional(Theme::Dark));
    ASSERT_EQ(fixture.device().getGpu().getAddedSurfaces().size(), 1U);
    EXPECT_EQ(fixture.device().getGpu().getAddedSurfaces().begin()->second.layer, reinterpret_cast<void*>(0x1000));

    // A change of the work area and the appearance reaches the output, a display in the background hides it, and a removed display ends it.
    DisplaysClient::Description lighter = describe();
    lighter.workArea = {0.0F, 0.0F, 800.0F, 380.0F};
    lighter.appearance = DisplaysClient::Appearance::Light;
    provider->client().update(dash, lighter);
    fixture.frames(1);
    EXPECT_EQ(output->getWorkArea(), (math::Rect2D{0.0F, 0.0F, 800.0F, 380.0F}));
    EXPECT_EQ(output->getAppearance(), std::optional(Theme::Light));
    provider->client().setPresence(dash, DisplaysClient::Presence::Background);
    fixture.frames(1);
    EXPECT_EQ(output->getState(), Output::State::Hidden);
    EXPECT_TRUE(fixture.device().getGpu().getAddedSurfaces().empty());
    provider->client().remove(dash);
    fixture.frames(1);
    EXPECT_EQ(output->getState(), Output::State::Closed);
    EXPECT_EQ(output->getEnding(), Output::Ending::Disconnected);
    EXPECT_TRUE(fixture.device().getClosedOutputs().empty());
    EXPECT_EQ(heard, (std::vector<std::string>{"connected test.car.dash", "shown 1600", "changed test.car.dash", "hidden", "closed 2"}));
}

// A plugin that stops ends its owners, so nothing of its display stays.
TEST_F(DisplaysTest, RemovesADisplayOnceItsOwnerEnds) {
    Provider* provider = nullptr;
    Fixture fixture(provider);
    fixture.frames(1);
    ASSERT_NE(provider, nullptr);
    const core::LifetimesClient lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    const HaylenHandle dash = provider->client().add(describe(), owner);
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getDisplays().find("test.car.dash"), nullptr);

    lifetimes.end(owner);
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getDisplays().find("test.car.dash"), nullptr);
    try {
        provider->client().remove(dash);
        FAIL() << "A display left twice.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_STALE);
    }
}

TEST_F(DisplaysTest, RefusesDisplaysAndInputThatItCannotTakeWithTheReason) {
    Provider* provider = nullptr;
    Fixture fixture(provider);
    fixture.frames(1);
    ASSERT_NE(provider, nullptr);
    DisplaysClient::Description foreign = describe();
    foreign.id = "other.dash";
    try {
        static_cast<void>(provider->client().add(foreign, test::Owners::make(fixture.engine())));
        FAIL() << "A display whose id does not start with its plugin was added.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
        EXPECT_STREQ(error.what(), "The display \"other.dash\" of the plugin \"test.car\" needs an id that starts with \"test.car.\".");
    }

    DisplaysClient::Description dim = describe();
    dim.headroom = 0.5F;
    try {
        static_cast<void>(provider->client().add(dim, test::Owners::make(fixture.engine())));
        FAIL() << "A display whose brightest light is below the white of standard content was added.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
        EXPECT_STREQ(error.what(), "The display \"test.car.dash\" needs a headroom of 1 or more, the brightest light that it shows as a multiple of the white of standard content, or 0 when the plugin does not know it.");
    }

    const HaylenHandle dash = provider->client().add(describe(), test::Owners::make(fixture.engine()));
    try {
        static_cast<void>(provider->client().add(describe(), test::Owners::make(fixture.engine())));
        FAIL() << "A display was added twice.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
        EXPECT_STREQ(error.what(), "The display \"test.car.dash\" exists already, so a plugin provides it once.");
    }

    try {
        provider->client().postInput(dash + 1, {.kind = DisplaysClient::InputKind::Scroll, .position = {}, .scroll = {}, .precise = true, .phase = DisplaysClient::ScrollPhase::None, .key = {}, .next = nullptr});
        FAIL() << "Input reached a display that no plugin provides.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_STALE);
    }

    try {
        provider->client().postInput(dash, {.kind = DisplaysClient::InputKind::KeyDown, .position = {}, .scroll = {}, .precise = false, .phase = DisplaysClient::ScrollPhase::None, .key = "knob", .next = nullptr});
        FAIL() << "A key without a name of the engine reached the input.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
        EXPECT_STREQ(error.what(), "The key \"knob\" is no key of the engine. Name a key as the scripts name it, such as \"up\" or \"enter\".");
    }
}

TEST_F(DisplaysTest, HandsTheInputOfADisplayToTheInputWithTheIdOfTheDisplay) {
    Provider* provider = nullptr;
    Fixture fixture(provider);
    fixture.frames(1);
    ASSERT_NE(provider, nullptr);
    const HaylenHandle dash = provider->client().add(describe(), test::Owners::make(fixture.engine()));
    fixture.frames(1);
    std::vector<std::string> heard;
    core::LifetimeSource owner;
    const core::Connection listening = fixture.engine().getService<input::Input>().on([&heard](const Event& event) { heard.push_back(std::string(core::EnumNames<Event::Type>::kNames[static_cast<std::size_t>(event.type)].first) + " " + event.display); }, owner.getLifetime());

    // A pan of the display adds up apart from the scroll of the window, and its keys join the keyboard of the app, such as the directions of a knob.
    provider->client().postInput(dash, {.kind = DisplaysClient::InputKind::Scroll, .position = {400.0F, 240.0F}, .scroll = {0.0F, 120.0F}, .precise = true, .phase = DisplaysClient::ScrollPhase::Changed, .key = {}, .next = nullptr});
    provider->client().postInput(dash, {.kind = DisplaysClient::InputKind::KeyDown, .position = {}, .scroll = {}, .precise = false, .phase = DisplaysClient::ScrollPhase::None, .key = "left", .next = nullptr});
    fixture.engine().frame(1.0 / 60.0);
    EXPECT_EQ(heard, (std::vector<std::string>{"mouseScroll test.car.dash", "keyDown test.car.dash"}));
    EXPECT_TRUE(fixture.engine().getService<input::Input>().isKeyDown(input::Key::Left));

    // The scroll of the frame adds up for the display alone until the frame ends.
    fixture.engine().handleEvent({.type = Event::Type::MouseScroll, .scroll = {0.0F, 80.0F}, .preciseScroll = true, .display = "test.car.dash"});
    EXPECT_EQ(fixture.engine().getService<input::Input>().getMouseScroll("test.car.dash"), (math::Vec2{0.0F, 2.0F}));
    EXPECT_EQ(fixture.engine().getService<input::Input>().getMouseScroll(), (math::Vec2{}));
}

// A window that the platform puts in the background leaves the app in the foreground while a display of a plugin shows it, such as a car display while the phone is locked.
TEST_F(DisplaysTest, KeepsTheAppInTheForegroundWhileADisplayOfAPluginShowsIt) {
    Provider* provider = nullptr;
    Fixture fixture(provider);
    fixture.frames(1);
    ASSERT_NE(provider, nullptr);
    const HaylenHandle dash = provider->client().add(describe(), test::Owners::make(fixture.engine()));
    fixture.frames(1);
    const std::shared_ptr<Output> output = fixture.engine().getOutputs().open("test.car.dash", {});
    fixture.frames(1);
    fixture.engine().handleEvent({.type = Event::Type::Suspended});
    EXPECT_EQ(fixture.engine().getAppState(), core::Engine::AppState::Inactive);

    // The frames draw the output of the display and leave the window in the background alone.
    fixture.engine().requestRedraw();
    fixture.frames(1);
    const std::vector<gpu::NullDevice::PassRecord>& passes = fixture.device().getGpu().getLastFrame().passes;
    EXPECT_TRUE(std::ranges::any_of(passes, [&output](const gpu::NullDevice::PassRecord& pass) { return pass.swapchain && pass.surface == output->getSurface(); }));
    EXPECT_FALSE(std::ranges::any_of(passes, [](const gpu::NullDevice::PassRecord& pass) { return pass.swapchain && pass.surface == 0; }));
    provider->client().setPresence(dash, DisplaysClient::Presence::Background);
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getAppState(), core::Engine::AppState::Background);
    provider->client().setPresence(dash, DisplaysClient::Presence::Foreground);
    fixture.engine().handleEvent({.type = Event::Type::Resumed});
    EXPECT_EQ(fixture.engine().getAppState(), core::Engine::AppState::Active);
}

// An engine that a hold keeps without a window, such as the one of an Android app whose activity ended while a car shows its map, draws the outputs of the displays of plugins and nothing of a window, lays out at the size of its design, and allocates nothing in a frame that repeats.
TEST_F(DisplaysTest, DrawsTheOutputsOfAnEngineWithoutAWindowAndAllocatesNothingInARepeatedFrame) {
    Provider* provider = nullptr;
    Fixture fixture(provider);
    fixture.frames(1);
    ASSERT_NE(provider, nullptr);
    std::vector<std::string> heard;
    core::LifetimeSource owner;
    fixture.engine().getEvents().on<core::Engine::WindowDetached>([&heard](const core::Engine::WindowDetached&, core::EventBus::Event&) { heard.emplace_back("detached"); }, {.owner = owner.getLifetime()});
    fixture.engine().getEvents().on<core::Engine::WindowAttached>([&heard](const core::Engine::WindowAttached&, core::EventBus::Event&) { heard.emplace_back("attached"); }, {.owner = owner.getLifetime()});

    // Without a window and without a display that shows the app, the app is in the background.
    fixture.engine().handleEvent({.type = Event::Type::WindowDetached});
    EXPECT_FALSE(fixture.engine().isWindowAttached());
    EXPECT_EQ(fixture.engine().getAppState(), core::Engine::AppState::Background);
    EXPECT_EQ(fixture.engine().getService<graphics::Viewport>().getFramebufferSize(), fixture.engine().getConfig().designSize);

    // A display of a plugin that shows the app keeps it in the foreground, and the frames draw its output alone.
    static_cast<void>(provider->client().add(describe(), test::Owners::make(fixture.engine())));
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getAppState(), core::Engine::AppState::Inactive);
    const std::shared_ptr<Output> output = fixture.engine().getOutputs().open("test.car.dash", {});
    fixture.frames(2);
    ASSERT_EQ(output->getState(), Output::State::Shown);
    // clang-format off
    const auto drawsOutputAlone = [&fixture, &output] {
        const std::vector<gpu::NullDevice::PassRecord>& passes = fixture.device().getGpu().getLastFrame().passes;
        const bool drewOutput = std::ranges::any_of(passes, [&output](const gpu::NullDevice::PassRecord& pass) { return pass.swapchain && pass.surface == output->getSurface(); });
        const bool drewWindow = std::ranges::any_of(passes, [](const gpu::NullDevice::PassRecord& pass) { return pass.swapchain && pass.surface == 0; });
        return drewOutput && !drewWindow;
    };
    // clang-format on
    EXPECT_TRUE(drawsOutputAlone());

    const test::AllocationTracker tracker;
    for (int frame = 0; frame < 30; ++frame) {
        fixture.engine().requestRedraw();
        fixture.engine().frame(1.0 / 60.0);
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_TRUE(drawsOutputAlone());

    // The window that comes back draws again and brings the app to the foreground.
    fixture.engine().handleEvent({.type = Event::Type::WindowAttached});
    EXPECT_TRUE(fixture.engine().isWindowAttached());
    EXPECT_EQ(fixture.engine().getAppState(), core::Engine::AppState::Active);
    fixture.frames(1);
    const std::vector<gpu::NullDevice::PassRecord>& passes = fixture.device().getGpu().getLastFrame().passes;
    EXPECT_TRUE(std::ranges::any_of(passes, [](const gpu::NullDevice::PassRecord& pass) { return pass.swapchain && pass.surface == 0; }));
    EXPECT_EQ(heard, (std::vector<std::string>{"detached", "attached"}));
}

// A tap of a plugin hears the image of every output in every frame with the surface that shows it, until the plugin removes it.
TEST_F(DisplaysTest, HandsTheImageOfEveryOutputToTheTapsOfPlugins) {
    Provider* provider = nullptr;
    Fixture fixture(provider);
    fixture.frames(1);
    ASSERT_NE(provider, nullptr);
    static_cast<void>(provider->client().add(describe(), test::Owners::make(fixture.engine())));
    fixture.frames(1);
    const std::shared_ptr<Output> output = fixture.engine().getOutputs().open("test.car.dash", {});
    fixture.frames(2);
    ASSERT_EQ(output->getState(), Output::State::Shown);

    RecordingTap tap;
    const graphics::OutputTapsClient taps = fixture.engine().getClient<graphics::OutputTapsClient>();
    const HaylenHandle added = taps.add(tap.getClient(), test::Owners::make(fixture.engine()));
    fixture.frames(2);
    ASSERT_EQ(tap.heard.size(), 2U);
    EXPECT_EQ(tap.heard.back().surface, output->getSurface());
    EXPECT_NE(tap.heard.back().image, 0U);
    EXPECT_GT(tap.heard.back().size.x, 0.0F);

    taps.remove(added);
    fixture.frames(1);
    EXPECT_EQ(tap.heard.size(), 2U);
    EXPECT_THROW(taps.remove(added), core::ContractError);
}

} // namespace haylen::platform
