#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Emitter.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/audio/Spatialization.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/debug/ConsoleClient.hpp"
#include "haylen/debug/ConsoleCommandProvider.hpp"
#include "haylen/debug/ConsoleCommandsClient.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/DrawerProvider.hpp"
#include "haylen/debug/DrawingDestination.hpp"
#include "haylen/debug/DrawingsClient.hpp"
#include "haylen/debug/Inspector.hpp"
#include "haylen/debug/InspectorClient.hpp"
#include "haylen/debug/InspectorRootProvider.hpp"
#include "haylen/debug/InspectorRootsClient.hpp"
#include "haylen/debug/Monitor.hpp"
#include "haylen/debug/MonitorProvider.hpp"
#include "haylen/debug/MonitorsClient.hpp"
#include "haylen/debug/TypeInspector.hpp"
#include "haylen/debug/WindowProvider.hpp"
#include "haylen/debug/WindowsClient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/test/FakeDebugDebugDraw.hpp"
#include "haylen/ui/Gui.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"

namespace haylen::debug {

// Plugins of every language reach the debug tools through the services of the contract.
class DebugServicesTest : public ::testing::Test {
  protected:
    // The drawer of a plugin, which keeps the kinds of the canvases it drew into.
    class Recorder final : public DrawerProvider {
      public:
        void draw(DebugDrawClient target) override {
            destinations.push_back(target.getDestination());
            target.drawLine({0.0F, 0.0F, 0.0F}, {4.0F, 4.0F, 0.0F}, target.getUnitSize(), math::Color::white());
        }

        std::vector<DrawingDestination> destinations;
    };

    // The monitor of a plugin, which answers the value it holds.
    class Counter final : public MonitorProvider {
      public:
        [[nodiscard]] double sample() override {
            return value;
        }

        double value = 0.0;
    };

    // The console command of a plugin, which keeps the arguments it ran with.
    class Command final : public ConsoleCommandProvider {
      public:
        [[nodiscard]] std::string_view run(std::string_view arguments) override {
            received = arguments;
            output = "Spawned " + received + ".";
            return output;
        }

        std::string received;
        std::string output;
    };

    // The root of the inspector of a plugin, with one value that it lists and edits.
    class Values final : public InspectorRootProvider {
      public:
        [[nodiscard]] std::string_view summarize() override {
            return "1 value";
        }
        [[nodiscard]] std::string_view list(std::string_view path) override {
            if (!path.empty()) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The root \"tiny\" holds nothing at \"" + std::string(path) + "\".");
            }

            listed = R"([{"key": "speed", "type": "number", "value": ")" + speed + R"(", "editable": true, "expandable": false, "min": 0, "max": 10, "step": 0.5, "unit": "m/s"}])";
            return listed;
        }
        void set(std::string_view path, std::string_view value) override {
            if (path != "speed") {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The root \"tiny\" edits only \"speed\".");
            }

            speed = value;
        }
        void highlight(std::string_view path) noexcept override {
            highlighted = path;
        }

        std::string highlighted;
        std::string speed = "2";
        std::string listed;
    };

    // The window of a plugin, whose body shows a count that grows with its revision, and which keeps the events of its nodes.
    class Panel final : public WindowProvider {
      public:
        [[nodiscard]] std::string_view getTitle() noexcept override {
            return "Routes";
        }
        [[nodiscard]] bool isShown() noexcept override {
            return shown;
        }
        [[nodiscard]] std::uint64_t getRevision() noexcept override {
            return revision;
        }
        [[nodiscard]] std::string_view getBody() override {
            body = R"([{"kind": "label", "id": "count", "text": "Routes )" + std::to_string(revision) + R"("}])";
            return body;
        }
        void hear(std::string_view node, std::string_view event) override {
            heard.push_back(std::string(node) + ":" + std::string(event));
        }
        void close() noexcept override {
            shown = false;
        }

        bool shown = true;
        std::uint64_t revision = 1;
        std::string body;
        std::vector<std::string> heard;
    };

    // The value that the monitor of the name showed in the last frame, or nothing for a monitor that is gone.
    [[nodiscard]] std::optional<double> readMonitor(std::string_view name) {
        std::vector<std::shared_ptr<Monitor>> registered;
        fixture.engine().getService<DebugPlugin>().readMonitors(registered);
        for (const std::shared_ptr<Monitor>& monitor : registered) {
            if (monitor->getName() == name) {
                return monitor->getValue();
            }
        }

        return std::nullopt;
    }

    // Draws a circle in a world canvas and another in a screen canvas.
    void drawFrame() {
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([](core::Engine& engine) {
            graphics2d::Renderer2D& renderer = engine.getService<graphics2d::Renderer2D>();
            const graphics2d::Camera2D camera;
            renderer.beginWorld(camera);
            renderer.drawCircle({10.0F, 10.0F}, 4.0F, math::Color::white());
            renderer.beginScreen();
            renderer.drawCircle({40.0F, 40.0F}, 4.0F, math::Color::white());
        }));
        // clang-format on
        fixture.frames(1);
    }

    test::EngineFixture fixture;
};

