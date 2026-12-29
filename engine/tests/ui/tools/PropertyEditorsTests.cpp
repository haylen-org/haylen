#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/ui/CollectionCell.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/tools/PropertyEditors.hpp"
#include "support/ComponentFixture.hpp"
#include "support/Failure.hpp"
#include "ui/components/collections/CellTemplate.hpp"

namespace haylen::ui {

// Finds the editor of every kind of value and of every value of a style, writes values into the fields of its template and reads them back from a field the person changed.
class PropertyEditorsTest : public ::testing::Test, public test::ComponentFixture {
  protected:
    PropertyEditors& getEditors() {
        return getUi().getComponents().getPropertyEditors();
    }

    // Shows a value in the editor of its field and returns the fields, after checking that the template of the editor builds a cell of a collection.
    core::Json show(const PropertyEditors::Field& field, const core::Variant& value) {
        const PropertyEditors::Found found = getEditors().find(field, value);
        const CellTemplate cell(getUi().getComponents(), std::string(found.cellType), {{"template", found.editor->cell}});
        EXPECT_NE(cell.build(), nullptr);

        core::Json fields = core::Json::object();
        found.editor->show(field, value, fields);
        return fields;
    }

    core::Variant read(const PropertyEditors::Field& field, const core::Variant& current, std::string_view changed, const core::Json& value) {
        return getEditors().find(field, current).editor->read(field, current, changed, value);
    }

