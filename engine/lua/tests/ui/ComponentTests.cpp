#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/CollectionSource.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "haylen/ui/tools/FilePreviews.hpp"
#include "runtime/headless/Device.hpp"
#include "support/LuaComponentFixture.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::ui {

class ComponentTest : public ::testing::Test, public test::LuaComponentFixture {
  protected:
    // A sound of a tenth of a second for the views that play one.
    ComponentTest() : LuaComponentFixture({{"content/audio/tone.wav", test::TestFiles::toText(test::TestFiles::wav(48000, 1, std::vector<float>(4800, 0.25F)))}, {"content/videos/clip.mp4", "not a real video"}, {"content/art/photo.png", test::TestFiles::toText(test::TestFiles::pngImage(8, 8, 0x99FF3366))}}) {}

    // Mounts a node of a kind of a script that paints, runs a frame and returns the error that its paint stopped the app with, which it clears.
    std::string paintError(std::string_view kind) {
        getLuaFixture().runLua(std::format("failing = ui.mount(ui.{}{{}}, {{placement = 'screen'}})", kind));
        frames(1);
        const haylen::core::AppError* error = getEngine().getError();
        const std::string message = error != nullptr ? error->what() : "no error";
        EXPECT_TRUE(getEngine().clearError());
        getLuaFixture().runLua("failing:close()");
        return message;
    }

    // The bounds of the shape that the GUIs drew last in a color, as `0xAARRGGBB`.
    std::optional<haylen::math::Rect2D> findShape(std::uint32_t color) {
        const haylen::ui::DrawListPlayer::Drawn drawn = test::UiFixture::inspect(getUi());
        const auto shape = std::ranges::find_if(drawn.shapes, [color](const haylen::graphics2d::Shape2D& candidate) { return candidate.color == haylen::math::Color::fromHex(color); });
        return shape != drawn.shapes.end() ? std::optional(shape->bounds) : std::nullopt;
    }
};