// A drawer draws into every canvas while its drawing is on, and leaves with its owner.
TEST_F(DebugServicesTest, DrawsTheDrawerOfAPluginWhileItsDrawingIsOnUntilItsOwnerEnds) {
    fixture.frames(1);
    const auto lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const auto drawings = fixture.engine().getClient<DrawingsClient>();
    const HaylenOwner owner = lifetimes.create({});
    Recorder recorder;
    const HaylenHandle drawer = drawings.add("routes", recorder.getClient(), owner);

    drawFrame();
    EXPECT_TRUE(recorder.destinations.empty());

    drawings.enable("routes");
    EXPECT_TRUE(drawings.isEnabled("routes"));
    drawFrame();
    EXPECT_EQ(std::set(recorder.destinations.begin(), recorder.destinations.end()), (std::set{DrawingDestination::World, DrawingDestination::Screen}));

    // The toggle turns every drawing off while any is on, and then every drawing with a drawer, such as the one that the 2D physics adds through the registry.
    drawings.toggle();
    EXPECT_FALSE(drawings.isEnabled("routes"));
    drawings.toggle();
    EXPECT_TRUE(drawings.isEnabled("physics2d"));
    drawings.disable("physics2d");
    EXPECT_FALSE(drawings.isEnabled("physics2d"));

    lifetimes.end(owner);
    recorder.destinations.clear();
    drawFrame();
    EXPECT_TRUE(recorder.destinations.empty());
    EXPECT_THROW(drawings.remove(drawer), core::ContractError);
}

TEST_F(DebugServicesTest, RefusesADrawerWithoutTheNameOfItsDrawing) {
    fixture.frames(1);
    const auto drawings = fixture.engine().getClient<DrawingsClient>();
    Recorder recorder;
    try {
        drawings.add("", recorder.getClient(), test::Owners::make(fixture.engine()));
        FAIL() << "A drawer without a name must be refused.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
    }
}

// A monitor of a plugin shows its value in the statistics every frame, and leaves with its owner.
TEST_F(DebugServicesTest, SamplesTheMonitorOfAPluginEveryFrameUntilItsOwnerEnds) {
    fixture.frames(1);
    const auto lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const auto monitors = fixture.engine().getClient<MonitorsClient>();
    const HaylenOwner owner = lifetimes.create({});
    Counter counter;
    const HaylenHandle monitor = monitors.add("enemies", counter.getClient(), owner);

    counter.value = 12.0;
    fixture.frames(1);
    EXPECT_EQ(readMonitor("enemies"), 12.0);

    lifetimes.end(owner);
    fixture.frames(1);
    EXPECT_FALSE(readMonitor("enemies"));
    EXPECT_THROW(monitors.remove(monitor), core::ContractError);
}

