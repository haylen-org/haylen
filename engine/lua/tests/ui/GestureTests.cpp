#include <gtest/gtest.h>

#include <cstdint>
#include <string>

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::ui {

class UiGestureTest : public ::testing::Test {
  protected:
    void touch(haylen::platform::Event::Type type, std::uint64_t id, haylen::math::Vec2 point) {
        haylen::platform::Event event;
        event.type = type;
        event.touchCount = 1;
        event.touches[0] = {.id = id, .position = fixture.engine().getService<haylen::graphics::Viewport>().toFramebuffer(point), .changed = true};
        fixture.handleEvent(event);
    }

    // The center of the bounds that Lua reports for a node of the GUI `gui`, in design coordinates.
    haylen::math::Vec2 center(const std::string& id) {
        const std::string x = fixture.lua("local b = gui:bounds('" + id + "') return b.x + b.width / 2");
        const std::string y = fixture.lua("local b = gui:bounds('" + id + "') return b.y + b.height / 2");
        return {std::stof(x), std::stof(y)};
    }

    test::LuaFixture fixture;
};

TEST_F(UiGestureTest, HitTestsTheNodesAsTheGuiDrewThem) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        gui = ui.mount(ui.column{id = 'page', width = 600, height = 400,
            ui.button{id = 'save', text = 'Save', width = 160, height = 64},
            ui.panel{id = 'panel', width = 300, height = 200, ui.label{id = 'note', text = 'Note'}},
        })
        function hitAt(id)
            local b = gui:bounds(id)
            local hit = gui:hitTest(b.x + b.width / 2, b.y + b.height / 2)
            return hit and hit.id .. ' ' .. hit.kind or 'nil'
        end
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return hitAt('save') .. ', ' .. hitAt('note')"), "save button, panel panel");

    fixture.runLua("gui:set('save', {pointer = 'none'})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return hitAt('save') .. ' ' .. gui:get('save').pointer"), "nil none");
}

// A finger that drags a scroll past its end moves the scroll around it by the rest.
TEST_F(UiGestureTest, PassesADragPastTheEndOfAScrollToTheScrollAroundIt) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        gui = ui.mount(ui.scroll{id = 'page', width = 600, height = 600, ui.column{id = 'pageContent', gap = 0,
            ui.scroll{id = 'list', width = 400, height = 400, ui.column{id = 'listContent', gap = 0, ui.spacer{height = 500}}},
            ui.spacer{height = 1200},
        }})
        function scrolled(area, content)
            return gui:bounds(area).y - gui:bounds(content).y
        end
    )");
    // clang-format on
    fixture.frames(2);
    const haylen::math::Vec2 start = center("list");
    touch(haylen::platform::Event::Type::TouchBegan, 1, start);
    fixture.frames(1);
    for (int step = 1; step <= 10; ++step) {
        touch(haylen::platform::Event::Type::TouchMoved, 1, start - haylen::math::Vec2{0.0F, 30.0F * static_cast<float>(step)});
        fixture.frames(1);
    }

    EXPECT_EQ(fixture.lua("return math.floor(scrolled('list', 'listContent') + 0.5)"), "100");
    EXPECT_EQ(fixture.lua("local page = scrolled('page', 'pageContent') return page > 100 and page < 200"), "true");

    // The finger rests before it lifts, so nothing flings.
    fixture.frames(20);
    touch(haylen::platform::Event::Type::TouchEnded, 1, start - haylen::math::Vec2{0.0F, 300.0F});
    const std::string resting = fixture.lua("return scrolled('page', 'pageContent')");
    fixture.frames(30);
    EXPECT_EQ(fixture.lua("return scrolled('page', 'pageContent')"), resting);
}

// The finger of a touch stick belongs to the stick until it lifts, which the arena of the finger reports as a claim.
TEST_F(UiGestureTest, ReportsTheDecisionsOfTheGestureArenas) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        gui = ui.mount(ui.row{padding = 40, ui.touchStick{id = 'stick', action = 'move', radius = 100, deadZone = 0}})
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return #ui.gestureDecisions()"), "0");

    const haylen::math::Vec2 stick = center("stick");
    touch(haylen::platform::Event::Type::TouchBegan, 1, stick);
    fixture.frames(1);
    const std::string described = "local all = ui.gestureDecisions() local last = all[#all] return table.concat({last.gesture, last.reason, last.id, last.kind, last.device, tostring(last.pointer)}, ' ')";
    EXPECT_EQ(fixture.lua(described), "claim claimed stick touchStick touch 1");

    touch(haylen::platform::Event::Type::TouchMoved, 1, stick + haylen::math::Vec2{600.0F, 0.0F});
    fixture.frames(1);
    EXPECT_GT(fixture.engine().getService<haylen::input::VirtualInput>().getStick("move").x, 0.9F);
    touch(haylen::platform::Event::Type::TouchEnded, 1, stick + haylen::math::Vec2{600.0F, 0.0F});
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getService<haylen::input::VirtualInput>().getStick("move"), haylen::math::Vec2());
}

} // namespace haylen::lua::ui
