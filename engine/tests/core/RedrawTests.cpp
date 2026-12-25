#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <memory>
#include <string>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Window.hpp"
#include "runtime/headless/Device.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::core {

class RedrawTest : public ::testing::Test {
  protected:
    // Asks for frames while the test says so, like a plugin whose picture moves by itself.
    class AnimatingPlugin final : public Plugin {
      public:
        void define(PluginDefinition& definition) override {
            definition.setId("test.animating");
            definition.setName("Animating");
            definition.hook<&AnimatingPlugin::requestFrames>(Stages::kPlatform);
        }
        void requestFrames(Engine& engine, const Plugin::StageContext&) {
            if (animating) {
                engine.getFrames().requestFrame(getLifetime());
            }
        }

        bool animating = false;
    };

    // Events of the test that a listener hears and that nothing hears.
    struct Changed {
        static void describe(TypeBuilder<Changed>& type) {
            type.name("TestChanged").category(TypeDescriptor::Category::Event);
        }
    };
    struct Unheard {
        static void describe(TypeBuilder<Unheard>& type) {
            type.name("TestUnheard").category(TypeDescriptor::Category::Event);
        }
    };

    static constexpr std::uint64_t kSettle = Engine::kSettleFrames;
    static constexpr std::string_view kOnChange = R"({"name": "Test App", "identifier": "com.haylen.app.tests", "window": {"redraw": "onChange"}})";

    // A fixture of an app that redraws on change, which drew its first complete frames and the settle after them, with the application that the test gives.
    [[nodiscard]] static std::unique_ptr<test::EngineFixture> makeIdle(std::unique_ptr<Application> application = nullptr) {
        auto fixture = std::make_unique<test::EngineFixture>(std::map<std::string, std::string>{{"haylen.json", std::string(kOnChange)}}, std::move(application));
        fixture->frames(10);
        return fixture;
    }

    [[nodiscard]] static std::uint64_t committed(test::EngineFixture& fixture) {
        return fixture.device().getGpu().getCommittedFrames();
    }

    // Runs frames and returns how many of them the device committed.
    [[nodiscard]] static std::uint64_t drawn(test::EngineFixture& fixture, int frames, double seconds = 1.0 / 60.0) {
        const std::uint64_t before = committed(fixture);
        fixture.frames(frames, seconds);
        return committed(fixture) - before;
    }
};

TEST_F(RedrawTest, DrawsEveryFrameByDefault) {
    test::EngineFixture fixture;
    fixture.frames(10);
    EXPECT_EQ(fixture.engine().getRedraw(), platform::Window::Redraw::Always);
    EXPECT_EQ(drawn(fixture, 30), 30U);
}

TEST_F(RedrawTest, PluginThatAnimatesKeepsDrawing) {
    auto made = std::make_unique<AnimatingPlugin>();
    AnimatingPlugin& plugin = *made;
    const std::unique_ptr<test::EngineFixture> fixture = makeIdle(std::make_unique<test::TestApplication>(nullptr, [&made](PluginSet& set) { set.add(std::move(made)); }));
    plugin.animating = true;
    EXPECT_EQ(drawn(*fixture, 20), 20U);

    plugin.animating = false;
    EXPECT_EQ(drawn(*fixture, 20), kSettle);
}

TEST_F(RedrawTest, ListenerOfTheEventBusDrawsTheNextFrame) {
    const std::unique_ptr<test::EngineFixture> fixture = makeIdle();
    fixture->engine().getTypes().add<Changed>();
    fixture->engine().getTypes().add<Unheard>();
    const Connection listener = fixture->engine().getEvents().on<Changed>([](const Changed&, EventBus::Event&) {});
    fixture->engine().getEvents().emit(Changed{});
    EXPECT_EQ(drawn(*fixture, 10), 1U + kSettle);

    fixture->engine().getEvents().emit(Unheard{});
    EXPECT_EQ(drawn(*fixture, 10), 0U);
}

} // namespace haylen::core