// The constructors of Lua make the nodes of the layout, form and status kinds, which the GUI builds and lays out like the nodes of a file.
TEST_F(ComponentTest, LaysOutTheNodesThatTheConstructorsOfLuaMake) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        made = ui.mount(ui.scroll{height = 1080, ui.column{padding = 16,
            ui.sectionTitle{id = 'title', text = 'Audio'},
            ui.emptyState{id = 'empty', title = 'Nothing here', message = 'Chop some trees'},
            ui.grid{id = 'grid', columns = 3, ui.badge{id = 'badge', text = 'New', tone = 'accent', solid = true}, ui.statusIndicator{id = 'status', text = 'Online'}, ui.avatar{id = 'avatar', name = 'Ana Souza'}},
            ui.stack{id = 'stack', height = 80, ui.panel{}, ui.label{text = 'Over', align = 'center'}},
            ui.divider{id = 'divider'},
            ui.filterField{id = 'filter', value = 'wood'},
            ui.chip{id = 'chip', text = 'Chip', selected = true},
            ui.tabs{id = 'tabs', items = {{id = 'one', text = 'One'}, {id = 'two', text = 'Two'}}, ui.label{text = 'First'}, ui.label{text = 'Second'}},
            ui.settingsForm{id = 'form', ui.settingsRow{id = 'row', label = 'Fullscreen', ui.toggle{}}, ui.settingsActions{id = 'actions', ui.button{text = 'Save', variant = 'primary'}}},
            ui.safeArea{id = 'safe', ui.spacer{height = 10}},
            ui.touchButton{id = 'touch', action = 'jump', text = 'A', size = 80},
        }}, {placement = 'screen'})
    )");
    // clang-format on
    frames(3);

    ASSERT_EQ(getEngine().getError(), nullptr) << getEngine().getError()->what();
    // clang-format off
    EXPECT_EQ(script.lua(R"(
        local laid = {}
        for _, node in ipairs(made:inspect()) do
            if node.id and (node.measured.width > 0 or node.measured.height > 0) then laid[node.id] = node.kind end
        end
        local kinds = {}
        for _, id in ipairs({'title', 'empty', 'grid', 'badge', 'status', 'avatar', 'stack', 'divider', 'filter', 'chip', 'tabs', 'form', 'row', 'actions', 'safe', 'touch'}) do
            kinds[#kinds + 1] = tostring(laid[id])
        end
        return table.concat(kinds, ',')
    )"), "sectionTitle,emptyState,grid,badge,statusIndicator,avatar,stack,divider,filterField,chip,tabs,settingsForm,settingsRow,settingsActions,safeArea,touchButton");
    // clang-format on
}

TEST_F(ComponentTest, TakesTheTracksOfATimelineFromLuaAndReportsItsMoves) {
    // clang-format off
    getLuaFixture().runLua(R"(
        ui = require('haylen.ui')
        gui = ui.mount(ui.column{ui.timeline{id = 'cut', duration = 20, snapStep = 0.5,
            onSeek = function(event) seeked = event.time end,
            onMoveClip = function(event) moved = event.clip .. ' ' .. event.track .. ' ' .. event.start end,
            tracks = {{id = 'video', text = 'Video', clips = {{id = 'shot', start = 4, length = 2, text = 'Shot', color = '#FF2E7D32'}}}, {id = 'cues', keys = {{id = 'cue', time = 9}}}}}}, {placement = 'screen'})
    )");
    // clang-format on
    frames(2);
    EXPECT_EQ(getLuaFixture().lua("local tracks = gui:get('cut').tracks return #tracks .. ' ' .. tracks[1].clips[1].id .. ' ' .. tracks[1].clips[1].color .. ' ' .. tostring(tracks[2].keys[1].time == 9)"), "2 shot #FF2E7D32 true");

    // The first arrow only shows the ring of the focus, and the next ones act.
    getLuaFixture().runLua("gui:command('cut', 'focus')");
    frames(2);
    key(haylen::input::Key::Right);
    key(haylen::input::Key::Right);
    key(haylen::input::Key::Down);
    key(haylen::input::Key::Right);
    EXPECT_EQ(getLuaFixture().lua("return seeked .. ', ' .. moved .. ', ' .. gui:get('cut').tracks[1].clips[1].start"), "0.5, shot video 4.5, 4.5");
    EXPECT_NE(getLuaFixture().lua("gui:set('cut', {tracks = {{id = 'video', clips = {{id = 'long', start = 19, length = 2}}}}})").find("The property \"tracks\" of a \"timeline\" leaves the clip \"long\" past the end of \"duration\"."), std::string::npos);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A focus that a node waits for ends as the node, or a node around it, hides, so showing it again leaves the focus where it is.
TEST_F(ComponentTest, LetsGoOfTheFocusThatANodeWaitsForAsItHides) {
    // clang-format off
    getLuaFixture().runLua(R"(
        ui = require('haylen.ui')
        gui = ui.mount(ui.column{
            ui.button{id = 'play', text = 'Play'},
            ui.column{id = 'panel', visible = false, ui.button{id = 'close', text = 'Close'}},
        }, {placement = 'screen'})
    )");
    // clang-format on
    frames(2);
    getLuaFixture().runLua("gui:command('play', 'focus')");
    frames(2);
    getLuaFixture().runLua("gui:set('panel', {visible = true}) gui:command('close', 'focus') gui:set('panel', {visible = false}) gui:set('panel', {visible = true})");
    frames(2);
    EXPECT_EQ(getLuaFixture().lua("return ui.focused().id"), "play");

    getLuaFixture().runLua("gui:set('panel', {visible = false}) gui:command('close', 'focus')");
    frames(2);
    getLuaFixture().runLua("gui:set('panel', {visible = true})");
    frames(2);
    EXPECT_EQ(getLuaFixture().lua("return ui.focused().id"), "close");
}

// A view that a script adds shows the files of its asset type in file previews until it disconnects, after which the view of the engine shows them again.
TEST_F(ComponentTest, AddsTheViewOfAFilePreviewFromLua) {
    const haylen::ui::FilePreviews& previews = getUi().getComponents().getFilePreviews();
    getLuaFixture().runLua("ui = require('haylen.ui') shown = ui.addFilePreview{type = 'sound', kind = 'label', property = 'text'}");
    ASSERT_NE(previews.find("sound"), nullptr);
    EXPECT_EQ(previews.find("sound")->kind, "label");

    getLuaFixture().runLua("gui = ui.mount(ui.column{ui.filePreview{id = 'preview', file = 'audio/tone.wav', noPreviewText = 'Nothing'}}, {placement = 'screen'})");
    frames(2);
    EXPECT_EQ(getLuaFixture().lua("local preview = gui:get('preview') return preview.file .. ' ' .. preview.noPreviewText"), "audio/tone.wav Nothing");

    getLuaFixture().runLua("shown:disconnect()");
    EXPECT_EQ(previews.find("sound")->kind, "haylen.soundView");
    EXPECT_NE(getLuaFixture().lua("ui.addFilePreview{type = 'sound', kind = 'label'}").find("A view of file previews needs the asset type of its files, the kind of its node and the property of the kind that takes the file."), std::string::npos);
}

// A property editor of a script shows the value of its property in its cell, reads the changes of its cell back, refuses a change with a sentence and leaves when it disconnects.
TEST_F(ComponentTest, ShowsTheValuesOfAnInspectorWithAPropertyEditorOfLua) {
    // clang-format off
    getLuaFixture().runLua(R"(
        ui = require('haylen.ui')
        editor = ui.addPropertyEditor{property = 'speed', cell = ui.slider{min = 0, max = 100, bind = {value = 'percent'}},
            show = function(field, value)
                shown = field.name .. ' ' .. field.unit
                return {percent = value * 10}
            end,
            read = function(field, current, changed, value)
                if value > 90 then
                    return nil, 'The speed is too high.'
                end
                return value / 10
            end}
    )");
    auto gui = mount(R"({"kind": "inspector", "id": "inspector", "height": 300, "properties": [{"name": "speed", "type": "number", "unit": "m/s"}], "values": {"speed": 2}})");
    // clang-format on
    frames(2);
    haylen::ui::CollectionSource& source = *gui->getCollection("inspector").getSource();
    haylen::core::Json value;
    source.readValue(0, "percent", value);
    EXPECT_EQ(value, 20.0);
    EXPECT_EQ(getLuaFixture().lua("return shown"), "speed m/s");

    source.setValue(0, "percent", 70.0);
    frames(1);
    source.setValue(0, "percent", 95.0);
    frames(1);
    EXPECT_EQ(gui->getProperties("inspector")->at("values").at("speed"), 7.0);

    getLuaFixture().runLua("editor:disconnect()");
    frames(2);
    source.readValue(0, "percent", value);
    EXPECT_TRUE(value.is_null());
    EXPECT_NE(getLuaFixture().lua("return select(2, pcall(ui.addPropertyEditor, {type = 'percent', show = print, read = print}))").find("A property editor needs the node table of its cell in \"cell\"."), std::string::npos);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// Scripts never see a finger that landed on a touch stick, wherever it slides, so a camera that follows the fingers of the app turns only with a second finger while the first one moves the stick, and the UI answers that it uses the finger of the stick and not the second finger.
TEST_F(ComponentTest, ScriptsNeverSeeTheFingerOfATouchControl) {
    getLuaFixture().runLua("input = require('haylen.input') ui = require('haylen.ui') input.setTouchAsMouse(true)");
    auto gui = mount(R"({"kind": "row", "padding": 40, "children": [{"kind": "touchStick", "id": "stick", "action": "move", "radius": 100, "deadZone": 0}]})");
    const haylen::math::Vec2 center = getBounds(*gui, "stick").getCenter();
    touch(haylen::platform::Event::Type::TouchBegan, 1, center);
    frames();
    touch(haylen::platform::Event::Type::TouchMoved, 1, center + haylen::math::Vec2{600.0F, 0.0F});
    frames();
    EXPECT_EQ(getLuaFixture().lua("return #input.touches() .. ' ' .. #input.controlTouches() .. ' ' .. #input.gestures() .. ' ' .. tostring(input.mouseDown('left'))"), "0 1 0 false");
    EXPECT_EQ(getLuaFixture().lua("local finger = input.controlTouches()[1] return finger.id .. ' ' .. tostring(finger.x > finger.startX)"), "1 true");

    touch(haylen::platform::Event::Type::TouchBegan, 2, center + haylen::math::Vec2{900.0F, 200.0F});
    frames();
    EXPECT_EQ(getLuaFixture().lua("return #input.touches() .. ' ' .. input.touches()[1].id .. ' ' .. tostring(input.mouseDown('left'))"), "1 2 true");
    EXPECT_EQ(getLuaFixture().lua("return tostring(ui.usingPointer(1)) .. ' ' .. tostring(ui.usingPointer(input.touches()[1].id)) .. ' ' .. tostring(ui.usingPointer())"), "true false false");
    EXPECT_GT(getEngine().getService<haylen::input::VirtualInput>().getStick("move").x, 0.9F);
    touch(haylen::platform::Event::Type::TouchEnded, 1, center + haylen::math::Vec2{600.0F, 0.0F});
    touch(haylen::platform::Event::Type::TouchEnded, 2, center + haylen::math::Vec2{900.0F, 200.0F});
    frames();
}

// Presses the interface answers itself never reach the actions bound to the same keys and buttons, even while they stay held after the interface lets go, and they reach the actions again once it answers nothing.
TEST_F(ComponentTest, KeepsPressesTheInterfaceAnswersFromActions) {
    getEngine().getService<haylen::input::ActionMaps>().getDefault()->load(haylen::core::Json::parse(R"({"actions": [{"name": "back", "type": "button", "bindings": ["key:escape", "button:east"]}, {"name": "jump", "type": "button", "bindings": ["key:space", "key:j"]}]})"));
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "combo", "id": "size", "width": 300, "items": [{"id": "small", "text": "Small"}, {"id": "large", "text": "Large"}]},
        {"kind": "textField", "id": "name"},
        {"kind": "button", "id": "play", "text": "Play"}
    ]})");
    const auto reaches = [this](haylen::input::Key code, std::string_view action) {
        haylen::platform::Event event;
        event.type = haylen::platform::Event::Type::KeyDown;
        event.key = code;
        getEngine().handleEvent(event);
        bool reached = false;
        for (int frame = 0; frame < 3; ++frame) {
            frames();
            reached = reached || getEngine().getService<haylen::input::ActionMaps>().getDefault()->isDown(action);
        }

        event.type = haylen::platform::Event::Type::KeyUp;
        getEngine().handleEvent(event);
        frames();
        return reached;
    };
    const auto reachesButton = [this](haylen::input::GamepadButton pressed, std::string_view action) {
        haylen::input::GamepadState state{.connected = true};
        state.buttons[static_cast<std::size_t>(pressed)] = true;
        getLuaFixture().device().setGamepad(0, state);
        bool reached = false;
        for (int frame = 0; frame < 3; ++frame) {
            frames();
            reached = reached || getEngine().getService<haylen::input::ActionMaps>().getDefault()->isDown(action);
        }

        getLuaFixture().device().setGamepad(0, haylen::input::GamepadState{.connected = true});
        frames();
        return reached;
    };
    // clang-format on

    // The combo keeps the focus once its list closes, so cancel still belongs to the interface until nothing has the focus.
    click(getBounds(*gui, "size").getCenter());
    ASSERT_TRUE(getEngine().isBackCaptured());
    EXPECT_FALSE(reaches(haylen::input::Key::Escape, "back"));
    EXPECT_FALSE(getEngine().isBackCaptured());
    EXPECT_FALSE(reaches(haylen::input::Key::Escape, "back"));
    getLuaFixture().runLua("require('haylen.ui').clearFocus()");
    frames();
    EXPECT_TRUE(reaches(haylen::input::Key::Escape, "back"));

    click(getBounds(*gui, "size").getCenter());
    ASSERT_TRUE(getEngine().isBackCaptured());
    EXPECT_FALSE(reachesButton(haylen::input::GamepadButton::East, "back"));
    EXPECT_FALSE(getEngine().isBackCaptured());
    getLuaFixture().runLua("require('haylen.ui').clearFocus()");
    frames();
    EXPECT_TRUE(reachesButton(haylen::input::GamepadButton::East, "back"));

    // The keys of a text field being edited stay with it, the escape that ends the editing included.
    click(getBounds(*gui, "name").getCenter());
    EXPECT_FALSE(reaches(haylen::input::Key::J, "jump"));
    EXPECT_FALSE(reaches(haylen::input::Key::Escape, "back"));

    // Accept presses the focused control, and jumps again once nothing has the focus.
    gui->command(getUi().getContext(), "play", "focus", haylen::core::Json::object());
    frames(2);
    events.clear();
    EXPECT_FALSE(reaches(haylen::input::Key::Space, "jump"));
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"play:click"}));
    getLuaFixture().runLua("require('haylen.ui').clearFocus()");
    frames();
    EXPECT_TRUE(reaches(haylen::input::Key::Space, "jump"));

    // A pointer held on empty space edits nothing, so the keys still play the game.
    pointer(haylen::platform::Event::Type::MouseMove, {1500.0F, 900.0F});
    pointer(haylen::platform::Event::Type::MouseDown, {1500.0F, 900.0F});
    frames(2);
    EXPECT_TRUE(reaches(haylen::input::Key::Escape, "back"));
    EXPECT_TRUE(reaches(haylen::input::Key::Space, "jump"));
    pointer(haylen::platform::Event::Type::MouseUp, {1500.0F, 900.0F});
    frames();
}

