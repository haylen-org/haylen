#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <format>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "support/DefinedPlugin.hpp"

namespace haylen::core {

// The plugin set checks itself as a whole before the first of its plugins starts, and every problem names the plugins on both sides of it.
class PluginSetTest : public ::testing::Test {
  protected:
    // A plugin with an id and the services it provides and requires.
    [[nodiscard]] static std::unique_ptr<Plugin> makePlugin(std::string id, std::vector<std::string> provides = {}, std::vector<std::string> required = {}, PluginDefinition::Scope scope = PluginDefinition::Scope::Engine) {
        // clang-format off
        return std::make_unique<test::DefinedPlugin>([id = std::move(id), provides = std::move(provides), required = std::move(required), scope](PluginDefinition& definition) {
            definition.setId(id);
            definition.setScope(scope);
            for (const std::string& service : provides) {
                definition.provide(service, {&kTable, nullptr});
            }
            for (const std::string& service : required) {
                definition.require(service, getResolved());
            }
        });
        // clang-format on
    }

    // Expects the check of the set for a scope to fail with a problem whose sentence holds every text that the test names.
    static void expectProblem(const PluginSet& refused, PluginDefinition::Scope scope, PluginSet::Error::Problem problem, const std::vector<std::string_view>& texts) {
        try {
            refused.check(scope);
            FAIL() << "The set passed its check.";
        } catch (const PluginSet::Error& error) {
            EXPECT_EQ(error.getProblem(), problem) << error.what();
            for (const std::string_view text : texts) {
                EXPECT_NE(std::string_view(error.what()).find(text), std::string_view::npos) << error.what();
            }
        }
    }

    // The object that every requirement of these plugins receives, which the tests never read.
    [[nodiscard]] static HaylenObject& getResolved() noexcept {
        static HaylenObject& resolved = *new HaylenObject{};
        return resolved;
    }

    static HaylenResult enterAnotherVersion(const HaylenKernel*, HaylenPluginDefinition* definition) {
        std::memset(definition, 0, sizeof *definition);
        definition->contractVersion = HAYLEN_CONTRACT_VERSION - 1;
        definition->release = &PluginSetTest::countRelease;
        return HAYLEN_RESULT_OK;
    }

    static HaylenResult enterAndFail(const HaylenKernel*, HaylenPluginDefinition* definition) {
        definition->release = &PluginSetTest::countRelease;
        return HAYLEN_RESULT_UNSUPPORTED;
    }

    static HaylenResult enterAsAnotherPlugin(const HaylenKernel*, HaylenPluginDefinition* definition) {
        std::memset(definition, 0, sizeof *definition);
        definition->contractVersion = HAYLEN_CONTRACT_VERSION;
        definition->id = {kOtherId.data(), kOtherId.size()};
        definition->self = &releases;
        definition->release = &PluginSetTest::countRelease;
        return HAYLEN_RESULT_OK;
    }

    static HaylenResult enterWithTheReservedPrefix(const HaylenKernel*, HaylenPluginDefinition* definition) {
        std::memset(definition, 0, sizeof *definition);
        definition->contractVersion = HAYLEN_CONTRACT_VERSION;
        definition->id = {kReservedId.data(), kReservedId.size()};
        return HAYLEN_RESULT_OK;
    }

    // A plugin of the engine scope that defines itself through the C contract alone and provides the clipboard, which belongs to the process.
    static HaylenResult enterWithTheClipboard(const HaylenKernel*, HaylenPluginDefinition* definition) {
        static constexpr std::string_view kService = "haylen.platform.Clipboard";
        static constexpr HaylenServiceProvision kProvision{.service = {kService.data(), kService.size()}, .object = {&kTable, nullptr}, .flags = 0, .wrapped = nullptr, .before = {nullptr, 0}, .after = {nullptr, 0}};
        std::memset(definition, 0, sizeof *definition);
        definition->contractVersion = HAYLEN_CONTRACT_VERSION;
        definition->id = {kOtherId.data(), kOtherId.size()};
        definition->provisions = &kProvision;
        definition->provisionCount = 1;
        return HAYLEN_RESULT_OK;
    }

    static void countRelease(void* self) {
        ++*static_cast<int*>(self);
    }

    // Expects the set to refuse the plugin that the call adds with a problem whose sentence is the text.
    static void expectRefused(const std::function<void()>& add, PluginSet::Error::Problem problem, std::string_view text) {
        try {
            add();
            FAIL() << "The set took the plugin.";
        } catch (const PluginSet::Error& error) {
            EXPECT_EQ(error.getProblem(), problem) << error.what();
            EXPECT_EQ(std::string_view(error.what()), text);
        }
    }