// A console command of a plugin runs from the lines of the console with its arguments as JSON, and leaves once it is removed.
TEST_F(DebugServicesTest, RunsTheConsoleCommandOfAPluginFromALine) {
    fixture.frames(1);
    const auto commands = fixture.engine().getClient<ConsoleCommandsClient>();
    const auto console = fixture.engine().getClient<ConsoleClient>();
    Command command;
    const std::array parameters{core::ContractValues::toC("integer"), core::ContractValues::toC("string?")};
    const HaylenHandle added = commands.add("spawn", "Spawns enemies.", parameters, command.getClient(), test::Owners::make(fixture.engine()));

    const ConsoleClient::Result spawned = console.run("spawn 3 bat");
    EXPECT_TRUE(spawned.ok) << spawned.output;
    EXPECT_EQ(spawned.output, "Spawned [3,\"bat\"].");
    EXPECT_EQ(console.run("spawn 4").output, "Spawned [4].");
    EXPECT_FALSE(console.run("spawn many").ok);

    commands.remove(added);
    EXPECT_FALSE(console.run("spawn 3").ok);
    EXPECT_THROW(commands.remove(added), core::ContractError);
}

TEST_F(DebugServicesTest, RefusesAConsoleCommandWithAnUnknownKindOfArgument) {
    fixture.frames(1);
    const auto commands = fixture.engine().getClient<ConsoleCommandsClient>();
    Command command;
    const std::array parameters{core::ContractValues::toC("vector")};
    try {
        commands.add("spawn", "Spawns enemies.", parameters, command.getClient(), test::Owners::make(fixture.engine()));
        FAIL() << "A command with an unknown kind of argument must be refused.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
    }
}

// Outside development and without the setting of the console, the inspector answers that it is off.
TEST_F(DebugServicesTest, RefusesTheInspectorWhileItIsOff) {
    fixture.frames(1);
    const auto inspector = fixture.engine().getClient<InspectorClient>();
    try {
        static_cast<void>(inspector.list(""));
        FAIL() << "The inspector must be off.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_UNSUPPORTED);
    }

    EXPECT_THROW(inspector.setVisible(true), core::ContractError);
    EXPECT_FALSE(inspector.isVisible());
}

// A root of a plugin lists and edits its values in the inspector until its owner ends, and the refusals of the plugin reach the inspector as paths that lead nowhere.
TEST_F(DebugServicesTest, ListsAndEditsTheRootOfAPluginInTheInspectorUntilItsOwnerEnds) {
    fixture.frames(1);
    const auto lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const auto roots = fixture.engine().getClient<InspectorRootsClient>();
    const HaylenOwner owner = lifetimes.create({});
    Values values;
    const HaylenHandle root = roots.add("tiny", values.getClient(), owner);
    TypeInspector& inspector = fixture.engine().getService<DebugPlugin>().getInspector();
    Inspector::Listing listing;

    // The root of a plugin comes after those of the engine and before the watched objects, which are the last one.
    inspector.list({}, listing);
    ASSERT_GE(listing.entries.size(), 2U);
    const Inspector::Entry& tiny = listing.entries[listing.entries.size() - 2];
    EXPECT_EQ(tiny.key, "tiny");
    EXPECT_EQ(tiny.value, "1 value");
    EXPECT_TRUE(tiny.expandable);
    EXPECT_EQ(listing.entries.back().key, TypeInspector::kRoot);

    inspector.list(Inspector::splitPath("tiny"), listing);
    ASSERT_EQ(listing.entries.size(), 1U);
    EXPECT_EQ(listing.entries[0].key, "speed");
    EXPECT_EQ(listing.entries[0].value, "2");
    EXPECT_TRUE(listing.entries[0].editable);
    ASSERT_TRUE(listing.entries[0].metadata.range.has_value());
    EXPECT_EQ(listing.entries[0].metadata.range->max, 10.0);
    EXPECT_EQ(listing.entries[0].metadata.unit, "m/s");

    inspector.set(Inspector::splitPath("tiny.speed"), "4");
    EXPECT_EQ(values.speed, "4");
    EXPECT_THROW(inspector.list(Inspector::splitPath("tiny.nowhere"), listing), std::invalid_argument);
    EXPECT_THROW(roots.add("tiny", values.getClient(), test::Owners::make(fixture.engine())), core::ContractError);
    EXPECT_THROW(roots.add("objects", values.getClient(), test::Owners::make(fixture.engine())), core::ContractError);

    inspector.highlight(Inspector::splitPath("tiny.speed"));
    EXPECT_EQ(values.highlighted, "speed");
    inspector.highlight(Inspector::splitPath("objects.player"));
    EXPECT_EQ(values.highlighted, "");

    lifetimes.end(owner);
    inspector.list({}, listing);
    EXPECT_TRUE(std::ranges::find(listing.entries, "tiny", &Inspector::Entry::key) == listing.entries.end());
    EXPECT_THROW(roots.remove(root), core::ContractError);
}