TEST_F(ComponentTest, ActivatesAScriptedFocusWithTheFirstPress) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "button", "id": "first", "text": "First"},
        {"kind": "button", "id": "second", "text": "Second"}
    ]})");
    const auto ringVisible = [this] {
        return getUi().getFocus().isRingVisible();
    };
    // clang-format on
    const haylen::math::Vec2 empty{1500.0F, 900.0F};

    // A mouse player gets a scripted focus without the ring, and the first Enter both shows the ring and presses the button.
    pointer(haylen::platform::Event::Type::MouseMove, empty);
    frames();
    gui->command(getUi().getContext(), "first", "focus", haylen::core::Json::object());
    frames(2);
    ASSERT_FALSE(ringVisible());
    key(haylen::input::Key::Enter);
    EXPECT_TRUE(ringVisible());
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"first:click"}));

    // A click on empty space hides the ring again, and Space works the same way.
    click(empty);
    gui->command(getUi().getContext(), "second", "focus", haylen::core::Json::object());
    frames(2);
    ASSERT_FALSE(ringVisible());
    key(haylen::input::Key::Space);
    EXPECT_TRUE(ringVisible());
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"first:click", "second:click"}));

    // So does the south button of a gamepad.
    click(empty);
    gui->command(getUi().getContext(), "first", "focus", haylen::core::Json::object());
    frames(2);
    ASSERT_FALSE(ringVisible());
    haylen::input::GamepadState pressed{.connected = true};
    pressed.buttons[static_cast<std::size_t>(haylen::input::GamepadButton::South)] = true;
    getLuaFixture().device().setGamepad(0, pressed);
    frames();
    getLuaFixture().device().setGamepad(0, haylen::input::GamepadState{.connected = true});
    frames();
    EXPECT_TRUE(ringVisible());
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"first:click", "second:click", "first:click"}));
}