    // A plugin that stands in front of a service.
    [[nodiscard]] static std::unique_ptr<Plugin> makeWrapper(std::string service, PluginDefinition::Scope scope) {
        // clang-format off
        return std::make_unique<test::DefinedPlugin>([service = std::move(service), scope](PluginDefinition& definition) {
            definition.setId("test.wrapper");
            definition.setScope(scope);
            definition.wrap(service, {&kTable, nullptr}, getResolved());
        });
        // clang-format on
    }

    // A plugin of the engine that hooks a stage that does not exist, or a launch phase, which only plugins of the process hook.
    [[nodiscard]] static std::unique_ptr<Plugin> makeHooked(bool launches) {
        // clang-format off
        return std::make_unique<test::DefinedPlugin>([launches](PluginDefinition& definition) {
            definition.setId("test.hooked");
            if (launches) {
                definition.hookLaunch(PluginDefinition::kEarly, [](void*, const HaylenKernel*, HaylenError*) -> HaylenResult { return HAYLEN_RESULT_OK; });
            } else {
                definition.hook("haylen.stage.paint", [](void*, const HaylenStageContext*, HaylenError*) -> HaylenResult { return HAYLEN_RESULT_OK; });
            }
        });
        // clang-format on
    }

    // A set of plugins that its check refuses, named by what is wrong with it.
    struct Refused {
        std::string_view name;
        std::function<void(PluginSet&)> fill;
        PluginDefinition::Scope scope;
        PluginSet::Error::Problem problem;
        std::vector<std::string_view> texts;
    };

    static constexpr int kTable = 0;
    static constexpr std::string_view kOtherId = "test.other";
    static constexpr std::string_view kReservedId = "haylen.counter";

