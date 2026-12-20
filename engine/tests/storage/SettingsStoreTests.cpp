#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <tuple>

#include "haylen/core/Connection.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/storage/Preferences.hpp"
#include "haylen/storage/SettingsStore.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::storage {

// Each subsystem keeps its settings in a section of its own, so the storage knows none of them.
class SettingsStoreTest : public ::testing::Test {
  protected:
    // The section of a subsystem that the engine does not know, which keeps the field of view of a camera.
    [[nodiscard]] SettingsStore::Section cameraSection() {
        // clang-format off
        return {
            .capture = [this](core::Json stored) {
                stored["fieldOfView"] = fieldOfView;
                return stored;
            },
            .apply = [this](const core::Json& stored) {
                const core::Json value = SettingsStore::readField(stored, "camera", "fieldOfView", core::Json::value_t::number_float);
                if (!value.is_null()) {
                    fieldOfView = value.get<double>();
                }
            },
        };
        // clang-format on
    }

    test::TemporaryDirectory directory;
    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    UserStorage storage{jobs, directory.getPath()};
    Preferences preferences{storage};
    SettingsStore settings;
    double fieldOfView = 60.0;
};

TEST_F(SettingsStoreTest, KeepsTheSectionOfANewSubsystemWithTheKeysOfTheApp) {
    const core::Connection camera = settings.add("camera", cameraSection());
    preferences.set("camera.shake", true);
    fieldOfView = 75.0;
    settings.capture(preferences);
    preferences.save();

    Preferences stored(storage);
    stored.load();
    EXPECT_EQ(stored.get("camera"), (core::Json{{"fieldOfView", 75.0}, {"shake", true}}));

    fieldOfView = 60.0;
    settings.apply(stored);
    EXPECT_EQ(fieldOfView, 75.0);
}

TEST_F(SettingsStoreTest, RefusesASectionThatCannotOwnItsKey) {
    const core::Connection camera = settings.add("camera", cameraSection());
    try {
        std::ignore = settings.add("camera", cameraSection());
        ADD_FAILURE() << "A second section of one key must be refused.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The settings section \"camera\" already exists. Each key of the preferences has one section.");
    }

    EXPECT_THROW(std::ignore = settings.add("", cameraSection()), std::invalid_argument);
    EXPECT_THROW(std::ignore = settings.add("camera.lens", cameraSection()), std::invalid_argument);
    EXPECT_THROW(std::ignore = settings.add("lens", {}), std::invalid_argument);
}

// A section ends with its owner or its connection, so the subsystem that goes takes its settings with it and another one may take the key.
TEST_F(SettingsStoreTest, LetsGoOfASectionWhoseOwnerEnded) {
    core::LifetimeSource owner;
    std::ignore = settings.add("camera", cameraSection(), owner.getLifetime());
    owner.end();
    fieldOfView = 90.0;
    settings.capture(preferences);
    EXPECT_FALSE(preferences.has("camera"));

    core::Connection camera = settings.add("camera", cameraSection());
    camera.disconnect();
    settings.capture(preferences);
    EXPECT_FALSE(preferences.has("camera"));
}

// A stored value of the wrong type stops the capture or the apply before any section runs, with a sentence that names the preference.
TEST_F(SettingsStoreTest, NamesThePreferenceThatHoldsAValueOfTheWrongType) {
    const core::Connection camera = settings.add("camera", cameraSection());
    preferences.set("camera", 5);
    try {
        settings.apply(preferences);
        ADD_FAILURE() << "A section that is not an object must be refused.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The preference \"camera\" has a value of the wrong type. It holds settings of the engine, which are an object.");
    }

    preferences.set("camera", core::Json{{"fieldOfView", "wide"}});
    try {
        settings.apply(preferences);
        ADD_FAILURE() << "A field of the wrong type must be refused.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The preference \"camera.fieldOfView\" has a value of the wrong type.");
    }

    EXPECT_EQ(fieldOfView, 60.0);
}

} // namespace haylen::storage