TEST_F(ComponentTest, ShowsTheFocusRingOfAScriptedFocusOnlyForGamepadPlayers) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "button", "id": "play", "text": "Play"}]})");
    const haylen::math::Rect2D play = getBounds(*gui, "play");

    // A mouse player gets the focus without the ring, which would otherwise frame the button on start.
    pointer(haylen::platform::Event::Type::MouseMove, play.getCenter());
    frames();
    gui->command(getUi().getContext(), "play", "focus", haylen::core::Json::object());
    frames(2);
    EXPECT_NE(getUi().getFocus().getFocusedTarget(), 0U);
    EXPECT_FALSE(getUi().getFocus().isRingVisible());

    haylen::input::GamepadState start;
    start.connected = true;
    start.buttons[static_cast<std::size_t>(haylen::input::GamepadButton::Start)] = true;
    getLuaFixture().device().setGamepad(0, start);
    frames();
    getLuaFixture().device().setGamepad(0, haylen::input::GamepadState{.connected = true});
    frames();
    ASSERT_EQ(getEngine().getService<haylen::input::Input>().getLastDevice(), haylen::input::InputDevice::Gamepad);
    EXPECT_FALSE(getUi().getFocus().isRingVisible());

    gui->command(getUi().getContext(), "play", "focus", haylen::core::Json::object());
    frames(2);
    EXPECT_TRUE(getUi().getFocus().isRingVisible());
}

// Text measures in whole units, so a window smaller than the design, whose glyphs advance by fractions of a unit, draws a label placed at its measured size whole.
TEST_F(ComponentTest, DrawsChoiceLabelsWholeAtTheirMeasuredSize) {
    getLuaFixture().device().resize({1280.0F, 720.0F});
    // clang-format off
    const auto count = [this](const std::string& node) {
        auto gui = mount(R"({"kind": "column", "children": [)" + node + "]}");
        const int vertices = countDrawn();
        getUi().unmount(*gui);
        return vertices;
    };
    // clang-format on
    for (const std::string kind : {"toggle", "checkbox"}) {
        for (const std::string text : {"Spin", "flipHorizontal", "Fullscreen", "Music"}) {
            const std::string node = R"({"kind": ")" + kind + R"(", "text": ")" + text + R"(")";
            EXPECT_EQ(count(node + R"(, "align": "start"})"), count(node + R"(, "align": "stretch"})")) << kind << " " << text;
        }

        // A label wider than a cramped choice wraps onto more lines and still draws every letter.
        const std::string cramped = R"({"kind": ")" + kind + R"(", "text": "Fullscreen", "width": 130)";
        EXPECT_EQ(count(cramped + "}"), count(cramped + R"(, "width": 900})")) << kind;
    }

    EXPECT_EQ(count(R"({"kind": "statusIndicator", "text": "State: open", "align": "start"})"), count(R"({"kind": "statusIndicator", "text": "State: open", "align": "stretch"})"));
    EXPECT_EQ(count(R"({"kind": "radioGroup", "horizontal": true, "items": [{"id": "a", "text": "Music"}, {"id": "b", "text": "Spin"}]})"), count(R"({"kind": "radioGroup", "items": [{"id": "a", "text": "Music"}, {"id": "b", "text": "Spin"}]})"));
}

// A node handle reads and writes the properties of its kind by name, so a tween animates them, and the node refuses what its kind refuses.
TEST_F(ComponentTest, TweensThePropertiesOfANodeByName) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        tween = require('haylen.tween')
        doc = ui.mount(ui.column{id = 'form', ui.slider{id = 'volume', min = 0, max = 10, value = 0}, ui.list{id = 'songs', items = {}}}, {placement = 'screen'})
        volume = doc:node('volume')
        same = rawequal(volume, doc:node('volume'))
        tween.to(volume, 1, {value = 8})
    )");
    // clang-format on
    script.frames(4, 0.125);
    EXPECT_EQ(script.lua("return string.format('%.1f %s %s %s %s', volume.value, volume.kind, volume.id, tostring(volume.visible), tostring(same))"), "4.0 slider volume true true");
    script.frames(8, 0.125);
    EXPECT_EQ(script.lua("return string.format('%.1f', doc:get('volume').value)"), "8.0");

    EXPECT_NE(script.lua("volume.max = -5").find("must be smaller than \"max\""), std::string::npos);
    EXPECT_EQ(script.lua("return volume.max"), "10.0");
    EXPECT_EQ(script.lua("volume.max = 4 return volume.value"), "4.0");
    EXPECT_NE(script.lua("return volume.loudness").find("A \"slider\" node has no property \"loudness\"."), std::string::npos);
    EXPECT_NE(script.lua("return doc:node('songs').items").find("Change it with \"gui:set\"."), std::string::npos);

    script.runLua("doc:replaceChildren('form', {ui.slider{id = 'volume'}})");
    EXPECT_NE(script.lua("return volume.value").find("The node of this handle left its GUI."), std::string::npos);
    EXPECT_EQ(script.lua("return tostring(rawequal(volume, doc:node('volume')))"), "false");
}

