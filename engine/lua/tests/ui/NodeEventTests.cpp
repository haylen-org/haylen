#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/KeyModifiers.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "platform/FileDropRelay.hpp"
#include "platform/SystemStateService.hpp"
#include "runtime/Process.hpp"
#include "support/AllocationTracker.hpp"
#include "support/LuaUiFixture.hpp"
#include "ui/components/buttons/Button.hpp"

namespace haylen::lua::ui {

class NodeEventTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    using Notice = haylen::ui::Component::Notice;

    // Presses a key with the key that the system pairs it with for the clipboard.
    void sendClipboardKey(haylen::input::Key code) {
        const bool mac = getUi().getBackend().getSystem().getInfo().os == haylen::platform::SystemInfo::Os::MacOs;
        const haylen::input::KeyModifiers shortcut = mac ? haylen::input::KeyModifiers{.super = true} : haylen::input::KeyModifiers{.control = true};
        for (const auto type : {haylen::platform::Event::Type::KeyDown, haylen::platform::Event::Type::KeyUp}) {
            getEngine().handleEvent({.type = type, .key = code, .modifiers = shortcut});
        }

        frames(3);
    }
};

// The keys and actions that a node names reach its handlers from the control with the focus inside it.
TEST_F(NodeEventTest, HandsTheKeysAndActionsOfANodeToLua) {
    // clang-format off
    getFixture().lua(R"(
        local ui = require('haylen.ui')
        heard = {}
        page = ui.mount(ui.column{id = 'panel', keys = {'f2'}, actions = {'uiMenu'},
            onKey = function(event) heard[#heard + 1] = event.key .. ':' .. tostring(event.down) end,
            onAction = function(event) heard[#heard + 1] = event.action .. ':' .. tostring(event.down) end,
            ui.button{id = 'save', text = 'Save', autofocus = true},
        }, {placement = 'screen'})
    )");
    // clang-format on
    frames(2);
    key(haylen::input::Key::F2);
    key(haylen::input::Key::Menu);
    EXPECT_EQ(getFixture().lua("return table.concat(heard, ' ')"), "f2:true f2:false uiMenu:true uiMenu:false");
    EXPECT_EQ(getFixture().lua("return table.concat(page:get('panel').keys, ' ')"), "f2");
}

// A node hears the keys of the clipboard from the focus inside it, a paste with its text, and a field tells the characters that it does not take.
TEST_F(NodeEventTest, HandsTheClipboardAndRefusedCharactersToLua) {
    // clang-format off
    getFixture().lua(R"(
        local ui = require('haylen.ui')
        heard = {}
        page = ui.mount(ui.column{onCopy = function() heard[#heard + 1] = 'copy' end, onPaste = function(event) heard[#heard + 1] = 'paste:' .. event.text end,
            ui.button{id = 'save', text = 'Save', autofocus = true},
            ui.textField{id = 'code', allowedCharacters = '0-9', onRefuse = function(event) heard[#heard + 1] = 'refuse:' .. event.text end},
        }, {placement = 'screen'})
    )");
    // clang-format on
    frames(2);
    getFixture().device().writeClipboard("a7", [](haylen::platform::SystemAnswer) {});
    sendClipboardKey(haylen::input::Key::C);
    sendClipboardKey(haylen::input::Key::V);
    EXPECT_EQ(getFixture().lua("return table.concat(heard, ' ')"), "copy paste:a7");

    getFixture().device().setNativeTextInput(false);
    getFixture().lua("page:command('code', 'focus')");
    frames(3);
    sendClipboardKey(haylen::input::Key::V);
    EXPECT_EQ(getFixture().lua("return table.concat(heard, ' ')"), "copy paste:a7 refuse:a");
    EXPECT_EQ(getFixture().lua("return page:get('code').value"), "7");
    EXPECT_EQ(getFixture().lua("return page:get('code').allowedCharacters"), "0-9");
}

// The example of the reference: a card that holds a text alone copies it and takes the one that is pasted.
TEST_F(NodeEventTest, CopiesAndPastesOnACardWithoutAControl) {
    // clang-format off
    getFixture().lua(R"(
        local system = require('haylen.system')
        local ui = require('haylen.ui')
        page = ui.mount(ui.column{gap = 12,
            ui.card{id = 'note', focusable = true, autofocus = true, padding = 20,
                onCopy = function(event) system.writeClipboardAsync(event.gui:get('text').text) end,
                onPaste = function(event) event.gui:set('text', {text = event.text}) end,
                ui.label{id = 'text', text = 'Meet at the harbor.'},
            },
            ui.textField{placeholder = 'Invite code', maxLength = 6, allowedCharacters = 'A-Z0-9', autocapitalize = 'characters'},
        })
    )");
    // clang-format on
    frames(2);
    sendClipboardKey(haylen::input::Key::C);
    EXPECT_EQ(getUi().getBackend().getSystem().getClipboard(), "Meet at the harbor.");

    getFixture().device().writeClipboard("Bring a rope.", [](haylen::platform::SystemAnswer) {});
    sendClipboardKey(haylen::input::Key::V);
    EXPECT_EQ(getFixture().lua("return page:get('text').text"), "Bring a rope.");
}

// The keyboard carries a node onto a node that accepts its type, and Lua hears the payload come over the target and drop on it.
TEST_F(NodeEventTest, HandsTheDropsOfANodeToLua) {
    // clang-format off
    getFixture().lua(R"(
        local ui = require('haylen.ui')
        heard = {}
        page = ui.mount(ui.column{padding = 20, gap = 20,
            ui.card{id = 'letter', width = 120, height = 80, draggable = true, dragType = 'mail'},
            ui.card{id = 'mailbox', width = 200, height = 120, accepts = {'mail'},
                onDragEnter = function(event) heard[#heard + 1] = 'enter:' .. event.type end,
                onDrop = function(event) heard[#heard + 1] = 'drop:' .. event.source .. ':' .. event.sourceItem end},
        }, {placement = 'screen'})
    )");
    // clang-format on
    frames(2);
    getFixture().lua("page:command('letter', 'focus')");
    frames(2);
    key(haylen::input::Key::Enter);
    EXPECT_TRUE(getUi().getDrag().isCarried());
    getFixture().lua("page:command('mailbox', 'focus')");
    frames(2);
    key(haylen::input::Key::Enter);
    EXPECT_EQ(getFixture().lua("return table.concat(heard, ' ')"), "enter:mail drop:letter:letter");
    EXPECT_EQ(getFixture().lua("return table.concat(page:get('mailbox').accepts, ' ')"), "mail");
}

// A long press reaches the handler of its node with the row under it, and the row that a double click chose tells both clicks.
TEST_F(NodeEventTest, HandsLongPressesAndDoubleClicksToLua) {
    // clang-format off
    getFixture().lua(R"(
        local ui = require('haylen.ui')
        heard = {}
        page = ui.mount(ui.column{
            ui.list{id = 'files', width = 200, items = {{id = 'a', text = 'A'}},
                onLongPress = function(event) heard[#heard + 1] = 'long:' .. event.item .. ':' .. tostring(event.device) end,
                onSelect = function(event) heard[#heard + 1] = 'select:' .. event.item .. ':' .. event.clicks end},
        }, {placement = 'screen'})
        page:command('files', 'focus')
    )");
    // clang-format on
    frames(2);
    std::vector<haylen::ui::FocusNavigator::DrawnTarget> targets;
    getUi().getFocus().collectTargets(targets);
    ASSERT_EQ(targets.size(), 1U);
    const haylen::math::Vec2 row = targets.front().bounds.getCenter();
    click(row);
    click(row);
    key(haylen::input::Key::Menu);
    frames(2);
    EXPECT_EQ(getFixture().lua("return table.concat(heard, ' ')"), "select:a:1 select:a:2 long:a:nil");
}

// An app that removes the source as it takes the drop still hears that the way of the source ended in a drop.
TEST_F(NodeEventTest, TellsTheEndOfADragWhoseSourceTheDropRemoves) {
    // clang-format off
    getFixture().lua(R"(
        local ui = require('haylen.ui')
        heard = {}
        page = ui.mount(ui.column{padding = 20, gap = 20,
            ui.column{id = 'desk',
                ui.card{id = 'letter', width = 120, height = 80, draggable = true, dragType = 'mail',
                    onDragStart = function(event) heard[#heard + 1] = 'start:' .. event.type .. ':' .. event.item end,
                    onDragEnd = function(event) heard[#heard + 1] = 'end:' .. event.type .. ':' .. event.item .. ':' .. tostring(event.dropped) end},
            },
            ui.card{id = 'mailbox', width = 200, height = 120, accepts = {'mail'}, onDrop = function(event)
                heard[#heard + 1] = 'drop:' .. event.source
                event.gui:replaceChildren('desk', {})
            end},
        }, {placement = 'screen'})
    )");
    // clang-format on
    frames(2);
    getFixture().lua("page:command('letter', 'focus')");
    frames(2);
    key(haylen::input::Key::Enter);
    getFixture().lua("page:command('mailbox', 'focus')");
    frames(2);
    key(haylen::input::Key::Enter);
    frames(3);
    EXPECT_EQ(getFixture().lua("return table.concat(heard, ' ')"), "start:mail:letter drop:letter end:mail:letter:true");
}

// The files that the person drags from the system come over the innermost node that takes files, also through a control inside it, and drop there, while the app hears the ones that fall beside it.
TEST_F(NodeEventTest, HandsTheFilesOfTheSystemToTheNodeUnderThem) {
    // clang-format off
    getFixture().lua(R"(
        local ui = require('haylen.ui')
        heard = {}
        local function note(name)
            return function(event) heard[#heard + 1] = name .. (event.files and ':' .. event.files[1].name .. ':' .. event.files[1].path or '') end
        end
        require('haylen.events').on('filesDropped', note('app'))
        page = ui.mount(ui.column{width = 400, height = 300, anchor = 'topLeft', padding = 20, gap = 20, onFilesDrop = note('page'),
            ui.column{id = 'photos', width = 300, height = 200, onFilesEnter = note('enter'), onFilesOver = note('over'), onFilesLeave = note('leave'), onFilesDrop = note('photos'),
                ui.button{id = 'add', text = 'Add'},
            },
        }, {placement = 'screen'})
    )");
    // clang-format on
    frames(2);
    using Kind = haylen::platform::FileDropRelay::News::Kind;
    const haylen::graphics::Viewport& viewport = getEngine().getService<haylen::graphics::Viewport>();
    // clang-format off
    const auto report = [&](Kind kind, haylen::math::Vec2 point, std::vector<std::string> paths = {}) {
        haylen::platform::Process::getCurrent().getSystemState().reportFiles({.kind = kind, .drop = {.paths = std::move(paths), .position = viewport.toFramebuffer(point)}});
        frames(2);
    };
    // clang-format on
    std::vector<std::shared_ptr<haylen::ui::Gui>> mounted;
    getUi().collectMounted(mounted);
    ASSERT_EQ(mounted.size(), 1U);
    const haylen::ui::Gui& page = *mounted.front();
    const haylen::math::Rect2D photos = getUi().getContext().toDesign(getBounds(page, "photos"));
    const haylen::math::Vec2 button = getUi().getContext().toDesign(getBounds(page, "add").getCenter());
    const haylen::math::Vec2 corner = photos.getMax() - haylen::math::Vec2{4.0F, 4.0F};
    const haylen::math::Vec2 beside = photos.getMax() + haylen::math::Vec2{200.0F, 200.0F};

    report(Kind::Moved, button);
    report(Kind::Moved, corner);
    report(Kind::Left, corner);
    report(Kind::Moved, corner);
    report(Kind::Dropped, corner, {"/photos/harbor.png"});
    EXPECT_EQ(getFixture().lua("return table.concat(heard, ' ')"), "enter over leave enter photos:harbor.png:/photos/harbor.png");

    getFixture().lua("heard = {}");
    report(Kind::Dropped, photos.getMin() - haylen::math::Vec2{8.0F, 0.0F}, {"/photos/pier.png"});
    report(Kind::Dropped, beside, {"/photos/boat.png"});
    EXPECT_EQ(getFixture().lua("return table.concat(heard, ' ')"), "page:pier.png:/photos/pier.png app:boat.png:/photos/boat.png");
}

// A node that leaves its GUI with a motion still hears its end, although its other handlers end with it, and a label that takes its place hears where the layout puts it.
TEST_F(NodeEventTest, TellsThePlaceAndTheMotionsOfANodeToLua) {
    // clang-format off
    getFixture().lua(R"(
        local ui = require('haylen.ui')
        heard = {}
        page = ui.mount(ui.column{id = 'list', padding = 20,
            ui.label{id = 'leaving', text = 'Leaving', style = {transition = {duration = 0.1}, disappear = {opacity = 0}},
                onHide = function() heard[#heard + 1] = 'hide' end,
                onTransitionEnd = function(event) heard[#heard + 1] = event.property .. ':' .. tostring(event.cancelled) end},
        }, {placement = 'screen'})
    )");
    // clang-format on
    frames(3);
    // clang-format off
    getFixture().lua(R"(
        page:replaceChildren('list', {require('haylen.ui').card{id = 'fresh', width = 120, height = 40, onLayout = function(event)
            local place = page:bounds('fresh')
            heard[#heard + 1] = tostring(event.x == place.x and event.y == place.y) .. ':' .. event.width .. ':' .. event.height
        end}})
    )");
    // clang-format on
    frames(30);
    EXPECT_EQ(getFixture().lua("return table.concat(heard, ' ')"), "true:120.0:40.0 opacity:false");
}

// A click reaches a C++ listener by its type and a Lua handler as the table of its fields, and once both heard a few clicks, a click costs no allocation more than a click on an empty spot.
TEST_F(NodeEventTest, DeliversAClickWithoutAllocating) {
    // clang-format off
    getFixture().lua(R"(
        local ui = require('haylen.ui')
        clicks = 0
        page = ui.mount(ui.column{padding = 40, ui.button{id = 'play', text = 'Play', width = 300, height = 120, onClick = function(event)
            clicks = clicks + 1
            last = event.id .. ':' .. event.name
        end}}, {placement = 'screen'})
    )");
    // clang-format on
    std::size_t heard = 0;
    const haylen::core::Connection typed = getUi().on<haylen::ui::Button::Clicked>([&heard](haylen::ui::Gui&, const haylen::ui::NodeEvent&, const haylen::ui::Button::Clicked&) { ++heard; });
    frames(2);
    stopRecording();

    const haylen::math::Vec2 button = getEngine().getService<haylen::graphics::Viewport>().getVisibleRect().getMin() + haylen::math::Vec2{190.0F, 100.0F};
    const haylen::math::Vec2 empty = button + haylen::math::Vec2{600.0F, 400.0F};
    // clang-format off
    const auto measure = [this](haylen::math::Vec2 point) {
        for (int warm = 0; warm < 3; ++warm) {
            click(point);
        }

        const test::AllocationTracker tracker;
        for (int count = 0; count < 3; ++count) {
            click(point);
        }

        return tracker.getTotal();
    };
    // clang-format on

    const std::size_t idle = measure(empty);
    const std::size_t clicking = measure(button);
    EXPECT_EQ(heard, 6U);
    EXPECT_EQ(getFixture().lua("return clicks .. ' ' .. last"), "6 play:click");
    EXPECT_EQ(clicking, idle);
}

} // namespace haylen::lua::ui
