#include <gtest/gtest.h>

#include <stdexcept>
#include <string_view>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/tools/PropertyEditors.hpp"
#include "support/StudioFixture.hpp"

namespace haylen::ui {

class PropertyEditorsServiceTest : public ::testing::Test {
  protected:
    static constexpr PropertyEditors::Field kGain{.name = "gain", .type = "number"};

    [[nodiscard]] std::string_view findCell(const core::Variant& value) {
        const PropertyEditors::Found found = getEditors().find(kGain, value);
        return found.editor->cell.at("kind").get_ref<const std::string&>();
    }

    [[nodiscard]] PropertyEditors& getEditors() {
        return fixture.engine().getService<Ui>().getComponents().getPropertyEditors();
    }

    test::StudioFixture fixture;
};

TEST_F(PropertyEditorsServiceTest, EditsAPropertyWithTheEditorOfAPluginInCWhileItsOwnerLasts) {
    const core::Variant gain = core::Variant::fromNumber(0.5);
    const PropertyEditors::Found found = getEditors().find(kGain, gain);
    EXPECT_EQ(found.editor->cell, core::Json::parse(R"({"kind": "slider", "max": 100.0, "bind": {"value": "percent"}})"));

    core::Json fields = core::Json::object();
    found.editor->show(kGain, gain, fields);
    EXPECT_EQ(fields.at("percent"), 50.0);
    EXPECT_EQ(found.editor->read(kGain, gain, "percent", 25.0), core::Variant::fromNumber(0.25));
    EXPECT_THROW(static_cast<void>(found.editor->read(kGain, gain, "percent", "loud")), std::invalid_argument);

    EXPECT_EQ(findCell(core::Variant::fromString("loud")), "haylen.textField");
    fixture.retire();
    EXPECT_NE(findCell(gain), "slider");
}

} // namespace haylen::ui