// A kind of a script answers the name of a kind of the engine in the trees of the app until it ends, the full name goes on to mean the kind of the engine, and the nodes of the engine that show before keep their kind.
TEST_F(ComponentTest, AnswersTheNameOfAKindOfTheEngineWithAKindOfAScript) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        early = ui.mount(ui.column{ui.label{id = 'early', text = 'Early'}}, {placement = 'screen'})
        kind = ui.addComponent('label', {properties = {text = ''}, build = function(label)
            return ui.node('haylen.label', {id = 'inner', text = '> ' .. label.text})
        end})
        doc = ui.mount(ui.column{ui.label{id = 'own', text = 'Ready'}, ui['haylen.label']{id = 'full', text = 'Full'}}, {placement = 'screen'})
    )");
    // clang-format on
    script.frames(1);
    EXPECT_EQ(script.lua("return doc:get('inner').text .. ' ' .. doc:node('own').kind .. ' ' .. doc:node('inner').kind .. ' ' .. early:node('early').kind"), "> Ready label haylen.label haylen.label");

    script.runLua("early:set('early', {wrap = false, text = 'Later'}) doc:set('own', {text = 'Go'})");
    script.frames(1);
    EXPECT_EQ(script.lua("return early:get('early').text .. ' ' .. doc:get('inner').text"), "Later > Go");
    EXPECT_EQ(script.lua("local names = {} for _, name in ipairs(ui.kinds()) do names[name] = true end return tostring(names.label) .. ' ' .. tostring(names['haylen.label'])"), "true true");

    script.runLua("doc:close() kind:disconnect()");
    EXPECT_EQ(script.lua("return early:node('early').kind"), "label");
    script.runLua("doc = ui.mount(ui.label{id = 'own', text = 'Plain', wrap = false}, {placement = 'screen'})");
    script.frames(1);
    EXPECT_EQ(script.lua("return doc:get('own').text"), "Plain");
}

// A kind of a script builds the tree of each node from its properties, again once a property changes, and ends with its connection, after which a kind of the name with the same properties takes its place.
TEST_F(ComponentTest, BuildsTheNodesOfAKindOfAScriptFromTheirProperties) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        builds = 0
        definition = {properties = {title = '', starred = false}, build = function(card)
            builds = builds + 1
            return ui.label{id = 'cardTitle', text = card.title .. (card.starred and ' *' or '')}
        end}
        kind = ui.addComponent('profileCard', definition)
        doc = ui.mount(ui.column{ui.profileCard{id = 'card', title = 'Ada'}}, {placement = 'screen'})
    )");
    // clang-format on
    script.frames(1);
    EXPECT_EQ(script.lua("return doc:get('cardTitle').text .. ' ' .. builds"), "Ada 1");

    script.runLua("doc:set('card', {starred = true})");
    EXPECT_EQ(script.lua("return doc:get('cardTitle').text"), "Ada *");

    script.runLua("card = doc:node('card') card.title = 'Grace'");
    script.frames(1);
    EXPECT_EQ(script.lua("return doc:get('cardTitle').text .. ' ' .. tostring(card.starred) .. ' ' .. builds"), "Grace * true 3");
    script.frames(2);
    EXPECT_EQ(script.lua("return builds"), "3") << "A node builds its tree again only once a property changed.";

    EXPECT_NE(script.lua("ui.mount(ui.profileCard{ui.label{}})").find("The component kind \"profileCard\" makes the children of its nodes from their properties, so its node takes no \"children\"."), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('profileCard', definition)").find("The component kind \"profileCard\" is already registered."), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('haylen.card', definition)").find("starts with a lowercase letter"), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('Card', definition)").find("starts with a lowercase letter"), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('emptyCard', {properties = {}})").find("The component kind \"emptyCard\" needs the function \"build\""), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('emptyCard', {build = print, size = 2})").find("Unknown option \"size\"."), std::string::npos);

    // clang-format off
    script.runLua(R"(
        ui.addComponent('pressCard', {build = function() return ui.button{text = 'Go', onClick = print} end})
        ui.addComponent('plainCard', {build = function() return 'Go' end})
    )");
    // clang-format on
    EXPECT_NE(script.lua("ui.mount(ui.pressCard{})").find("The tree that the component kind \"pressCard\" builds takes no handlers"), std::string::npos);
    EXPECT_NE(script.lua("ui.mount(ui.plainCard{})").find("The function \"build\" of the component kind \"plainCard\" returns the node table of the tree of a node, not a string."), std::string::npos);

    script.runLua("kind:disconnect()");
    EXPECT_NE(script.lua("return ui.profileCard").find("\"haylen.ui\" has no member \"profileCard\""), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('profileCard', {properties = {title = 0}, build = definition.build})").find("holds other properties than the type of the name that the app added before"), std::string::npos);
    EXPECT_EQ(script.lua("ui.addComponent('profileCard', definition) return ui.mount(ui.profileCard{id = 'again', title = 'Lin'}, {placement = 'screen'}):get('cardTitle').text"), "Lin");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A kind of a script names events of its own, which its nodes report through their handle and whoever holds the GUI hears as those of the engine.
TEST_F(ComponentTest, ReportsTheEventsThatAKindOfAScriptNames) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        definition = {properties = {stars = 0}, events = {'rate'}, playerProperties = {'stars'}, paint = function() end}
        ui.addComponent('rating', definition)
        heard = {}
        review = ui.newModel({stars = 0})
        ui.on('event', function(event) heard[#heard + 1] = event.name .. ' ' .. event.id end)
        doc = ui.mount(ui.rating{id = 'score', width = 200, height = 40, bind = {stars = 'stars'}, onRate = function(event)
            heard[#heard + 1] = event.value .. ' of ' .. event.limits.most .. ' in ' .. math.floor(review.fields.stars)
        end}, {placement = 'screen', model = review})
        score = doc:node('score')
        score.stars = 4
        score:emit('rate', {value = 4, limits = {most = 5}})
    )");
    // clang-format on
    script.frames(2);
    EXPECT_EQ(script.lua("return table.concat(heard, ', ')"), "rate score, 4 of 5 in 4");

    EXPECT_NE(script.lua("score:emit('rated')").find("The kind of a \"rating\" node names no event \"rated\". Name it in the \"events\" of the kind. Did you mean \"rate\"?"), std::string::npos);
    EXPECT_NE(script.lua("score:emit('rate', {name = 'Ada'})").find("The field \"name\" of the event \"rate\" is a field of every event. Give it another name."), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('press', {events = {'press'}, paint = print})").find("The event \"press\" of the component kind \"press\" is an event of every node. Give it another name."), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('loud', {events = {'Loud'}, paint = print})").find("starts with a lowercase letter"), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('twice', {events = {'turn', 'turn'}, paint = print})").find("names the event \"turn\" twice."), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('dimmer', {properties = {level = 0}, playerProperties = {'levle'}, paint = print})").find("has no property \"levle\" that the person changes. Did you mean \"level\"?"), std::string::npos);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A kind of a script paints each node from a list of drawings that its function fills in one call, only in a frame whose paint changed, at the place of the node.
