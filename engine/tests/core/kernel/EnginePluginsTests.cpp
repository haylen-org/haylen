#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "CounterPlugin.h"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/AppPlugins.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/MemoryClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/PluginsClient.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/StatsDisplay.hpp"
#include "haylen/graphics/VideoPlugin.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/SocketsClient.hpp"
#include "haylen/test/FakeNetSockets.hpp"
#include "haylen/ui/Ui.hpp"
#include "runtime/Player.hpp"
#include "support/DefinedPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/LogListener.hpp"
#include "support/TestApplication.hpp"
#include "support/TestFiles.hpp"

namespace haylen::core {

// The plugins of an engine: a plugin of C that reaches the engine through the contract alone, an app that replaces a service of a built-in, wrappers that stack in front of a service, and the order in which plugins start.
class EnginePluginsTest : public ::testing::Test {
  protected:
    // A fixture whose app adds its plugins at the start and at every restart.
    class Fixture final : public test::EngineFixture {
      public:
        explicit Fixture(std::function<void(PluginSet&)> configure) : EngineFixture({}, nullptr, {}, [configure = std::move(configure)] { return std::make_unique<test::TestApplication>(nullptr, configure); }) {}
    };

    // The sockets of an app, which provide `haylen.net.Sockets` in place of the network of the engine.
    class Sockets final : public Plugin {
      public:
        Sockets() {
            sockets.answers.getOpenSocketCount = [] { return kOpenSockets; };
        }

        void define(PluginDefinition& definition) override {
            definition.setId("test.sockets");
            definition.provide(net::SocketsClient::kName, sockets.getObject());
        }

        static constexpr std::uint64_t kOpenSockets = 7;

      private:
        test::FakeNetSockets sockets;
    };

    // The table of the service `test.Adder`, which plugins provide and wrap through the layer of C.
    struct AdderTable {
        int (*add)(void* self, int value);
    };

    // A plugin that provides `test.Adder` and adds one, or wraps it and changes what the object it stands in front of answers.
    class Adder final : public Plugin {
      public:
        Adder(std::string pluginId, std::function<int(int inner)> change, PluginDefinition::Order wrapOrder) : id(std::move(pluginId)), apply(std::move(change)), order(std::move(wrapOrder)) {}

        void define(PluginDefinition& definition) override {
            definition.setId(id);
            if (apply) {
                definition.wrap(kService, {&kTable, this}, wrapped, order);
                return;
            }

            definition.provide(kService, {&kTable, this});
        }

        static constexpr std::string_view kService = "test.Adder";

      private:
        static int addEntry(void* self, int value) {
            const auto& adder = *static_cast<const Adder*>(self);
            if (!adder.apply) {
                return value + 1;
            }

            const auto* inner = static_cast<const AdderTable*>(adder.wrapped.table);
            return adder.apply(inner->add(adder.wrapped.self, value));
        }

        static constexpr AdderTable kTable{&Adder::addEntry};

        std::string id;
        std::function<int(int inner)> apply;
        PluginDefinition::Order order;
        HaylenObject wrapped{};
    };

    // A plugin of the engine that writes its start and the plugins that started after it into the record of the test, and provides and requires the services that the test names.
    class Recorder final : public Plugin {
      public:
        Recorder(std::string pluginId, std::vector<std::string>& record, std::string provided, std::string requiredService) : id(std::move(pluginId)), steps(record), provides(std::move(provided)), required(std::move(requiredService)) {}

        void define(PluginDefinition& definition) override {
            definition.setId(id);
            if (!provides.empty()) {
                definition.provide(provides, {&kTable, this});
            }
            if (!required.empty()) {
                definition.require(required, resolved);
            }
        }

        [[nodiscard]] std::string_view getId() const noexcept {
            return id;
        }

        void start(Engine& engine) override {
            steps.push_back(id);
            listener = engine.getEvents().on<Engine::PluginStarted>([this](const Engine::PluginStarted& started, EventBus::Event&) { steps.push_back(std::format("{} heard {}", id, started.id)); });
        }

      private:
        static constexpr int kTable = 0;

        std::string id;
        std::vector<std::string>& steps;
        std::string provides;
        std::string required;
        HaylenObject resolved{};
        Connection listener;
    };

    // A plugin that asks for its owner as it is made, starts and stops, and writes the owner or the refusal into the record of the test.
    class Asker final : public Plugin {
      public:
        explicit Asker(std::vector<std::string>& record) : steps(record) {
            ask();
        }

