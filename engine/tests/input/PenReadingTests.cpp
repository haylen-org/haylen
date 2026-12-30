#include <gtest/gtest.h>

#include <memory>

#include "QuillPlugin.h"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Pen.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::input {

// A plugin of C follows a pen with its filter of the input and with its layer of the UI, which both get what the pen reports.
class PenReadingTest : public ::testing::Test {
  protected:
    static void expectPen(const TestQuillReading& reading, bool hovering) {
        EXPECT_TRUE(reading.fromPen);
        EXPECT_EQ(reading.hovering, hovering);
        EXPECT_EQ(reading.pressure, kPen.pressure);
        EXPECT_EQ(reading.tilt.x, kPen.tilt.x);
        EXPECT_EQ(reading.tilt.y, kPen.tilt.y);
        EXPECT_EQ(reading.rotation, kPen.rotation);
    }

    [[nodiscard]] HaylenObject findQuill() {
        return fixture.engine().findObject(core::Names::intern(TEST_QUILL_SERVICE));
    }
    [[nodiscard]] TestQuillReading getFiltered() {
        const HaylenObject quill = findQuill();
        return static_cast<const TestQuillTable*>(quill.table)->getFiltered(quill.self);
    }
    [[nodiscard]] TestQuillReading getLayered() {
        const HaylenObject quill = findQuill();
        return static_cast<const TestQuillTable*>(quill.table)->getLayered(quill.self);
    }

    // Hands the engine an event and plays the frames in which the UI hears it.
    void play(const platform::Event& event) {
        fixture.engine().handleEvent(event);
        fixture.frames(2);
    }

    static constexpr platform::Pen kPen{.pressure = 0.75F, .tilt = {0.25F, -0.5F}, .rotation = 1.5F};

    // clang-format off
    test::EngineFixture fixture{{{"haylen.json", R"({"name": "Quill", "identifier": "com.haylen.app.quill"})"}}, std::make_unique<test::TestApplication>(nullptr, [](core::PluginSet& set) {
        set.add("c-quill", &haylen_plugin_c_quill);
    })};
    // clang-format on
};

TEST_F(PenReadingTest, APluginOfCReadsAPenThatHovers) {
    fixture.frames(2);
    play({.type = platform::Event::Type::MouseMove, .fromPen = true, .pen = kPen, .position = {40.0F, 40.0F}});
    expectPen(getFiltered(), false);
    expectPen(getLayered(), true);
}

TEST_F(PenReadingTest, APluginOfCReadsAPenThatTouchesTheScreenAndNoPenInAFinger) {
    fixture.frames(2);
    platform::Event event{.type = platform::Event::Type::TouchBegan, .touchCount = 1};
    event.touches[0] = {.id = 3, .position = {40.0F, 40.0F}, .changed = true, .fromPen = true, .pen = kPen};
    play(event);
    expectPen(getFiltered(), false);
    expectPen(getLayered(), false);

    event.type = platform::Event::Type::TouchEnded;
    play(event);
    event.type = platform::Event::Type::TouchBegan;
    event.touches[0] = {.id = 4, .position = {40.0F, 40.0F}, .changed = true};
    play(event);
    EXPECT_FALSE(getFiltered().fromPen);
    EXPECT_EQ(getFiltered().pressure, 0.0F);
    EXPECT_FALSE(getLayered().fromPen);
}

} // namespace haylen::input
