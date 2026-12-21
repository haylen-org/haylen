#include <gtest/gtest.h>

#include <functional>
#include <string_view>

#include "core/VariantJson.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/GuisClient.hpp"
#include "haylen/ui/NavigationClient.hpp"
#include "haylen/ui/ThemesClient.hpp"
#include "haylen/ui/UiPlugin.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class UiServicesTest : public ::testing::Test, public test::UiFixture {
  protected:
    void SetUp() override {
        guis = GuisClient(getEngine().findObject(core::Names::intern(GuisClient::kName)));
        themes = ThemesClient(getEngine().findObject(core::Names::intern(ThemesClient::kName)));
        navigation = NavigationClient(getEngine().findObject(core::Names::intern(NavigationClient::kName)));
    }

    [[nodiscard]] static core::Variant toVariant(std::string_view json) {
        return core::VariantJson::fromJson(core::Json::parse(json));
    }

    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    GuisClient guis;
    ThemesClient themes;
    NavigationClient navigation;
};

// A plugin mounts a GUI from a tree of nodes, sets the properties of a node, reads where it lies and unmounts it, after which its handle is stale.
TEST_F(UiServicesTest, MountsAGuiFromATreeAndUnmountsIt) {
    const std::uint32_t before = guis.getCount();
    const core::Variant tree = toVariant(R"({"kind": "column", "children": [{"kind": "spacer", "id": "gap", "width": 40, "height": 30}]})");
    const HaylenHandle gui = guis.mount(tree, {.placement = Placement::Screen, .layer = 2, .owner = 0});
    frames();
    EXPECT_EQ(guis.getCount(), before + 1);
    EXPECT_EQ(guis.getBounds(gui, "gap").height, 30.0F);

    guis.set(gui, "gap", toVariant(R"({"height": 50})"));
    frames();
    EXPECT_EQ(guis.getBounds(gui, "gap").height, 50.0F);
    EXPECT_EQ(resultOf([&] { guis.set(gui, "missing", toVariant(R"({"height": 50})")); }), HAYLEN_RESULT_NOT_FOUND);

    guis.unmount(gui);
    EXPECT_EQ(guis.getCount(), before);
    EXPECT_EQ(resultOf([&] { static_cast<void>(guis.getBounds(gui, "gap")); }), HAYLEN_RESULT_STALE);
}

// A tree that the UI refuses fails as invalid, such as a kind that no plugin added or a GUI of the region placement, which only the navigation mounts.
TEST_F(UiServicesTest, RefusesATreeThatTheUiCannotMount) {
    EXPECT_EQ(resultOf([&] { static_cast<void>(guis.mount(toVariant(R"({"kind": "unknownKind"})"), {.placement = Placement::Safe, .layer = 0, .owner = 0})); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(guis.mount(toVariant(R"({"kind": "column"})"), {.placement = Placement::Region, .layer = 0, .owner = 0})); }), HAYLEN_RESULT_INVALID);
}

// The theme on screen changes by name, and a name that the UI does not know fails without changing it.
TEST_F(UiServicesTest, PutsAThemeOnScreenByName) {
    themes.setActive("light", {.seconds = 0.0F});
    EXPECT_EQ(themes.getActive(), "light");
    EXPECT_EQ(getUi().getThemeName(), "light");
    EXPECT_FALSE(themes.isMoving());

    EXPECT_EQ(resultOf([&] { themes.setActive("missing", {.seconds = 0.0F}); }), HAYLEN_RESULT_NOT_FOUND);
    EXPECT_EQ(resultOf([&] { themes.setActive("dark", {.seconds = -1.0F}); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(themes.getActive(), "light");
}

// The navigation shows a message that a plugin describes and refuses one without a text, while an app without screens has nowhere to go back to.
TEST_F(UiServicesTest, ShowsAMessageAndGoesBackThroughTheNavigation) {
    EXPECT_FALSE(navigation.canGoBack());
    EXPECT_FALSE(navigation.goBack());

    navigation.showMessage(toVariant(R"({"text": "Saved."})"));
    EXPECT_EQ(getUi().getNavigation().getMessages().size(), 1U);
    EXPECT_EQ(resultOf([&] { navigation.showMessage(toVariant(R"({"style": "toast"})")); }), HAYLEN_RESULT_INVALID);
}

} // namespace haylen::ui
