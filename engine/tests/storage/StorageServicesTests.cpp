#include <gtest/gtest.h>

#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/storage/Preferences.hpp"
#include "haylen/storage/PreferencesClient.hpp"
#include "haylen/storage/ResumeStoreClient.hpp"
#include "haylen/storage/ResumeStoreProvider.hpp"
#include "haylen/storage/SettingsSectionProvider.hpp"
#include "haylen/storage/SettingsSectionsClient.hpp"
#include "haylen/storage/SettingsStore.hpp"
#include "haylen/storage/StoragePlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::storage {

// Plugins of every language reach the preferences, the sections of the settings and the resume store through the services of the contract, and a plugin replaces the resume store of the engine.
class StorageServicesTest : public ::testing::Test {
  protected:
    // A resume store that keeps its sections in memory, as one that keeps them in the storage of a platform does.
    class MemoryStore final : public ResumeStoreProvider {
      public:
        void keep(std::string_view section, std::string_view value) override {
            kept.insert_or_assign(std::string(section), std::string(value));
        }

        [[nodiscard]] ResumeStoreClient::Restored getRestored(std::string_view section) override {
            const auto found = kept.find(section);
            if (found == kept.end()) {
                return {};
            }

            return {.value = found->second, .age = 3.0};
        }

        std::map<std::string, std::string, std::less<>> kept;
    };

    class MemoryStorePlugin final : public core::Plugin {
      public:
        explicit MemoryStorePlugin(MemoryStore& provided) : store(provided) {}

        void define(core::PluginDefinition& definition) override {
            definition.setId("test.memory-store");
            definition.setName("Memory store");
            definition.provide(ResumeStoreClient::kName, store.getObject());
        }

      private:
        MemoryStore& store;
    };

    // A section of the settings of a plugin, which keeps its level next to what the preferences hold under its key.
    class LevelSection final : public SettingsSectionProvider {
      public:
        [[nodiscard]] std::string_view capture(std::string_view stored) override {
            core::Json value = core::Json::parse(stored);
            value["level"] = level;
            captured = value.dump();
            return captured;
        }

        void apply(std::string_view stored) override {
            applied = core::Json::parse(stored);
        }

        int level = 3;
        std::string captured;
        core::Json applied;
    };

    // A section that captures a list where the preferences keep an object.
    class ListSection final : public SettingsSectionProvider {
      public:
        [[nodiscard]] std::string_view capture(std::string_view) override {
            return "[1, 2]";
        }

        void apply(std::string_view) override {}
    };

    [[nodiscard]] Preferences& getPreferences() {
        return fixture.engine().getService<StoragePlugin>().getPreferences();
    }

    MemoryStore store;
    // clang-format off
    test::EngineFixture fixture{{{"haylen.json", R"({"name": "Services", "identifier": "com.haylen.app.services"})"}}, std::make_unique<test::TestApplication>(nullptr, [this](core::PluginSet& set) {
        set.add(std::make_unique<MemoryStorePlugin>(store));
        set.choose(ResumeStoreClient::kName, "test.memory-store");
    })};
    // clang-format on
};

// The navigation and the scripts keep their state through whichever plugin provides the resume store, so the store of the engine writes no file of its own.
TEST_F(StorageServicesTest, KeepsTheResumeStateInThePluginThatReplacesTheStore) {
    fixture.frames(1);
    const auto resume = fixture.engine().getClient<ResumeStoreClient>();
    resume.keep("navigation", R"({"tab": "home"})");
    EXPECT_EQ(store.kept.at("navigation"), R"({"tab": "home"})");
    EXPECT_EQ(resume.getRestored("navigation").value, R"({"tab": "home"})");
    EXPECT_TRUE(resume.getRestored("app").value.empty());

    fixture.engine().handleEvent({.type = platform::Event::Type::Suspended});
    EXPECT_EQ(fixture.engine().getStorage().drain(), nullptr);
    EXPECT_FALSE(fixture.engine().getStorage().exists("resume/navigation.json"));
}

// A plugin keeps its settings in a section that it adds under its owner, which the settings capture and apply with those of the engine until the owner ends.
TEST_F(StorageServicesTest, CapturesAndAppliesTheSectionThatAPluginAdds) {
    fixture.frames(1);
    const auto lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const auto sections = fixture.engine().getClient<SettingsSectionsClient>();
    SettingsStore& settings = fixture.engine().getService<SettingsStore>();
    const HaylenOwner owner = lifetimes.create({});
    LevelSection section;
    const HaylenHandle handle = sections.add("levels", section.getClient(), owner);

    getPreferences().set("levels.name", "forest");
    settings.capture(getPreferences());
    EXPECT_EQ(getPreferences().get("levels"), core::Json::parse(R"({"level": 3, "name": "forest"})"));
    settings.apply(getPreferences());
    EXPECT_EQ(section.applied, core::Json::parse(R"({"level": 3, "name": "forest"})"));

    lifetimes.end(owner);
    section.level = 7;
    settings.capture(getPreferences());
    EXPECT_EQ(getPreferences().get("levels.level"), 3);
    EXPECT_THROW(sections.remove(handle), core::ContractError);
}

// A section that captures text that is no JSON object fails the capture with the key it was added under, before the preferences change.
TEST_F(StorageServicesTest, RefusesASectionThatCapturesNoObject) {
    fixture.frames(1);
    ListSection section;
    const auto sections = fixture.engine().getClient<SettingsSectionsClient>();
    std::ignore = sections.add("list", section.getClient(), 0);
    try {
        fixture.engine().getService<SettingsStore>().capture(getPreferences());
        FAIL() << "The capture took a section that is not an object.";
    } catch (const std::exception& error) {
        EXPECT_STREQ(error.what(), "The text that the settings section \"list\" captured is not a JSON object.");
    }
}

// The preferences of the app reach a plugin as JSON text, and a value that is not JSON is refused with the key it was meant for.
TEST_F(StorageServicesTest, ReadsAndWritesThePreferencesAsJsonText) {
    fixture.frames(1);
    const auto preferences = fixture.engine().getClient<PreferencesClient>();
    preferences.set("audio.volume", "0.5");
    EXPECT_EQ(getPreferences().get("audio.volume"), 0.5);
    EXPECT_EQ(preferences.get("audio"), R"({"volume":0.5})");
    EXPECT_TRUE(preferences.remove("audio.volume"));
    EXPECT_FALSE(preferences.remove("audio.volume"));

    try {
        preferences.set("name", "{");
        FAIL() << "The preferences took text that is not JSON.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
        EXPECT_NE(std::string_view(error.what()).find("The value of the preference \"name\""), std::string_view::npos) << error.what();
    }
}

} // namespace haylen::storage
