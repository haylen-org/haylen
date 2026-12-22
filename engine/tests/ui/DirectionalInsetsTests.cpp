#include <gtest/gtest.h>

#include <exception>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/layout/DirectionalInsets.hpp"
#include "support/EngineFixture.hpp"
#include "ui/components/BuiltInComponents.hpp"

namespace haylen::ui {

class DirectionalInsetsTest : public ::testing::Test {
  protected:
    DirectionalInsetsTest() {
        BuiltInComponents::registerAll(registry);
    }

    // The value of a property of the node "box" of a GUI built from the tree, as the GUI writes it back.
    [[nodiscard]] core::Json readBack(const std::string& tree, std::string_view property) const {
        const Gui gui(registry, core::Json::parse(tree));
        const std::optional<core::Json> properties = gui.getProperties("box");
        if (!properties) {
            throw std::logic_error("The tree has no node \"box\".");
        }

        return properties->at(std::string(property));
    }

    // The message a tree fails to build with, empty when it builds.
    [[nodiscard]] std::string captureError(const std::string& tree) const {
        try {
            static_cast<void>(Gui(registry, core::Json::parse(tree)));
        } catch (const std::exception& error) {
            return error.what();
        }

        return {};
    }

    test::EngineFixture fixture;
    core::TypeRegistry types;
    ComponentRegistry registry{types, fixture.engine().getAssets()};
};

// Logical sides swap in a right to left direction, physical sides never do, and a side that is not set is zero.
TEST_F(DirectionalInsetsTest, ResolvesLogicalSidesByTheDirection) {
    const DirectionalInsets logical = DirectionalInsets::fromSides(4.0F, std::nullopt, 10.0F, 2.0F, true);
    EXPECT_EQ(logical.resolve(false), (math::Insets{.left = 10.0F, .top = 4.0F, .right = 2.0F, .bottom = 0.0F}));
    EXPECT_EQ(logical.resolve(true), (math::Insets{.left = 2.0F, .top = 4.0F, .right = 10.0F, .bottom = 0.0F}));
    EXPECT_FALSE(logical.resolveSides(true).bottom.has_value());
    EXPECT_EQ(logical.getHorizontal(), 12.0F);
    EXPECT_EQ(logical.getVertical(), 4.0F);

    const DirectionalInsets physical = DirectionalInsets::physical({.left = 10.0F, .top = 1.0F, .right = 2.0F, .bottom = 3.0F});
    EXPECT_EQ(physical.resolve(true), physical.resolve(false));
    EXPECT_EQ(physical.resolve(true), (math::Insets{.left = 10.0F, .top = 1.0F, .right = 2.0F, .bottom = 3.0F}));
}

// A side property reads back in the form it was given: numbers as the four physical sides from the top clockwise, and an object with logical or partial sides as the sides it sets.
TEST_F(DirectionalInsetsTest, WritesSidesBackInTheirForm) {
    EXPECT_EQ(readBack(R"({"kind": "column", "id": "box", "padding": 5})", "padding"), core::Json::array({5.0, 5.0, 5.0, 5.0}));
    EXPECT_EQ(readBack(R"({"kind": "column", "id": "box", "padding": [4, 8]})", "padding"), core::Json::array({4.0, 8.0, 4.0, 8.0}));
    EXPECT_EQ(readBack(R"({"kind": "column", "id": "box", "padding": [1, 2, 3, 4]})", "padding"), core::Json::array({1.0, 2.0, 3.0, 4.0}));
    EXPECT_EQ(readBack(R"({"kind": "column", "id": "box", "padding": {"top": 1, "right": 2, "bottom": 3, "left": 4}})", "padding"), core::Json::array({1.0, 2.0, 3.0, 4.0}));
    EXPECT_EQ(readBack(R"({"kind": "column", "id": "box", "padding": {"start": 12, "vertical": 4}})", "padding"), (core::Json{{"top", 4.0}, {"bottom", 4.0}, {"start", 12.0}}));

    // A side of its own overrides the axis that holds it.
    EXPECT_EQ(readBack(R"({"kind": "column", "id": "box", "padding": {"horizontal": 6, "end": 2}})", "padding"), (core::Json{{"start", 6.0}, {"end", 2.0}}));
    EXPECT_EQ(readBack(R"({"kind": "label", "id": "box", "margin": {"end": 8}})", "margin"), (core::Json{{"end", 8.0}}));

    // An inset may reach past the sides of its container.
    EXPECT_EQ(readBack(R"({"kind": "spacer", "id": "box", "position": "absolute", "inset": {"top": -5, "start": 3}})", "inset"), (core::Json{{"top", -5.0}, {"start", 3.0}}));
}

// Sides in another form fail with a sentence that names the property and the forms it takes.
TEST_F(DirectionalInsetsTest, RefusesSidesInAnotherForm) {
    EXPECT_NE(captureError(R"({"kind": "column", "padding": [1, 2, 3]})").find(R"(The property "padding" of a "column" must be one, two or four non-negative numbers, or an object of sides such as "top" and "start".)"), std::string::npos);
    EXPECT_NE(captureError(R"({"kind": "column", "padding": {"left": 1, "start": 2}})").find(R"(The property "padding" of a "column" takes either "left" and "right" or "start" and "end", never both.)"), std::string::npos);
    EXPECT_NE(captureError(R"({"kind": "column", "padding": {"middle": 1}})").find(R"(The property "padding" of a "column" has no side "middle", and takes "top", "bottom", "left", "right", "start", "end", "horizontal" and "vertical".)"), std::string::npos);
    EXPECT_NE(captureError(R"({"kind": "column", "padding": {"top": -1}})").find(R"(The property "padding" of a "column" must hold a non-negative number for each side.)"), std::string::npos);
    EXPECT_NE(captureError(R"({"kind": "spacer", "position": "absolute", "inset": "wide"})").find(R"(The property "inset" of a "spacer" must be one, two or four numbers, or an object of sides such as "top" and "start".)"), std::string::npos);
    EXPECT_EQ(captureError(R"({"kind": "spacer", "position": "absolute", "inset": [-4, 2]})"), "");
}

} // namespace haylen::ui
