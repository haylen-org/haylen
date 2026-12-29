#include <gtest/gtest.h>

#include <functional>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/storage/JsonSettingsSection.hpp"
#include "haylen/storage/Preferences.hpp"
#include "haylen/storage/PreferencesClient.hpp"
#include "haylen/storage/ResumeStoreClient.hpp"
#include "haylen/storage/ResumeStoreProvider.hpp"
#include "haylen/storage/SettingsSectionProvider.hpp"
#include "haylen/storage/SettingsSectionsClient.hpp"
#include "haylen/storage/StoragePlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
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

    // The section of a plugin that the engine does not know, which keeps the field of view of a camera.
    [[nodiscard]] JsonSettingsSection makeCamera() {
        // clang-format off
        return JsonSettingsSection("camera", [this](core::Json stored) {
            stored["fieldOfView"] = fieldOfView;
            return stored;
        }, [this](const core::Json& stored) {
            const core::Json value = JsonSettingsSection::readField(stored, "camera", "fieldOfView", core::Json::value_t::number_float);
            if (!value.is_null()) {
                fieldOfView = value.get<double>();
            }
        });
        // clang-format on
    }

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
    double fieldOfView = 60.0;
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

// A plugin keeps its settings in a section that it adds under its owner, next to the keys of the app that share its prefix, and the section ends with its owner, so the plugin that goes takes its settings with it.
TEST_F(StorageServicesTest, CapturesAndAppliesTheSectionOfAPluginWithTheKeysOfTheApp) {
    fixture.frames(1);
    const auto lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const auto sections = fixture.engine().getClient<SettingsSectionsClient>();
    const HaylenOwner owner = lifetimes.create({});
    JsonSettingsSection camera = makeCamera();
    camera.add(sections, owner);

    getPreferences().set("haylen.camera.shake", true);
    fieldOfView = 75.0;
    sections.capture();
    EXPECT_EQ(getPreferences().get("haylen.camera"), (core::Json{{"fieldOfView", 75.0}, {"shake", true}}));
    fieldOfView = 60.0;
    sections.apply();
    EXPECT_EQ(fieldOfView, 75.0);

    lifetimes.end(owner);
    fieldOfView = 90.0;
    sections.capture();
    EXPECT_EQ(getPreferences().get("haylen.camera.fieldOfView"), 75.0);
    EXPECT_THROW(camera.remove(), core::ContractError);

    JsonSettingsSection next = makeCamera();
    next.add(sections, test::Owners::make(fixture.engine()));
    next.remove();
}

// Applying the settings may change which sections there are, such as a plugin whose settings turn a part of it on or off.
TEST_F(StorageServicesTest, ASectionAddsAndRemovesOthersWhileTheSettingsApply) {
    fixture.frames(1);
    const auto sections = fixture.engine().getClient<SettingsSectionsClient>();
    std::vector<std::string> applied;
    const auto keep = [](core::Json stored) { return stored; };
    JsonSettingsSection added("added", keep, [&applied](const core::Json&) { applied.emplace_back("added"); });
    JsonSettingsSection leaving("leaving", keep, [&applied](const core::Json&) { applied.emplace_back("leaving"); });
    JsonSettingsSection last("last", keep, [&applied](const core::Json&) { applied.emplace_back("last"); });
    // clang-format off
    JsonSettingsSection first("first", keep, [&](const core::Json&) {
        applied.emplace_back("first");
        leaving.remove();
        added.add(sections, test::Owners::make(fixture.engine()));
    });
    // clang-format on
    first.add(sections, test::Owners::make(fixture.engine()));
    leaving.add(sections, test::Owners::make(fixture.engine()));
    last.add(sections, test::Owners::make(fixture.engine()));
    for (const std::string key : {"haylen.first", "haylen.leaving", "haylen.last", "haylen.added"}) {
        getPreferences().set(key, core::Json{{"kept", true}});
    }

    sections.apply();
    EXPECT_EQ(applied, (std::vector<std::string>{"first", "last"}));
    first.remove();
    last.remove();
    added.remove();
}