        void define(PluginDefinition& definition) override {
            definition.setId("test.asker");
        }

        void start(Engine&) override {
            ask();
        }

        void stop(Engine&) override {
            ask();
        }

      private:
        void ask() {
            try {
                steps.emplace_back(getOwner() != 0 ? "An owner." : "No owner.");
            } catch (const std::logic_error& error) {
                steps.emplace_back(error.what());
            }
        }

        std::vector<std::string>& steps;
    };

    [[nodiscard]] static int add(Engine& engine, int value) {
        const HaylenObject adder = engine.findObject(Names::intern(Adder::kService));
        return static_cast<const AdderTable*>(adder.table)->add(adder.self, value);
    }

    [[nodiscard]] static std::uint32_t getStarts(Engine& engine) {
        const HaylenObject counter = engine.findObject(Names::intern(TEST_COUNTER_SERVICE));
        return static_cast<const TestCounterTable*>(counter.table)->getStarts(counter.self);
    }

    [[nodiscard]] static std::uint32_t getUpdates(Engine& engine) {
        const HaylenObject counter = engine.findObject(Names::intern(TEST_COUNTER_SERVICE));
        return static_cast<const TestCounterTable*>(counter.table)->getUpdates(counter.self);
    }

    [[nodiscard]] static std::int64_t getCounterBytes(Engine& engine) {
        const MemoryClient memory(engine.findObject(Names::intern(MemoryClient::kName)));
        return memory.getUsage(Names::intern("test.counter")).bytes;
    }

    // Counts the printed lines that hold the text, since a printed line also carries its time and level.
    [[nodiscard]] static std::size_t countLines(const std::vector<std::string>& lines, std::string_view text) {
        std::size_t count = 0;
        for (const std::string& line : lines) {
            if (line.find(text) != std::string::npos) {
                ++count;
            }
        }

        return count;
    }
};

TEST_F(EnginePluginsTest, RunsAPluginOfCThroughTheContract) {
    std::mutex mutex;
    std::vector<std::string> lines;
    // clang-format off
    test::LogListener listener([&mutex, &lines](Log::Level, std::string_view line) {
        const std::scoped_lock lock(mutex);
        lines.emplace_back(line);
    });
    // clang-format on
    Fixture fixture([](PluginSet& set) { set.add("c-counter", &haylen_plugin_c_counter); });
    const std::uint32_t updates = getUpdates(fixture.engine());

    fixture.frames(3);

    EXPECT_EQ(getUpdates(fixture.engine()), updates + 3);
    EXPECT_EQ(getCounterBytes(fixture.engine()), 64);

    fixture.restart();
    listener.stop();

    EXPECT_EQ(getStarts(fixture.engine()), 1U);
    EXPECT_EQ(getCounterBytes(fixture.engine()), 64);
    EXPECT_EQ(countLines(lines, "The counter of C started."), 2U);
    EXPECT_EQ(countLines(lines, "The counter of C stopped."), 1U);
}

TEST_F(EnginePluginsTest, RefusesTwoProvidersOfAServiceWithoutAChoice) {
    test::EngineFixture fixture;
    test::TestApplication application(nullptr, [](PluginSet& set) { set.add(std::make_unique<Sockets>()); });
    const PluginSet set = Engine::createPlugins(platform::Player::getEngineSetup(), application, AppPlugins::getBuiltIns());

    try {
        set.check(PluginDefinition::Scope::Engine);
        FAIL() << "The set passed its check.";
    } catch (const PluginSet::Error& error) {
        EXPECT_EQ(error.getProblem(), PluginSet::Error::Problem::TwoProviders);
        EXPECT_NE(std::string_view(error.what()).find("\"haylen.net\""), std::string_view::npos) << error.what();
        EXPECT_NE(std::string_view(error.what()).find("\"test.sockets\""), std::string_view::npos) << error.what();
    }
}

TEST_F(EnginePluginsTest, ReplacesAServiceOfABuiltInWithAPluginOfTheApp) {
    // clang-format off
    Fixture fixture([](PluginSet& set) {
        set.add(std::make_unique<Sockets>());
        set.choose(net::SocketsClient::kName, "test.sockets");
    });
    // clang-format on

    EXPECT_EQ(fixture.engine().getClient<net::SocketsClient>().getOpenSocketCount(), Sockets::kOpenSockets);
    EXPECT_NE(fixture.engine().findService<net::NetPlugin>(), nullptr);
}

TEST_F(EnginePluginsTest, ChoosesTheProviderOfAServiceThatTwoPluginsProvide) {
    std::vector<std::string> steps;
    // clang-format off
    Fixture fixture([&steps](PluginSet& set) {
        set.add(std::make_unique<Recorder>("test.first", steps, "test.Tool", ""));
        set.add(std::make_unique<Recorder>("test.second", steps, "test.Tool", ""));
        set.choose("test.Tool", "test.second");
    });
    // clang-format on

    const auto* chosen = static_cast<const Recorder*>(fixture.engine().findObject(Names::intern("test.Tool")).self);
    ASSERT_NE(chosen, nullptr);
    EXPECT_EQ(chosen->getId(), "test.second");
}

TEST_F(EnginePluginsTest, RemovesAndChoosesThePluginsThatTheEngineSectionOfHaylenJsonNames) {
    std::vector<std::string> steps;
    const std::map<std::string, std::string> files{{"haylen.json", R"({"name": "Plugins", "identifier": "com.haylen.plugins", "engine": {"remove": ["haylen.video", "test.first"], "choose": {"test.Tool": "test.third"}}})"}};
    // clang-format off
    auto application = std::make_unique<test::TestApplication>(nullptr, [&steps](PluginSet& set) {
        set.add(std::make_unique<Recorder>("test.first", steps, "test.Tool", ""));
        set.add(std::make_unique<Recorder>("test.second", steps, "test.Tool", ""));
        set.add(std::make_unique<Recorder>("test.third", steps, "test.Tool", ""));
    });
    // clang-format on
    test::EngineFixture fixture(files, std::move(application));

    EXPECT_EQ(fixture.engine().findService<graphics::VideoPlugin>(), nullptr);
    EXPECT_NE(fixture.engine().findService<net::NetPlugin>(), nullptr);
    const auto* chosen = static_cast<const Recorder*>(fixture.engine().findObject(Names::intern("test.Tool")).self);
    ASSERT_NE(chosen, nullptr);
    EXPECT_EQ(chosen->getId(), "test.third");
    EXPECT_EQ(std::ranges::count(steps, "test.first"), 0);

    // A removal of a plugin that neither the engine nor the app adds stops the app with the key of "haylen.json".
    test::TestApplication emptyApplication(nullptr, {});
    try {
        static_cast<void>(Engine::createPlugins(platform::Player::getEngineSetup(), emptyApplication, AppPlugins::getBuiltIns(), {.remove = {"test.missing"}, .choose = {}}));
        FAIL() << "The set removed a plugin that it does not hold.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The \"engine.remove\" list of \"haylen.json\" names the plugin \"test.missing\", which the app does not have. Name a plugin of the engine or of the app, such as \"haylen.video\".");
    }
}

