#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "KnobPlugin.h"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/CollectionItems.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/GuisClient.hpp"
#include "haylen/ui/Model.hpp"
#include "haylen/ui/tools/GuiInspector.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "support/RecordedEvent.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// The app hears the control of a plugin of C, whose nodes tell their value with events of their own, as it hears a control of the engine.
class KindEventTest : public ::testing::Test, public test::UiFixture {
  protected:
    KindEventTest() : UiFixture(std::make_unique<test::EngineFixture>(std::map<std::string, std::string>{}, nullptr, test::EngineFixture::Options{.appPlugins = {{.id = "c-knobs", .entry = &haylen_plugin_c_knobs}}})) {}

    [[nodiscard]] HaylenResult emit(const char* event, const char* field) {
        const HaylenObject object = getEngine().findObject(core::Names::intern(TEST_KNOBS_SERVICE));
        return static_cast<const TestKnobsTable*>(object.table)->emit(object.self, event, field, nullptr);
    }

    [[nodiscard]] std::uint32_t countNodes() {
        const HaylenObject object = getEngine().findObject(core::Names::intern(TEST_KNOBS_SERVICE));
        return static_cast<const TestKnobsTable*>(object.table)->countNodes(object.self);
    }
};

TEST_F(KindEventTest, TellsTheValueThatThePersonTurns) {
    const auto model = std::make_shared<Model>(core::Json({{"volume", 0.5}}));
    const std::shared_ptr<Gui> gui = getUi().createGui(core::Json::parse(R"({"kind": "column", "align": "start", "children": [{"kind": "knob", "id": "volume", "bind": {"value": "volume"}, "width": 200, "height": 40}]})"));
    gui->setModel(model);
    getUi().mount(gui);
    frames(2);
    EXPECT_FLOAT_EQ(inspect(getUi()).shapes.back().bounds.width, 100.0F);

    // The person drags from the middle to the end of the knob, which paints the new value and writes it into the field that it binds.
    const math::Rect2D bounds = getBounds(*gui, "volume");
    drag(bounds.getCenter(), {bounds.getRight() + 40.0F, bounds.getCenter().y});
    frames(2);
    EXPECT_GE(countEvents("volume:change"), 1U);
    EXPECT_EQ(findLastEvent("change").value, core::Json({{"value", 1.0}}));
    EXPECT_EQ(countEvents("volume:settle"), 1U);
    EXPECT_EQ(model->getValues()["volume"], 1.0);
    EXPECT_FLOAT_EQ(inspect(getUi()).shapes.back().bounds.width, 200.0F);

    getUi().unmount(*gui);
}

// The keys reach the control through the focus, and a plugin that mounted the GUI hears the event through the contract too.
TEST_F(KindEventTest, ReachesTheListenersOfTheContract) {
    const auto guis = getEngine().getClient<GuisClient>();
    const HaylenHandle gui = guis.mount(core::Variant::fromMap({{"id", core::Variant::fromString("volume")}, {"kind", core::Variant::fromString("knob")}, {"autofocus", core::Variant::fromBool(true)}, {"height", core::Variant::fromInteger(40)}}), {.placement = Placement::Screen});
    std::vector<double> heard;
    // clang-format off
    guis.listen(gui, "volume", "change", core::ContractCallback::make<GuisClient::Event>([&heard](const GuisClient::Event& event) {
        heard.push_back(event.value.find("value")->getNumber());
    }), test::Owners::make(getEngine()));
    // clang-format on
    frames(2);
    key(input::Key::Right);
    key(input::Key::Right);
    frames(2);
    EXPECT_EQ(heard, std::vector<double>({0.25, 0.5}));
    guis.unmount(gui);
}

TEST_F(KindEventTest, TellsAnEventBetweenTwoFramesAndRefusesWhatNoKindNames) {
    const auto gui = mount(R"({"kind": "knob", "id": "volume", "value": 0.75, "height": 40})");
    EXPECT_EQ(emit("settle", "value"), HAYLEN_RESULT_OK);
    frames(1);
    EXPECT_EQ(countEvents("volume:settle"), 1U);
    EXPECT_EQ(findLastEvent("settle").value, core::Json({{"value", 0.75}}));

    EXPECT_EQ(emit("turned", "value"), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(emit("settle", "name"), HAYLEN_RESULT_INVALID);
    getUi().unmount(*gui);
}

// The author of a plugin reads the events of a control in the log of the inspector, next to those of the engine.
TEST_F(KindEventTest, JoinsTheEventLogOfTheInspector) {
    const auto gui = mount(R"({"kind": "knob", "id": "volume", "value": 0.75, "height": 40})");
    GuiInspector& inspector = getUi().getContext().getInspector();
    inspector.setInspecting(true);
    EXPECT_EQ(emit("settle", "value"), HAYLEN_RESULT_OK);
    frames(1);
    const auto logged = std::ranges::find(inspector.getEvents(), "settle", &GuiInspector::Event::name);
    ASSERT_NE(logged, inspector.getEvents().end());
    EXPECT_EQ(logged->kind, "knob");
    EXPECT_EQ(logged->node, "volume");
    EXPECT_EQ(logged->value, core::Json({{"value", 0.75}}));
    inspector.setInspecting(false);
    getUi().unmount(*gui);
}

// The object of a node tells nothing once its kind destroyed it.
TEST_F(KindEventTest, RefusesTheObjectOfANodeThatLeft) {
    auto gui = mount(R"({"kind": "knob", "id": "volume", "height": 40})");
    EXPECT_EQ(countNodes(), 1U);
    getUi().unmount(*gui);
    gui.reset();
    frames(1);
    EXPECT_EQ(countNodes(), 0U);
    EXPECT_EQ(emit("settle", "value"), HAYLEN_RESULT_NOT_FOUND);
}

// A knob in a row of a list tells its events through the list with the item of its row, which takes the value.
TEST_F(KindEventTest, TellsAnEventOfACellThroughItsCollection) {
    const auto gui = mount(R"({"kind": "collection", "id": "mixer", "height": 300, "types": {"row": {"template": {"kind": "knob", "part": "level", "bind": {"value": "level"}, "height": 40}}}})");
    const auto items = std::make_shared<CollectionItems>();
    items->assign({{.id = "drums", .type = "row", .fields = {{"level", 0.25}}}});
    gui->getCollection("mixer").setSource(items);
    frames(3);

    EXPECT_EQ(emit("settle", "value"), HAYLEN_RESULT_OK);
    frames(1);
    const test::RecordedEvent& told = findLastEvent("settle");
    EXPECT_EQ(told.id, "mixer");
    EXPECT_EQ(told.value["part"], "level");
    EXPECT_EQ(told.value["value"], 0.25);
    EXPECT_EQ(told.value["cell"]["item"], "drums");
    getUi().unmount(*gui);
}

} // namespace haylen::ui