TEST_F(ComponentTest, PaintsTheNodesOfAKindOfAScriptFromAListOfDrawings) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        paints = 0
        ui.addComponent('levelMeter', {properties = {level = 0}, paint = function(meter, bounds, list)
            paints = paints + 1
            list[#list + 1] = {draw = 'clip', bounds = bounds, radius = 4}
            list[#list + 1] = {draw = 'shape', bounds = {x = 0, y = 0, width = bounds.width * meter.level, height = bounds.height}, color = '#FF3366'}
            list[#list + 1] = {draw = 'unclip'}
            list[#list + 1] = {draw = 'line', points = {0, 0, bounds.width, bounds.height}, width = 3, color = '#22AA66'}
            list[#list + 1] = {draw = 'text', bounds = bounds, text = 'Level ' .. meter.level, align = 'center'}
        end})
    )");
    // clang-format on
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "levelMeter", "id": "meter", "level": 0.5, "width": 200, "height": 40}]})");
    frames();
    const haylen::math::Rect2D meter = getBounds(*gui, "meter");
    const haylen::ui::DrawListPlayer::Drawn drawn = test::UiFixture::inspect(getUi());
    const auto bar = std::ranges::find_if(drawn.shapes, [](const haylen::graphics2d::Shape2D& shape) { return shape.color == haylen::math::Color::fromHex(0xFFFF3366); });
    ASSERT_NE(bar, drawn.shapes.end());
    EXPECT_EQ(bar->bounds, haylen::math::Rect2D(meter.x, meter.y, 100.0F, 40.0F));
    ASSERT_EQ(drawn.polylines.size(), 1U);
    EXPECT_EQ(drawn.polylines[0].points.back(), meter.getMax());
    EXPECT_EQ(drawn.polylines[0].width, 3.0F);
    EXPECT_TRUE(std::ranges::any_of(drawn.texts, [](const haylen::ui::DrawListPlayer::DrawnText& text) { return text.content == "Level 0.5"; }));

    frames(2);
    EXPECT_EQ(script.lua("return paints"), "1") << "A node records its drawings again only once its paint changed.";
    gui->set("meter", haylen::core::Json::parse(R"({"level": 1})"));
    frames(1);
    EXPECT_EQ(script.lua("return paints"), "2");

    // clang-format off
    script.runLua(R"(
        ui.addComponent('oddLine', {paint = function(_, _, list) list[1] = {draw = 'line', points = {0, 0, 4}} end})
        ui.addComponent('lostClip', {paint = function(_, _, list) list[1] = {draw = 'unclip'} end})
        ui.addComponent('boxlessShape', {paint = function(_, _, list) list[1] = {draw = 'shape', color = '#FFFFFF'} end})
        ui.addComponent('sizedLine', {paint = function(_, _, list) list[1] = {draw = 'line', points = {}, size = 2} end})
    )");
    // clang-format on
    EXPECT_NE(paintError("oddLine").find("are one list of numbers, x then y for each point."), std::string::npos);
    EXPECT_NE(paintError("lostClip").find("ends a clip with \"unclip\" only after a \"clip\""), std::string::npos);
    EXPECT_NE(paintError("boxlessShape").find("needs its \"bounds\""), std::string::npos);
    EXPECT_NE(paintError("sizedLine").find("Unknown option \"size\"."), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('twoWays', {build = 2})").find("the function \"paint\", which records the drawings of a node into a list, or both."), std::string::npos);
}

// The function that paints a node may close another GUI, which draws no more in that frame, and never the GUI that it draws in.
TEST_F(ComponentTest, ClosesAnotherGuiWhileAKindOfAScriptPaints) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        ui.addComponent('curtain', {paint = function()
            refusal = select(2, pcall(function() stage:close() end))
            notice:close()
        end})
        stage = ui.mount(ui.column{ui.node('curtain', {id = 'curtain', width = 100, height = 40})})
        notice = ui.mount(ui.column{ui.label{text = 'Notice'}})
    )");
    // clang-format on
    frames(2);
    EXPECT_NE(script.lua("return tostring(refusal)").find("The GUI cannot replace nodes or unmount while it draws"), std::string::npos);
    EXPECT_EQ(script.lua("return tostring(stage.mounted) .. ' ' .. tostring(notice.mounted)"), "true false");
}

