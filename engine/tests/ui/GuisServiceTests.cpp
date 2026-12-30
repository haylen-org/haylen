#include <gtest/gtest.h>

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "PanelPlugin.h"
#include "core/VariantJson.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/test/FakeUiGuiAnchor.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/GuiAnchorClient.hpp"
#include "haylen/ui/GuisClient.hpp"
#include "haylen/ui/Placement.hpp"
#include "haylen/ui/Ui.hpp"
#include "support/EngineFixture.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// A plugin of any language mounts a panel of its own, hears its nodes and changes it while the app runs.
class GuisServiceTest : public ::testing::Test, public test::UiFixture {
  protected:
    GuisServiceTest() : test::UiFixture(std::make_unique<test::EngineFixture>(std::map<std::string, std::string>{}, nullptr, test::EngineFixture::Options{.appPlugins = {{.id = "c-panel", .entry = &haylen_plugin_c_panel}}})) {}

    [[nodiscard]] static core::Variant toVariant(std::string_view json) {
        return core::VariantJson::fromJson(core::Json::parse(json));
    }

    // A listener that writes what it hears as the node, the event and its value, and that holds the log until it is released.
    [[nodiscard]] HaylenCallback record() {
        // clang-format off
        return core::ContractCallback::make<GuisClient::Event>([kept = heard](const GuisClient::Event& event) {
            kept->push_back(std::string(event.node) + ' ' + std::string(event.name) + ' ' + core::VariantJson::toJson(event.value).dump());
        });
        // clang-format on
    }

    [[nodiscard]] std::shared_ptr<Gui> findPanel() {
        std::vector<std::shared_ptr<Gui>> mounted;
        getUi().collectMounted(mounted);
        return mounted.empty() ? nullptr : mounted.front();
    }

    GuisClient guis = getEngine().findClient<GuisClient>();
    std::shared_ptr<std::vector<std::string>> heard = std::make_shared<std::vector<std::string>>();
};