    static inline int releases = 0;
    Kernel kernel;
    PluginSet set{kernel};
};

TEST_F(PluginSetTest, RefusesAPluginBuiltForAnotherVersionOfTheContract) {
    try {
        set.add("test.old", &PluginSetTest::enterAnotherVersion);
        FAIL() << "The set took the plugin.";
    } catch (const PluginSet::Error& error) {
        EXPECT_EQ(error.getProblem(), PluginSet::Error::Problem::Version);
        EXPECT_EQ(std::string(error.what()), std::format("The plugin \"test.old\" was built for version {} of the plugin contract, while this engine runs version {}. Build the plugin again with this version of Haylen.", static_cast<std::uint32_t>(HAYLEN_CONTRACT_VERSION) - 1, static_cast<std::uint32_t>(HAYLEN_CONTRACT_VERSION)));
    }

    EXPECT_FALSE(set.contains("test.old"));
}

// A definition whose entry failed holds nothing to release, and every other one is released once, refused or not.
TEST_F(PluginSetTest, RefusesAnEntryThatFailsOrDefinesAnotherPlugin) {
    releases = 0;
    try {
        set.add("test.failing", &PluginSetTest::enterAndFail);
        FAIL() << "The set took the plugin.";
    } catch (const PluginSet::Error& error) {
        EXPECT_EQ(error.getProblem(), PluginSet::Error::Problem::Entry);
        EXPECT_STREQ(error.what(), "The plugin \"test.failing\" could not fill its definition and answered \"unsupported\".");
    }

    try {
        set.add("test.named", &PluginSetTest::enterAsAnotherPlugin);
        FAIL() << "The set took the plugin.";
    } catch (const PluginSet::Error& error) {
        EXPECT_EQ(error.getProblem(), PluginSet::Error::Problem::Entry);
        EXPECT_STREQ(error.what(), "The entry of the plugin \"test.named\" defines the plugin \"test.other\" instead.");
    }
    EXPECT_EQ(releases, 1);

    {
        PluginSet refused(kernel);
        refused.add(kOtherId, &PluginSetTest::enterAsAnotherPlugin);
        refused.add(makePlugin("test.first", {}, {"test.Missing"}));
        expectProblem(refused, PluginDefinition::Scope::Engine, PluginSet::Error::Problem::Missing, {"test.Missing"});
        const PluginSet moved(std::move(refused));
        EXPECT_EQ(releases, 1);
    }
    EXPECT_EQ(releases, 2);
}

TEST_F(PluginSetTest, RefusesTheReservedPrefixOutsideTheEngineAndIdsThatBreakTheGrammar) {
    expectRefused([this] { set.add(makePlugin("haylen.audio")); }, PluginSet::Error::Problem::Reserved, "The plugin \"haylen.audio\" takes the prefix \"haylen.\", which only the plugins of the engine take. Give the plugin an id of its own, such as \"audio\", and provide or wrap the services of the engine under it.");
    expectRefused([this] { set.add(std::string(kReservedId), &PluginSetTest::enterWithTheReservedPrefix); }, PluginSet::Error::Problem::Reserved, "The plugin \"haylen.counter\" takes the prefix \"haylen.\", which only the plugins of the engine take. Give the plugin an id of its own, such as \"counter\", and provide or wrap the services of the engine under it.");
    expectRefused([this] { set.addBuiltIn(makePlugin("test.audio")); }, PluginSet::Error::Problem::Reserved, "The plugin \"test.audio\" of the engine needs the prefix \"haylen.\" and its context.");
    for (const std::string_view id : {"Test.first", "test.", ".test", "test..first", "camera_scanner", "9lives", "test.First", "test.-first"}) {
        expectRefused([this, id] { set.add(makePlugin(std::string(id))); }, PluginSet::Error::Problem::Id, std::format("The plugin id \"{}\" is not valid. A plugin id is words of lowercase letters, digits and dashes that start with a letter, joined by dots, such as \"camera-scanner\" or \"maps.tiles\".", id));
    }

    set.addBuiltIn(makePlugin("haylen.platform.return-hold"));
    set.add(makePlugin("camera-scanner.preview2"));
    EXPECT_TRUE(set.contains("haylen.platform.return-hold"));
    EXPECT_TRUE(set.contains("camera-scanner.preview2"));
    EXPECT_FALSE(set.contains("haylen.audio"));
}

TEST_F(PluginSetTest, HoldsEachIdOnceAndRemovesOnlyWhatItHolds) {
    set.add(makePlugin("test.first"));
    try {
        set.add(makePlugin("test.first"));
        FAIL() << "The set took the plugin twice.";
    } catch (const PluginSet::Error& error) {
        EXPECT_EQ(error.getProblem(), PluginSet::Error::Problem::Duplicate);
        EXPECT_STREQ(error.what(), "The plugin set holds the plugin \"test.first\" already, so a second plugin with that id cannot join it.");
    }

    try {
        set.remove("test.missing");
        FAIL() << "The set removed a plugin it does not hold.";
    } catch (const PluginSet::Error& error) {
        EXPECT_EQ(error.getProblem(), PluginSet::Error::Problem::Unknown);
        EXPECT_STREQ(error.what(), "The plugin set holds no plugin \"test.missing\" to remove.");
    }

    set.remove("test.first");
    EXPECT_FALSE(set.contains("test.first"));
}

TEST_F(PluginSetTest, ReleasesThePluginsOfASetThatAnotherOneReplacesBeforeThePluginsTheyBuildOn) {
    std::vector<std::string> released;
    for (const std::string id : {"camera", "camera-scanner"}) {
        // The definition of the plugin holds the token, which goes with the plugin.
        const std::shared_ptr<void> token(nullptr, [&released, id](void*) { released.push_back(id); });
        set.add(std::make_unique<test::DefinedPlugin>([id, token](PluginDefinition& definition) { definition.setId(id); }));
    }

    set = PluginSet(kernel);

    EXPECT_EQ(released, (std::vector<std::string>{"camera-scanner", "camera"}));
}

TEST_F(PluginSetTest, StopsTwoProvidersOfAServiceUntilTheAppChoosesOne) {
    set.add(makePlugin("test.maps", {"test.Maps"}));
    set.add(makePlugin("test.offline-maps", {"test.Maps"}));
    expectProblem(set, PluginDefinition::Scope::Engine, PluginSet::Error::Problem::TwoProviders, {"\"test.maps\"", "\"test.offline-maps\"", "\"test.Maps\""});

    set.choose("test.Maps", "test.offline-maps");
    EXPECT_NO_THROW(set.check(PluginDefinition::Scope::Engine));
}

// Every problem names the plugins on both sides of it, the service between them and what to do about it.
TEST_F(PluginSetTest, RefusesASetWhosePluginsDoNotFitTogether) {
    using Problem = PluginSet::Error::Problem;
    constexpr PluginDefinition::Scope kEngine = PluginDefinition::Scope::Engine;
    constexpr PluginDefinition::Scope kProcess = PluginDefinition::Scope::Process;
    // clang-format off
    const std::vector<Refused> cases{
        {"a choice of a plugin that is not there", [](PluginSet& plugins) {
            plugins.add(makePlugin("test.maps", {"test.Maps"}));
            plugins.choose("test.Maps", "test.missing");
        }, kEngine, Problem::Choice, {"\"test.missing\"", "\"test.Maps\""}},
        {"a choice of a plugin without the service", [](PluginSet& plugins) {
            plugins.add(makePlugin("test.maps", {"test.Maps"}));
            plugins.add(makePlugin("test.audio", {"test.Audio"}));
            plugins.choose("test.Maps", "test.audio");
        }, kEngine, Problem::Choice, {"\"test.audio\"", "\"test.Maps\""}},
        {"a requirement that no plugin provides", [](PluginSet& plugins) {
            plugins.add(makePlugin("test.player", {}, {"test.Music"}));
        }, kEngine, Problem::Missing, {"\"test.player\"", "\"test.Music\""}},
        {"a requirement that a removed plugin provided", [](PluginSet& plugins) {
            plugins.add(makePlugin("test.music", {"test.Music"}));
            plugins.add(makePlugin("test.player", {}, {"test.Music"}));
            plugins.remove("test.music");
        }, kEngine, Problem::Missing, {"\"test.player\"", "\"test.Music\"", "removes \"test.music\""}},
        {"plugins that require one another", [](PluginSet& plugins) {
            plugins.add(makePlugin("test.first", {"test.First"}, {"test.Second"}));
            plugins.add(makePlugin("test.second", {"test.Second"}, {"test.First"}));
        }, kEngine, Problem::Cycle, {"\"test.first\" and \"test.second\""}},
        {"a plugin of the process in the set of an engine", [](PluginSet& plugins) {
            plugins.add(makePlugin("test.store", {}, {}, kProcess));
        }, kEngine, Problem::Scope, {"\"test.store\"", "belongs to the process"}},
        {"a plugin of an engine in the set of the process", [](PluginSet& plugins) {
            plugins.add(makePlugin("test.ui"));
        }, kProcess, Problem::Scope, {"\"test.ui\"", "starts with each engine"}},
        {"a plugin of the process that requires the service of a plugin of an engine", [](PluginSet& plugins) {
            plugins.add(makePlugin("test.store", {}, {"test.Ui"}, kProcess));
            plugins.add(makePlugin("test.ui", {"test.Ui"}));
        }, kProcess, Problem::EngineService, {"\"test.store\"", "\"test.ui\"", "\"test.Ui\""}},
        {"a plugin of the process that requires a service of each engine", [](PluginSet& plugins) {
            plugins.add(makePlugin("test.store", {}, {"haylen.core.Types"}, kProcess));
        }, kProcess, Problem::EngineService, {"\"test.store\"", "\"haylen.core.Types\"", "each engine provides"}},
        {"a plugin of the process that wraps a service of each engine", [](PluginSet& plugins) {
            plugins.add(makeWrapper("haylen.core.StageHooks", kProcess));
        }, kProcess, Problem::EngineService, {"\"test.wrapper\"", "\"haylen.core.StageHooks\"", "each engine provides"}},
        {"a wrapper of a service that no plugin provides", [](PluginSet& plugins) {
            plugins.add(makeWrapper("test.Maps", kEngine));
        }, kEngine, Problem::Missing, {"\"test.wrapper\"", "\"test.Maps\""}},
        {"a plugin of an engine that provides a service of the process", [](PluginSet& plugins) {
            plugins.add(kOtherId, &PluginSetTest::enterWithTheClipboard);
        }, kEngine, Problem::ProcessService, {"\"test.other\"", "provides the service \"haylen.platform.Clipboard\"", "from a plugin of the process"}},
        {"a hook of a stage that does not exist", [](PluginSet& plugins) {
            plugins.add(makeHooked(false));
        }, kEngine, Problem::Stage, {"\"test.hooked\"", "\"haylen.stage.paint\""}},
        {"a hook of a launch phase in a plugin of an engine", [](PluginSet& plugins) {
            plugins.add(makeHooked(true));
        }, kEngine, Problem::Stage, {"\"test.hooked\"", "only plugins of the process"}},
    };
    // clang-format on
    for (const Refused& refused : cases) {
        SCOPED_TRACE(refused.name);
        PluginSet filled(kernel);
        refused.fill(filled);
        expectProblem(filled, refused.scope, refused.problem, refused.texts);
    }
}

// The engine takes the clipboard from the process, so a plugin of the process gives it to every engine.
TEST_F(PluginSetTest, TakesAServiceOfTheProcessFromAPluginOfTheProcess) {
    set.add(makePlugin("test.clipboard", {"haylen.platform.Clipboard"}, {}, PluginDefinition::Scope::Process));
    EXPECT_NO_THROW(set.check(PluginDefinition::Scope::Process));
}

TEST_F(PluginSetTest, TakesARequiredServiceOfAPluginOrOfTheEngineItself) {
    set.add(makePlugin("test.player", {}, {"test.Music"}));
    set.add(makePlugin("test.music", {"test.Music"}));
    set.add(makePlugin("test.inspector", {}, {"haylen.core.Types"}));
    EXPECT_NO_THROW(set.check(PluginDefinition::Scope::Engine));
}

TEST_F(PluginSetTest, ReadsTheSectionsOfItsPlugins) {
    // clang-format off
    set.add(std::make_unique<test::DefinedPlugin>([](PluginDefinition& definition) {
        definition.setId("test.maps");
        definition.readSection("maps");
    }));
    // clang-format on
    EXPECT_EQ(set.getConfigSections(), (std::vector<std::string_view>{"maps"}));
}

} // namespace haylen::core