// A kind of a script gives its nodes the look of its style and of their variant under the theme, and its drawings take the boxes and the text colors of its parts as the node resolves them.
TEST_F(ComponentTest, StylesTheNodesOfAKindOfAScriptWithItsStyleAndItsVariants) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        ui.addComponent('statTile', {
            properties = {share = 1},
            parts = {'bar', 'value'},
            style = {background = '#102030', bar = {background = '#405060'}, value = {color = '#708090'}},
            variants = {good = {bar = {background = '#33AA55'}}},
            paint = function(tile, bounds, list)
                list[#list + 1] = {draw = 'box', part = 'bar', bounds = {x = 0, y = 0, width = bounds.width * tile.share, height = 6}}
                list[#list + 1] = {draw = 'text', bounds = bounds, text = 'Sales', part = 'value'}
            end,
        })
    )");
    // clang-format on
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "statTile", "id": "tile", "share": 0.5, "width": 200, "height": 60}]})");
    frames();
    const haylen::math::Rect2D tile = getBounds(*gui, "tile");
    EXPECT_EQ(findShape(0xFF102030), tile);
    EXPECT_EQ(findShape(0xFF405060), haylen::math::Rect2D(tile.x, tile.y, 100.0F, 6.0F));
    const haylen::ui::DrawListPlayer::Drawn drawn = test::UiFixture::inspect(getUi());
    const auto sales = std::ranges::find_if(drawn.texts, [](const haylen::ui::DrawListPlayer::DrawnText& text) { return text.content == "Sales"; });
    ASSERT_NE(sales, drawn.texts.end());
    EXPECT_EQ(sales->style.color, haylen::math::Color::fromHex(0xFF708090));

    gui->set("tile", haylen::core::Json::parse(R"({"variant": "good"})"));
    frames();
    EXPECT_EQ(findShape(0xFF33AA55), haylen::math::Rect2D(tile.x, tile.y, 100.0F, 6.0F));
    EXPECT_FALSE(findShape(0xFF405060).has_value());

    // clang-format off
    script.runLua(R"(
        ui.addComponent('lostBox', {paint = function(_, bounds, list) list[1] = {draw = 'box', bounds = bounds} end})
        ui.addComponent('strangeBox', {parts = {'bar'}, paint = function(_, bounds, list) list[1] = {draw = 'box', part = 'knob', bounds = bounds} end})
    )");
    // clang-format on
    EXPECT_NE(paintError("lostBox").find("needs its \"part\""), std::string::npos);
    EXPECT_NE(paintError("strangeBox").find("names the part \"knob\", which the \"parts\" of the kind do not hold."), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('knobTile', {parts = {'bar'}, style = {knob = {background = '#FFFFFF'}}, build = print})").find("names no part of a \"knobTile\""), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('knobTile', {variants = {good = {knob = {background = '#FFFFFF'}}}, build = print})").find("The property \"variants.good.knob\" of a \"knobTile\""), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('knobTile', {variants = 2, build = print})").find("must map the name of each variant to its style"), std::string::npos);
}

// A kind of a script declares style properties, which its style, its variants and the theme set for the node and its parts, and its function `paint` reads them in the style that it receives and runs again when they change.
TEST_F(ComponentTest, PaintsAKindOfAScriptWithTheStylePropertiesItDeclares) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        trackWidth = 0
        ui.addComponent('gauge', {
            parts = {'track'},
            styleProperties = {needle = '#C0392B', needleWidth = 3},
            style = {properties = {needle = '#2E9E62'}, track = {properties = {needleWidth = 2}}},
            variants = {warn = {properties = {needle = '#E67E22', needleWidth = 5}}},
            paint = function(_, bounds, list, style)
                list[#list + 1] = {draw = 'shape', bounds = {x = 0, y = 0, width = style.needleWidth, height = bounds.height}, color = style.needle}
                trackWidth = style.track.needleWidth
            end,
        })
    )");
    // clang-format on
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "gauge", "id": "fuel", "width": 200, "height": 40}]})");
    frames();
    const haylen::math::Rect2D fuel = getBounds(*gui, "fuel");
    EXPECT_EQ(findShape(0xFF2E9E62), haylen::math::Rect2D(fuel.x, fuel.y, 3.0F, 40.0F));
    EXPECT_EQ(script.lua("return tostring(trackWidth == 2)"), "true");

    gui->set("fuel", haylen::core::Json::parse(R"({"variant": "warn"})"));
    frames();
    EXPECT_EQ(findShape(0xFFE67E22), haylen::math::Rect2D(fuel.x, fuel.y, 5.0F, 40.0F));

    EXPECT_THROW(gui->set("fuel", haylen::core::Json::parse(R"({"style": {"properties": {"needles": "#FFFFFF"}}})")), std::invalid_argument);
    EXPECT_NE(script.lua("ui.addComponent('dial', {styleProperties = {needle = true}, build = print})").find("takes a color or a finite number as its initial value."), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('dial', {parts = {'needle'}, styleProperties = {needle = 1}, build = print})").find("has the name of a part of the kind."), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('dial', {styleProperties = {needle = 1}, style = {properties = {needle = 'accent'}}, build = print})").find("takes a number, as the style property \"needle\" of a \"dial\" does."), std::string::npos);
}

// A script describes to screen readers the pieces that a play area draws, every frame if it likes, and hears the actions of a screen reader on them as an event of the node.
TEST_F(ComponentTest, DescribesTheElementsThatAPlayAreaDrawsFromLua) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        accessibility = require('haylen.accessibility')
        accessibility.setTreeEnabled(true)
        acted = ''
        board = ui.mount(ui.column{ui.playArea{id = 'board', accessibilityLabel = 'Board', width = 300, height = 200, onAccessibilityAction = function(event)
            acted = event.element .. ' ' .. event.action
        end}}, {placement = 'screen'})
        pieces = {
            {id = 'rook', bounds = {x = 10, y = 10, width = 40, height = 40}, role = 'button', roleDescription = 'Chess piece', label = 'Rook', selected = true, actions = {'activate'}},
            {id = 'rookMoves', parent = 'rook', bounds = {x = 10, y = 60, width = 40, height = 40}, role = 'text', label = 'Three moves'},
        }
        board:describeElements('board', pieces)
        function find(label)
            for _, element in ipairs(accessibility.elements()) do
                if element.label == label then return element end
            end
        end
    )");
    // clang-format on
    script.frames(2);
    EXPECT_EQ(script.lua("local rook = find('Rook') return rook.role .. ' ' .. rook.roleDescription .. ' ' .. tostring(rook.selected) .. ' ' .. tostring(find('Three moves').parent == rook.id) .. ' ' .. tostring(rook.parent == find('Board').id)"), "button Chess piece true true true");

    script.runLua("board:describeElements('board', pieces) accessibility.perform(find('Rook').id, 'activate')");
    script.frames(2);
    EXPECT_EQ(script.lua("return acted"), "rook activate");

    EXPECT_NE(script.lua("board:describeElements('board', {{id = 'pawn', size = 2}})").find("Unknown option \"size\"."), std::string::npos);
    EXPECT_NE(script.lua("board:describeElements('board', {{id = 'pawn', actions = {'replaceText'}}})").find("takes the states"), std::string::npos);
    EXPECT_NE(script.lua("board:describeElements('board', {'pawn'})").find("holds element tables, not a string."), std::string::npos);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A script edits a long document through the commands of the editor, hears whether its text is the saved one and reads the text back whole.