// The optional built-in plugins join the set only where the program links them, at their places among the built-ins, a removal takes the optional plugins that build on the plugin along, and a removal of one that the program leaves out removes nothing.
TEST_F(EnginePluginsTest, AddsOnlyTheOptionalPluginsThatTheProgramLinks) {
    test::EngineFixture fixture;
    test::TestApplication application(nullptr, {});
    const PluginSet linked = Engine::createPlugins(platform::Player::getEngineSetup(), application, AppPlugins::getBuiltIns());
    EXPECT_TRUE(linked.contains("haylen.physics3d"));
    EXPECT_TRUE(linked.contains("haylen.physics3d.jolt"));

    // A removal takes the optional plugins that build on the plugin along.
    const PluginSet without = Engine::createPlugins(platform::Player::getEngineSetup(), application, AppPlugins::getBuiltIns(), {.remove = {"haylen.physics2d"}, .choose = {}});
    EXPECT_FALSE(without.contains("haylen.physics2d.box2d"));
    EXPECT_FALSE(without.contains("haylen.particles2d"));
    EXPECT_TRUE(without.contains("haylen.physics3d"));

    const std::array<AppPlugins::BuiltIn, 0> none{};
    const PluginSet left = Engine::createPlugins(platform::Player::getEngineSetup(), application, none, {.remove = {"haylen.physics3d"}, .choose = {}});
    EXPECT_FALSE(left.contains("haylen.physics3d"));
    EXPECT_FALSE(left.contains("haylen.physics3d.jolt"));
    EXPECT_FALSE(left.contains("haylen.audio.vorbis"));
    EXPECT_TRUE(left.contains("haylen.audio"));

    const std::array<AppPlugins::BuiltIn, 1> unknown{{{.id = "haylen.physics4d", .create = nullptr}}};
    EXPECT_THROW(static_cast<void>(Engine::createPlugins(platform::Player::getEngineSetup(), application, unknown)), std::logic_error);
}

