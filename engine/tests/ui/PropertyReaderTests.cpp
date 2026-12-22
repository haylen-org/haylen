#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "ui/components/BuiltInComponents.hpp"

namespace haylen::ui {

class PropertyReaderTest : public ::testing::Test {
  protected:
    PropertyReaderTest() {
        BuiltInComponents::registerAll(registry);
    }

    test::EngineFixture fixture;
    core::TypeRegistry types;
    ComponentRegistry registry{types, fixture.engine().getAssets()};
};

TEST_F(PropertyReaderTest, AppliesNewValuesUnderTheSameKeysWithoutAllocating) {
    // A cell of a collection applies the values of item after item under the same keys, so once a node has room for them another set of values allocates nothing.
    const std::unique_ptr<Component> label = registry.create("label");
    const core::Json first{{"text", "Crate 00001 on the first shelf"}, {"outlineWidth", 1}, {"wrap", true}};
    const core::Json second{{"text", "Crate 00002 on the third shelf"}, {"outlineWidth", 2.5}, {"wrap", false}};
    static_cast<void>(label->apply(first));

    const test::AllocationTracker tracker;
    static_cast<void>(label->apply(second));
    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(label->getProperties().at("text"), "Crate 00002 on the third shelf");
}

TEST_F(PropertyReaderTest, NamesAKeyThatNoReadUsed) {
    const std::unique_ptr<Component> label = registry.create("label");
    static_cast<void>(label->apply({{"text", "Crate"}}));

    try {
        static_cast<void>(label->apply({{"text", "Crate"}, {"colour", "#FF2E7D32"}}));
        FAIL() << "A key that no property reads must fail.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The property \"colour\" of a \"label\" does not exist.");
    }
}

} // namespace haylen::ui