TEST_F(ComponentTest, EditsADocumentOfAScriptThroughTheCommandsOfTheEditor) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        saved = nil
        doc = ui.mount(ui.column{ui.textEditor{id = 'code', document = 'main.lua', value = 'one\ntwo\nthree', onChange = function(event)
            saved = event.saved
        end}}, {placement = 'screen'})
    )");
    // clang-format on
    script.frames(1);
    script.runLua("doc:command('code', 'markSaved') doc:command('code', 'goToLine', {line = 3}) doc:command('code', 'focus')");
    script.frames(2);
    getEngine().handleEvent({.type = haylen::platform::Event::Type::Character, .character = U'>'});
    script.frames(2);
    EXPECT_EQ(script.lua("return doc:get('code').value .. ' ' .. tostring(saved)"), "one\ntwo\n>three false");

    script.runLua("doc:command('code', 'undo')");
    script.frames(2);
    EXPECT_EQ(script.lua("return tostring(saved)"), "true");
    EXPECT_NE(script.lua("doc:command('code', 'goToLine', {line = 0})").find("The \"goToLine\" command of a \"textEditor\" takes a table with \"line\", the number of a line from 1."), std::string::npos);
    EXPECT_NE(script.lua("doc:command('code', 'undo', {steps = 2})").find("The \"undo\" command of a \"textEditor\" takes no arguments."), std::string::npos);
}

// A script gives a code editor rules of its own, marks and decorates its lines and folds its blocks.
TEST_F(ComponentTest, DecoratesFoldsMapsAndComparesACodeEditorOfAScript) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        doc = ui.mount(ui.column{ui.codeEditor{id = 'code', value = 'let x', codeLanguage = {name = 'tiny', keywords = {keyword = {'let'}}}, markers = {{line = 1}, {line = 1, kind = 'warning'}}}}, {placement = 'screen'})
    )");
    // clang-format on
    script.frames(2);
    EXPECT_EQ(script.lua("local code = doc:get('code') return code.codeLanguage.name .. ' ' .. code.markers[1].kind .. ' ' .. code.markers[2].kind .. ' ' .. tostring(code.lineNumbers)"), "tiny breakpoint warning true");
    EXPECT_NE(script.lua("doc:set('code', {codeLanguage = 'cobol'})").find("The property \"codeLanguage\" of a \"codeEditor\" names the built-in rules \"lua\", \"json\" or \"shader\", or is a table of rules."), std::string::npos);
    script.runLua("doc:set('code', {minimap = true, decorations = {{line = 1, from = 1, to = 3, severity = 'warning', message = 'Unknown.'}}}) doc:command('code', 'foldAll')");
    script.frames(1);
    EXPECT_EQ(script.lua("local code = doc:get('code') local item = code.decorations[1] return tostring(code.minimap) .. ' ' .. item.severity .. ' ' .. item.from .. ' ' .. item.to .. ' ' .. item.message"), "true warning 1 3 Unknown.");
    EXPECT_EQ(script.lua("doc:set('code', {compare = {text = 'let y', view = 'sideBySide'}}) local compare = doc:get('code').compare return compare.text .. ' ' .. compare.view"), "let y sideBySide");
    EXPECT_NE(script.lua("doc:set('code', {compare = {text = 'let y', view = 'split'}})").find("The property \"compare\" of a \"codeEditor\" must be a table such as"), std::string::npos);
    EXPECT_NE(script.lua("doc:command('code', 'unfold', {line = 'one'})").find("The \"unfold\" command of a \"codeEditor\" takes a table with \"line\", the number of a line from 1."), std::string::npos);
    EXPECT_NE(script.lua("doc:set('code', {markers = {{line = 0}}})").find("The property \"markers\" of a \"codeEditor\" takes the number of a line from 1 in \"line\" of every mark."), std::string::npos);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A script styles the text of a rich text editor through its commands, hears the format at the caret and reads the styles back as markup.
TEST_F(ComponentTest, StylesTheTextOfARichTextEditorOfAScript) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        formats = {}
        doc = ui.mount(ui.column{ui.richTextEditor{id = 'notes', markup = 'Milk [lb]2[rb]', onFormat = function(event)
            formats[#formats + 1] = tostring(event.bold) .. ' ' .. event.list
        end}}, {placement = 'screen'})
    )");
    // clang-format on
    script.frames(2);
    script.runLua("doc:command('notes', 'selectAll') doc:command('notes', 'bold') doc:command('notes', 'list', {kind = 'bullet'})");
    script.frames(2);
    EXPECT_EQ(script.lua("return doc:get('notes').markup .. ' ' .. doc:get('notes').value"), "[ul][b]Milk [lb]2[rb][/b][/ul] Milk [2]");
    EXPECT_EQ(script.lua("return formats[1] .. ', ' .. formats[#formats]"), "false none, true bullet");
    EXPECT_NE(script.lua("doc:set('notes', {markup = '[img=a.png]'})").find("The property \"markup\" of a \"richTextEditor\" holds an image, an icon or a pause, which the rich text editor does not edit."), std::string::npos);
    EXPECT_NE(script.lua("doc:command('notes', 'list', {kind = 'none'})").find("The \"list\" command of a \"richTextEditor\" takes a table with \"kind\", \"bullet\" or \"numbered\"."), std::string::npos);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

} // namespace haylen::lua::ui