    // An editor of a plugin that shows a number as text with its unit.
    static PropertyEditors::Editor makeVolume() {
        return {.cell = {{"kind", "label"}, {"bind", {{"text", "value"}}}}, .show = &showVolume, .read = &readVolume, .accepts = &acceptsVolume};
    }
    static void showVolume(const PropertyEditors::Field&, const core::Variant& value, core::Json& fields) {
        fields["value"] = std::to_string(value.getInteger()) + " dB";
    }
    static core::Variant readVolume(const PropertyEditors::Field&, const core::Variant& current, std::string_view, const core::Json&) {
        return current;
    }
    static bool acceptsVolume(const PropertyEditors::Field&, const core::Variant& value) {
        return value.getKind() == core::Variant::Kind::Integer && value.getInteger() <= 0;
    }
};

TEST_F(PropertyEditorsTest, ShowsEveryKindOfValueInAControl) {
    const core::Json flag = show({.name = "visible", .type = "boolean"}, core::Variant::fromBool(true));
    EXPECT_EQ(flag["value"], true);

    const core::Json count = show({.name = "lanes", .type = "integer", .range = core::TypeDescriptor::Range{.min = 1.0, .max = 64.0}}, core::Variant::fromInteger(3));
    EXPECT_EQ(count["value"], 3);
    EXPECT_EQ(count["max"], 64.0);

    const core::Json ranged = show({.name = "speed", .type = "number", .range = core::TypeDescriptor::Range{.min = -10.0, .max = 10.0, .step = 0.5}}, core::Variant::fromNumber(2.5));
    EXPECT_EQ(ranged["ranged"], true);
    EXPECT_EQ(ranged["sliderMin"], -10.0);
    EXPECT_EQ(ranged["step"], 0.5);
    EXPECT_EQ(show({.name = "gap", .type = "number"}, core::Variant::fromNumber(4.0))["ranged"], false);

    const std::vector<std::string> choices{"start", "center", "end"};
    const core::Json choice = show({.name = "align", .type = PropertyEditors::kChoice, .choices = choices}, core::Variant::fromString("center"));
    EXPECT_EQ(choice["value"], "center");
    EXPECT_EQ(choice["choices"].size(), 3U);

    EXPECT_EQ(show({.name = "tint", .type = "color"}, core::Variant::fromColor(math::Color::white()))["value"], "#FFFFFFFF");
    EXPECT_EQ(show({.name = "position", .type = "vec3"}, core::Variant::fromVec3({1.0F, 2.0F, 3.0F}))["z"], 3.0);
    EXPECT_EQ(show({.name = "tags", .type = "list"}, core::Variant::fromList({core::Variant::fromString("fast")}))["value"], "[\"fast\"]");
}

TEST_F(PropertyEditorsTest, ReadsTheValueThatAChangedFieldMakes) {
    EXPECT_EQ(read({.name = "lanes", .type = "integer"}, core::Variant::fromInteger(3), "value", 4.6).getInteger(), 5);
    EXPECT_EQ(read({.name = "align", .type = PropertyEditors::kChoice}, core::Variant::fromString("start"), "value", "end").getString(), "end");

    const core::Variant moved = read({.name = "position", .type = "vec3"}, core::Variant::fromVec3({1.0F, 2.0F, 3.0F}), "y", 7.0);
    EXPECT_EQ(moved.getVec3().y, 7.0F);
    EXPECT_EQ(moved.getVec3().z, 3.0F);

    EXPECT_EQ(read({.name = "tags", .type = "list"}, core::Variant(), "value", "{\"x\": 1}").find("x")->getInteger(), 1);
    EXPECT_THROW(static_cast<void>(read({.name = "tags", .type = "list"}, core::Variant(), "value", "{x")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(read({.name = "tint", .type = "color"}, core::Variant::fromColor(math::Color::white()), "value", "blue-ish")), std::invalid_argument);
}

TEST_F(PropertyEditorsTest, EditsTheValuesOfAStyle) {
    const core::Json paint = show({.name = "background", .type = PropertyEditors::kPaint}, core::Variant::fromString("#FF2E9E62"));
    EXPECT_EQ(paint["isColor"], true);
    EXPECT_EQ(show({.name = "background", .type = PropertyEditors::kPaint}, core::Variant::fromString("accent"))["isColor"], false);
    EXPECT_EQ(read({.name = "background", .type = PropertyEditors::kPaint}, core::Variant::fromString("accent"), "text", "[\"raised\", \"selection\"]").getList().size(), 2U);

    // Two lengths are the vertical and the horizontal sides, and a change writes every side.
    const core::Variant edges = core::Variant::fromList({core::Variant::fromInteger(4), core::Variant::fromString("space.medium")});
    EXPECT_EQ(show({.name = "padding", .type = PropertyEditors::kEdges}, edges)["start"], "space.medium");
    const core::Variant padded = read({.name = "padding", .type = PropertyEditors::kEdges}, edges, "top", "12");
    EXPECT_EQ(padded.find("top")->getNumber(), 12.0);
    EXPECT_EQ(padded.find("bottom")->getNumber(), 4.0);
    EXPECT_EQ(padded.find("end")->getString(), "space.medium");

    // A corner of two radii rounds by an ellipse, and a percentage stays a text.
    const core::Variant rounded = read({.name = "radius", .type = PropertyEditors::kCorners}, core::Variant::fromString("50%"), "topEnd", "8 16");
    EXPECT_EQ(rounded.find("topEnd")->find("y")->getNumber(), 16.0);
    EXPECT_EQ(rounded.find("bottomStart")->getString(), "50%");
    EXPECT_EQ(show({.name = "radius", .type = PropertyEditors::kCorners}, rounded)["topEnd"], "8 16");

    const core::Variant shadow = core::Variant::fromMap({{"y", core::Variant::fromInteger(2)}, {"blur", core::Variant::fromInteger(6)}, {"color", core::Variant::fromString("shadow")}});
    EXPECT_EQ(show({.name = "shadows", .type = PropertyEditors::kShadow}, shadow)["blur"], 6.0);
    EXPECT_EQ(read({.name = "shadows", .type = PropertyEditors::kShadow}, shadow, "inset", true).find("inset")->getBool(), true);
    EXPECT_EQ(read({.name = "shadows", .type = PropertyEditors::kShadow}, shadow, "color", "").find("color"), nullptr);

    const core::Variant border = read({.name = "border", .type = PropertyEditors::kBorder}, core::Variant::fromInteger(2), "style", "dashed");
    EXPECT_EQ(border.find("width")->getInteger(), 2);
    EXPECT_EQ(border.find("style")->getString(), "dashed");
}

// A border with sides of their own is a form that the editor of a border does not show, so it shows as JSON text instead of losing its sides.
TEST_F(PropertyEditorsTest, ShowsAFormThatNoEditorTakesAsText) {
    const core::Variant sides = core::Variant::fromMap({{"top", core::Variant::fromInteger(1)}});
    const PropertyEditors::Found found = getEditors().find({.name = "border", .type = PropertyEditors::kBorder}, sides);
    const PropertyEditors::Found text = getEditors().find({.name = "border", .type = PropertyEditors::kText}, sides);
    EXPECT_EQ(found.cellType, text.cellType);
}

TEST_F(PropertyEditorsTest, TakesTheEditorsOfAPluginUntilTheirOwnerEnds) {
    core::LifetimeSource owner;
    const PropertyEditors::Field volume{.name = "volume", .type = "integer"};
    const std::string_view number = getEditors().find(volume, core::Variant::fromInteger(-6)).cellType;
    const std::uint64_t before = getEditors().getRevision();
    core::Connection registration = getEditors().add({.type = {}, .property = "volume"}, makeVolume(), owner.getLifetime());
    EXPECT_GT(getEditors().getRevision(), before);

    const PropertyEditors::Found found = getEditors().find(volume, core::Variant::fromInteger(-6));
    EXPECT_NE(found.cellType, number);
    EXPECT_EQ(show(volume, core::Variant::fromInteger(-6))["value"], "-6 dB");

    // The editor declines a value it does not show, and the editor of its type shows it.
    EXPECT_EQ(getEditors().find(volume, core::Variant::fromInteger(3)).cellType, number);

    registration.setBlocked(true);
    EXPECT_EQ(getEditors().find(volume, core::Variant::fromInteger(-6)).cellType, number);
    registration.setBlocked(false);

    const std::uint64_t added = getEditors().getRevision();
    owner.end();
    EXPECT_GT(getEditors().getRevision(), added);
    EXPECT_EQ(getEditors().find(volume, core::Variant::fromInteger(-6)).cellType, number);
    EXPECT_FALSE(registration.isConnected());
}

// An editor that adds or removes editors while a lookup asks it keeps the lookup whole.
TEST_F(PropertyEditorsTest, KeepsALookupWholeWhileEditorsComeAndGo) {
    std::vector<core::Connection> added;
    PropertyEditors& editors = getEditors();
    // clang-format off
    PropertyEditors::Editor editor = makeVolume();
    editor.accepts = [&](const PropertyEditors::Field&, const core::Variant&) {
        added.push_back(editors.add({.type = "integer", .property = {}}, makeVolume(), {}));
        added.front().disconnect();
        return false;
    };
    // clang-format on

    added.push_back(editors.add({.type = {}, .property = "volume"}, std::move(editor), {}));
    EXPECT_FALSE(editors.find({.name = "volume", .type = "integer"}, core::Variant::fromInteger(-6)).cellType.empty());
    EXPECT_FALSE(added.front().isConnected());
}

TEST_F(PropertyEditorsTest, RefusesEditorsThatTheToolCannotPlace) {
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(getEditors().add({.type = "integer", .property = "volume"}, makeVolume(), {})); }), "A property editor edits either the values of a type or the values of a property, so give it one of \"type\" and \"property\".");
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(getEditors().add({.type = {}, .property = {}}, makeVolume(), {})); }), "A property editor edits either the values of a type or the values of a property, so give it one of \"type\" and \"property\".");

    PropertyEditors::Editor label = makeVolume();
    label.cell = {{"kind", "label"}, {"bind", {{"text", "label"}}}};
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(getEditors().add({.type = "integer", .property = {}}, std::move(label), {})); }), "The template of a property editor binds the field \"label\", which belongs to the row of the tool around it.");

    PropertyEditors::Editor empty = makeVolume();
    empty.read = {};
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(getEditors().add({.type = "integer", .property = {}}, std::move(empty), {})); }), "A property editor needs the template of its cell, \"show\" and \"read\".");
}

} // namespace haylen::ui