// A plugin shows a window of the debug tools through the registry, whose body the window builds again when its revision grows, until the owner of the window ends.
TEST_F(DebugServicesTest, ShowsTheWindowOfAPluginUntilItsOwnerEnds) {
    fixture.frames(1);
    const auto lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const auto windows = fixture.engine().getClient<WindowsClient>();
    const HaylenOwner owner = lifetimes.create({});
    Panel panel;
    windows.add(panel.getClient(), owner);
    fixture.frames(2);

    const DebugPlugin& plugin = fixture.engine().getService<DebugPlugin>();
    const std::shared_ptr<ui::Gui> gui = plugin.findWindow("Routes");
    ASSERT_NE(gui, nullptr);
    std::optional<core::Json> count = gui->getProperties("count");
    ASSERT_TRUE(count.has_value());
    EXPECT_EQ(count->at("text"), "Routes 1");

    panel.revision = 2;
    fixture.frames(1);
    count = gui->getProperties("count");
    ASSERT_TRUE(count.has_value());
    EXPECT_EQ(count->at("text"), "Routes 2");

    lifetimes.end(owner);
    fixture.frames(1);
    EXPECT_EQ(plugin.findWindow("Routes"), nullptr);
}

// The drawing of the audio rings every positional voice where its own fade starts and ends, the voices of the world in the views of 3D alone and those of the plane in the canvases alone, and gives a voice that sounds louder in front of it its cone.
TEST_F(DebugServicesTest, DrawsWhereThePositionalVoicesFadeAndFace) {
    fixture.frames(1);
    audio::Mixer& mixer = fixture.engine().getService<audio::Audio>().getMixer();
    const audio::Sound tone = audio::Sound::fromSamples(std::vector<float>(48000, 0.5F), 1, 48000);
    audio::Emitter siren{.position = {1.0F, 2.0F, 3.0F}};
    siren.cone = {.innerAngle = 1.0F, .outerAngle = 2.0F};
    siren.falloff = audio::Emitter::Falloff{.minDistance = 2.0F, .maxDistance = 40.0F};
    static_cast<void>(mixer.play(tone, {.loop = true, .emitter = siren}));
    static_cast<void>(mixer.play(tone, {.loop = true, .emitter = audio::Emitter::onPlane({30.0F, 40.0F})}));
    static_cast<void>(mixer.play(tone, {.loop = true}));

    struct Ring {
        math::Vec3 center;
        float radius;

        bool operator==(const Ring&) const = default;
    };
    std::vector<Ring> rings;
    DrawingDestination destination = DrawingDestination::View;
    test::FakeDebugDebugDraw draw;
    draw.answers.getDestination = [&destination] { return destination; };
    draw.answers.getUnitSize = [] { return 1.0F; };
    draw.answers.drawRing = [&rings](math::Vec3 center, float radius, float, math::Color) { rings.push_back({center, radius}); };

    DebugPlugin& plugin = fixture.engine().getService<DebugPlugin>();
    plugin.setDrawing(DebugPlugin::kAudioDrawing, true);
    plugin.draw(draw.getClient());
    EXPECT_EQ(rings, (std::vector<Ring>{{siren.position, 40.0F}, {siren.position, 2.0F}}));
    EXPECT_EQ(std::ranges::count(draw.calls, "drawOutline"), 2);

    rings.clear();
    draw.calls.clear();
    destination = DrawingDestination::World;
    plugin.draw(draw.getClient());
    const audio::Spatialization& plane = mixer.getSpatialization(audio::Emitter::Space::Plane);
    EXPECT_EQ(rings, (std::vector<Ring>{{{30.0F, 40.0F, 0.0F}, plane.maxDistance}, {{30.0F, 40.0F, 0.0F}, plane.minDistance}}));
    EXPECT_EQ(std::ranges::count(draw.calls, "drawArc"), 0);
}

} // namespace haylen::debug