TEST_F(StorageServicesTest, RefusesASectionThatCannotOwnItsKey) {
    fixture.frames(1);
    const auto sections = fixture.engine().getClient<SettingsSectionsClient>();
    JsonSettingsSection camera = makeCamera();
    camera.add(sections, test::Owners::make(fixture.engine()));
    JsonSettingsSection second = makeCamera();
    try {
        second.add(sections, test::Owners::make(fixture.engine()));
        FAIL() << "A second section of one key must be refused.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
        EXPECT_STREQ(error.what(), "The settings section \"camera\" already exists. Each key has one section.");
    }

    EXPECT_THROW(std::ignore = sections.add("", second.getClient(), test::Owners::make(fixture.engine())), core::ContractError);
    EXPECT_THROW(std::ignore = sections.add("camera.lens", second.getClient(), test::Owners::make(fixture.engine())), core::ContractError);
    EXPECT_THROW(JsonSettingsSection("lens", {}, {}), std::invalid_argument);
    camera.remove();
}

// A stored value of the wrong type stops the capture or the apply before any section runs, with a sentence that names the preference.
TEST_F(StorageServicesTest, NamesThePreferenceThatHoldsAValueOfTheWrongType) {
    fixture.frames(1);
    const auto sections = fixture.engine().getClient<SettingsSectionsClient>();
    JsonSettingsSection camera = makeCamera();
    camera.add(sections, test::Owners::make(fixture.engine()));
    getPreferences().set("haylen.camera", 5);
    try {
        sections.apply();
        FAIL() << "A section that is not an object must be refused.";
    } catch (const core::ContractError& error) {
        EXPECT_STREQ(error.what(), "The preference \"haylen.camera\" has a value of the wrong type. It holds settings of the engine, which are an object.");
    }

    getPreferences().set("haylen.camera", core::Json{{"fieldOfView", "wide"}});
    try {
        sections.apply();
        FAIL() << "A field of the wrong type must be refused.";
    } catch (const core::ContractError& error) {
        EXPECT_STREQ(error.what(), "The preference \"haylen.camera.fieldOfView\" has a value of the wrong type.");
    }

    EXPECT_EQ(fieldOfView, 60.0);
    camera.remove();
}

// A section that captures text that is no JSON object fails the capture with the key of the preferences that keeps it.
TEST_F(StorageServicesTest, RefusesASectionThatCapturesNoObject) {
    fixture.frames(1);
    ListSection section;
    const auto sections = fixture.engine().getClient<SettingsSectionsClient>();
    const HaylenHandle handle = sections.add("list", section.getClient(), test::Owners::make(fixture.engine()));
    try {
        sections.capture();
        FAIL() << "The capture took a section that is not an object.";
    } catch (const core::ContractError& error) {
        EXPECT_STREQ(error.what(), "The text that the settings section \"haylen.list\" captured is not a JSON object.");
    }

    sections.remove(handle);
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

// The module of the preferences reads every part of them through the service, so a plugin that provides it keeps all of them.
TEST_F(StorageServicesTest, SavesLoadsAndClearsThePreferencesThroughTheService) {
    fixture.frames(1);
    const auto preferences = fixture.engine().getClient<PreferencesClient>();
    preferences.set("audio.volume", "0.5");
    EXPECT_TRUE(preferences.has("audio.volume"));
    EXPECT_FALSE(preferences.has("audio.muted"));
    EXPECT_TRUE(preferences.isDirty());
    preferences.save();
    EXPECT_FALSE(preferences.isDirty());

    preferences.set("audio.volume", "0.25");
    preferences.load();
    EXPECT_EQ(preferences.getValues(), R"({"audio":{"volume":0.5}})");

    preferences.clear();
    EXPECT_EQ(preferences.getValues(), "{}");
    EXPECT_FALSE(preferences.has("audio.volume"));
}

} // namespace haylen::storage