TEST_F(GuisServiceTest, APluginOfCRunsAPanelWithItsButtons) {
    frames(2);
    const std::shared_ptr<Gui> panel = findPanel();
    ASSERT_NE(panel, nullptr);
    EXPECT_EQ(panel->getProperties("status")->at("text"), "Signed out");
    EXPECT_EQ(panel->find("close"), nullptr);

    click(*panel, "signIn");
    EXPECT_EQ(panel->getProperties("status")->at("text"), "Signed in");
    ASSERT_NE(panel->find("close"), nullptr);

    click(*panel, "close");
    EXPECT_EQ(findPanel(), nullptr);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(GuisServiceTest, HearsTheValuesOfItsNodesAndReadsThemBack) {
    const HaylenHandle form = guis.mount(toVariant(R"({"kind": "column", "children": [{"kind": "checkbox", "id": "music", "text": "Music"}, {"kind": "button", "id": "save", "text": "Save"}]})"), {.placement = Placement::Screen, .layer = 1});
    static_cast<void>(guis.listen(form, "music", "change", record(), 0));
    frames(2);

    click(guis.getBounds(form, "music").getCenter());
    EXPECT_EQ(*heard, (std::vector<std::string>{R"(music change {"checked":true})"}));
    EXPECT_TRUE(guis.get(form, "music", "checked").getBool());
}

TEST_F(GuisServiceTest, RefusesAListenerOfAnEventThatNoNodeReports) {
    const HaylenHandle form = guis.mount(toVariant(R"({"kind": "column", "children": [{"kind": "button", "id": "save", "text": "Save"}]})"), {.placement = Placement::Screen, .layer = 1});
    // clang-format off
    const auto refuse = [&](std::string_view node, std::string_view event) {
        try {
            static_cast<void>(guis.listen(form, node, event, record(), 0));
        } catch (const core::ContractError& failure) {
            return std::string(failure.what());
        }

        return std::string();
    };
    // clang-format on
    EXPECT_NE(refuse("save", "clicked").find(R"(The node "save" is a "button", which has no event "clicked". Did you mean "click"?)"), std::string::npos);
    EXPECT_NE(refuse("save", "change").find(R"(The node "save" is a "button", which has no event "change".)"), std::string::npos);
    EXPECT_NE(refuse("", "changed").find(R"(No kind of node has an event "changed". Did you mean "change"?)"), std::string::npos);
    EXPECT_TRUE(refuse("", "change").empty());
}

// An event that a node reports only while somebody listens stops with its last listener and goes on with a node that takes the id of the one before it.
TEST_F(GuisServiceTest, HearsTheHoverOfANodeUntilItsListenersLeave) {
    const core::Variant button = toVariant(R"([{"kind": "button", "id": "save", "text": "Save"}])");
    const HaylenHandle form = guis.mount(toVariant(R"({"kind": "column", "id": "form"})"), {.placement = Placement::Screen, .layer = 1});
    guis.replaceChildren(form, "form", button);
    const core::LifetimesClient lifetimes = getEngine().findClient<core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({});
    guis.listen(form, "save", "hover", record(), owner);
    const HaylenHandle second = guis.listen(form, "save", "hover", record(), 0);
    guis.replaceChildren(form, "form", button);
    frames(2);

    pointer(platform::Event::Type::MouseMove, guis.getBounds(form, "save").getCenter());
    frames(2);
    EXPECT_EQ(heard->size(), 2U);

    lifetimes.end(owner);
    guis.removeListener(second);
    EXPECT_EQ(heard.use_count(), 1);
}

// A listener may remove itself while it runs, and a GUI that unmounts lets go of its listeners.
TEST_F(GuisServiceTest, ReleasesTheListenersOfAGuiThatUnmounts) {
    const HaylenHandle form = guis.mount(toVariant(R"({"kind": "column", "children": [{"kind": "button", "id": "save", "text": "Save"}]})"), {.placement = Placement::Screen, .layer = 1});
    HaylenHandle once = 0;
    int clicks = 0;
    // clang-format off
    once = guis.listen(form, "save", "click", core::ContractCallback::make<GuisClient::Event>([&](const GuisClient::Event&) {
        ++clicks;
        guis.removeListener(once);
    }), 0);
    // clang-format on
    static_cast<void>(guis.listen(form, "", "click", record(), 0));
    frames(2);

    click(guis.getBounds(form, "save").getCenter());
    click(guis.getBounds(form, "save").getCenter());
    EXPECT_EQ(clicks, 1);
    EXPECT_EQ(heard->size(), 2U);

    guis.unmount(form);
    EXPECT_EQ(heard.use_count(), 1);
}

// A plugin places a GUI itself in every frame, and the GUI releases the anchor once it lets it go and also when it refuses it.
TEST_F(GuisServiceTest, AnAnchorOfAPluginPlacesTheGui) {
    const HaylenHandle tag = guis.mount(toVariant(R"({"kind": "button", "id": "tag", "text": "Tag", "width": 100, "height": 40})"), {.placement = Placement::Screen});
    test::FakeUiGuiAnchor anchor;
    int released = 0;
    anchor.answers.locate = [](const GuiAnchorClient::Frame&) { return GuiAnchorClient::Spot{.visible = true, .point = {400.0F, 300.0F}, .pivot = {0.5F, 1.0F}, .scale = 1.0F, .opacity = 1.0F}; };
    anchor.answers.release = [&released] { ++released; };
    guis.setAnchor(tag, anchor.getClient());
    frames(2);
    EXPECT_EQ(guis.getBounds(tag, "tag"), (math::Rect2D{350.0F, 260.0F, 100.0F, 40.0F}));

    guis.clearAnchor(tag);
    EXPECT_EQ(released, 1);
    EXPECT_THROW(guis.setAnchor(tag, GuiAnchorClient()), core::ContractError);
    guis.unmount(tag);
    EXPECT_THROW(guis.setAnchor(tag, anchor.getClient()), core::ContractError);
    EXPECT_EQ(released, 2);
}

TEST_F(GuisServiceTest, FocusesANodeAndHidesTheGui) {
    const HaylenHandle form = guis.mount(toVariant(R"({"kind": "column", "children": [{"kind": "button", "id": "save", "text": "Save"}]})"), {.placement = Placement::Screen, .layer = 1});
    static_cast<void>(guis.listen(form, "save", "focus", record(), 0));
    frames(2);
    guis.command(form, "save", "focus", {});

    // The first frame gives the node the focus, the second one reports it as the node draws and the third one hands the event to the listeners before it draws.
    frames(3);
    EXPECT_EQ(heard->size(), 1U);

    guis.hide(form);
    EXPECT_FALSE(guis.isVisible(form));
    frames(2);
    guis.show(form);
    EXPECT_TRUE(guis.isVisible(form));
}

} // namespace haylen::ui