// An app removes any built-in plugin: the app draws its frames without it, with its interface and the statistics, or the check of the set names the plugin that needs it before anything starts.
TEST_F(EnginePluginsTest, DrawsWithoutABuiltInPluginOrNamesThePluginThatNeedsIt) {
    std::vector<std::vector<std::string>> removals{{"haylen.audio", "haylen.scenes"}};
    {
        test::EngineFixture fixture;
        test::TestApplication application(nullptr, {});
        const PluginsClient plugins = fixture.engine().getClient<PluginsClient>();
        for (std::uint32_t index = 0; index < plugins.getCount(); ++index) {
            const PluginsClient::Info plugin = plugins.describe(index);
            const std::string id(plugin.id);
            if (plugin.scope != PluginsClient::Scope::Engine) {
                continue;
            }

            SCOPED_TRACE(id);
            const PluginSet set = Engine::createPlugins(platform::Player::getEngineSetup(), application, AppPlugins::getBuiltIns(), {.remove = {id}, .choose = {}});
            try {
                set.check(PluginDefinition::Scope::Engine);
                removals.push_back({id});
            } catch (const PluginSet::Error& error) {
                const std::string message = error.what();
                EXPECT_EQ(error.getProblem(), PluginSet::Error::Problem::Missing);
                EXPECT_TRUE(message.starts_with("The plugin \"haylen."));
                EXPECT_NE(message.find(std::format("and the app removes \"{}\"", id)), std::string::npos) << message;
            }
        }
    }

    for (const std::vector<std::string>& removed : removals) {
        SCOPED_TRACE(removed.back());
        const std::string config = std::format(R"({{"name": "Plugins", "identifier": "com.haylen.app.tests", "engine": {{"remove": {}}}, "debug": {{"stats": "full"}}}})", Json(removed).dump());
        test::EngineFixture fixture({{"haylen.json", config}});
        Engine& engine = fixture.engine();
        if (ui::Ui* ui = engine.findService<ui::Ui>()) {
            ui->mount(ui->createGui(Json::parse(R"({"kind": "button", "text": "Play"})")));
        }

        fixture.frames(2);
        if (debug::DebugPlugin* tools = engine.findService<debug::DebugPlugin>()) {
            tools->setStatsMode(debug::StatsDisplay::Mode::Compact);
        }

        fixture.frames(1);
        const AppError* error = engine.getError();
        EXPECT_EQ(error, nullptr) << (error != nullptr ? error->what() : "");
    }
}

// Only a plugin that is off by default goes into "engine.add", once, and never beside its removal.
TEST_F(EnginePluginsTest, RefusesPluginsThatTheAppCannotAdd) {
    struct Case {
        std::string engine;
        std::string message;
        std::size_t linked = AppPlugins::getBuiltIns().size();
    };

    test::EngineFixture fixture;
    test::TestApplication application(nullptr, {});
    const std::vector<Case> cases{
        {.engine = R"({"add": ["haylen.audio"]})", .message = "The \"engine.add\" list of \"haylen.json\" names the plugin \"haylen.audio\", which the app has without it. Take it out of the list."},
        {.engine = R"({"add": ["haylen.physics4d"]})", .message = "The \"engine.add\" list of \"haylen.json\" names the plugin \"haylen.physics4d\", which is no plugin of the engine that is off by default. Name one that is, such as \"haylen.gltf.draco\", or take it out of the list."},
        {.engine = R"({"add": ["haylen.gltf.draco"], "remove": ["haylen.gltf.draco"]})", .message = "The \"engine\" section of \"haylen.json\" names the plugin \"haylen.gltf.draco\" in \"add\" and in \"remove\". Name it in one of them."},
        {.engine = R"({"add": ["haylen.gltf.draco"]})", .message = "The \"engine.add\" list of \"haylen.json\" names the plugin \"haylen.gltf.draco\", which the program of the app does not hold. Build the app again with \"haylen app build\".", .linked = 0},
    };
    for (const Case& entry : cases) {
        SCOPED_TRACE(entry.engine);
        const std::string document = R"({"name": "Plugins", "identifier": "com.haylen.plugins", "engine": )" + entry.engine + "}";
        const io::MemoryPackage package("app", {{"haylen.json", test::TestFiles::bytes(document)}});
        try {
            const AppConfig::EnginePlugins plugins = AppConfig::readEnginePlugins(package);
            static_cast<void>(Engine::createPlugins(platform::Player::getEngineSetup(), application, AppPlugins::getBuiltIns().first(entry.linked), plugins));
            ADD_FAILURE() << "The set took the list.";
        } catch (const std::invalid_argument& error) {
            EXPECT_EQ(error.what(), entry.message);
        }
    }
}

