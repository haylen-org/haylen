#include <gtest/gtest.h>

#include <memory>

#include "LockerPlugin.h"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/storage/PreferencesClient.hpp"
#include "haylen/storage/SettingsSectionsClient.hpp"
#include "haylen/storage/StoragePlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::storage {

// An app whose preferences live in a plugin of C, which the app chose over those of the engine.
class PreferencesReplacementTest : public ::testing::Test {
  protected:
    // clang-format off
    test::EngineFixture fixture{{{"haylen.json", R"({"name": "Locker", "identifier": "com.haylen.app.locker"})"}}, std::make_unique<test::TestApplication>(nullptr, [](core::PluginSet& set) {
        set.add("c-locker", &haylen_plugin_c_locker);
        set.choose(PreferencesClient::kName, "c-locker");
    })};
    // clang-format on
};

// The sections of the engine reach the preferences through the service that the app chose, so the plugin keeps the volumes next to what the scripts set, and the preferences of the engine stay empty.
TEST_F(PreferencesReplacementTest, KeepsTheSettingsOfTheEngine) {
    fixture.frames(1);
    core::Engine& engine = fixture.engine();
    const auto preferences = engine.getClient<PreferencesClient>();
    const auto sections = engine.getClient<SettingsSectionsClient>();
    audio::Mixer& mixer = engine.getService<audio::Audio>().getMixer();

    mixer.setBusVolume(audio::Mixer::kMusic, 0.25F);
    sections.capture();
    EXPECT_EQ(core::Json::parse(preferences.get("haylen.audio")).at("volume").at("music"), 0.25);
    EXPECT_TRUE(preferences.isDirty());
    EXPECT_FALSE(engine.getService<StoragePlugin>().getPreferences().isDirty());

    preferences.set("haylen.audio", R"({"volume": {"music": 0.5}})");
    sections.apply();
    EXPECT_EQ(mixer.getBusVolume(audio::Mixer::kMusic), 0.5F);
}

} // namespace haylen::storage