TEST_F(EnginePluginsTest, StacksWrappersInFrontOfAService) {
    // clang-format off
    Fixture latestOutermost([](PluginSet& set) {
        set.add(std::make_unique<Adder>("test.adder", nullptr, PluginDefinition::Order{}));
        set.add(std::make_unique<Adder>("test.scale", [](int inner) { return inner * 10; }, PluginDefinition::Order{}));
        set.add(std::make_unique<Adder>("test.offset", [](int inner) { return inner + 5; }, PluginDefinition::Order{}));
    });
    // clang-format on

    EXPECT_EQ(add(latestOutermost.engine(), 2), 35);
}

TEST_F(EnginePluginsTest, StacksAWrapperWhereItsOrderSays) {
    // clang-format off
    Fixture ordered([](PluginSet& set) {
        set.add(std::make_unique<Adder>("test.adder", nullptr, PluginDefinition::Order{}));
        set.add(std::make_unique<Adder>("test.scale", [](int inner) { return inner * 10; }, PluginDefinition::Order{}));
        set.add(std::make_unique<Adder>("test.offset", [](int inner) { return inner + 5; }, PluginDefinition::Order{.before = {"test.scale"}, .after = {}}));
    });
    // clang-format on

    EXPECT_EQ(add(ordered.engine(), 2), 80);
}

TEST_F(EnginePluginsTest, GivesAPluginItsOwnerOnlyBetweenItsStartAndItsStop) {
    std::vector<std::string> steps;
    {
        const Fixture fixture([&steps](PluginSet& set) { set.add(std::make_unique<Asker>(steps)); });
    }

    const std::string reason = " has no owner now. The owner of a plugin lasts from its start until right before it stops, so call \"getOwner\" from \"start\" on and not in \"stop\".";
    EXPECT_EQ(steps, (std::vector<std::string>{"A plugin that no app added yet" + reason, "An owner.", "The plugin \"test.asker\"" + reason}));
}

TEST_F(EnginePluginsTest, StartsAPluginAfterTheProvidersOfWhatItRequiresAndAnnouncesEachStart) {
    std::vector<std::string> steps;
    // clang-format off
    Fixture fixture([&steps](PluginSet& set) {
        set.add(std::make_unique<Recorder>("test.listener", steps, "", ""));
        set.add(std::make_unique<Recorder>("test.user", steps, "", "test.Tool"));
        set.add(std::make_unique<Recorder>("test.tool", steps, "test.Tool", ""));
    });
    // clang-format on

    EXPECT_EQ(steps, (std::vector<std::string>{"test.listener", "test.listener heard test.listener", "test.tool", "test.listener heard test.tool", "test.tool heard test.tool", "test.user", "test.listener heard test.user", "test.tool heard test.user", "test.user heard test.user"}));
}

// A plugin of the app that provides a service that a built-in plugin requires, such as an audio output, starts right before that plugin, so the built-in plugins and the plugins of the app keep their order.
TEST_F(EnginePluginsTest, KeepsTheOrderOfTheOtherPluginsWhenAProviderStandsLaterInTheSet) {
    std::vector<std::string> steps;
    // clang-format off
    Fixture fixture([&steps](PluginSet& set) {
        set.add(std::make_unique<Recorder>("test.first", steps, "", ""));
        set.add(std::make_unique<Recorder>("test.user", steps, "", "test.Tool"));
        set.add(std::make_unique<Recorder>("test.other", steps, "", ""));
        set.add(std::make_unique<Recorder>("test.tool", steps, "test.Tool", ""));
    });
    // clang-format on
    std::erase_if(steps, [](const std::string& step) { return step.find("heard") != std::string::npos; });

    EXPECT_EQ(steps, (std::vector<std::string>{"test.first", "test.tool", "test.user", "test.other"}));
}

} // namespace haylen::core
