#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

#include "haylen/input/Key.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/NavigationStack.hpp"
#include "haylen/ui/Presentation.hpp"
#include "haylen/ui/Scaling.hpp"
#include "support/LuaUiFixture.hpp"
#include "support/RecordingScreen.hpp"

namespace haylen::lua::ui {

// The frame of an app: a bar of 80 units on top with a button, and the middle under it, split into a list and a detail, where the screens lay out, with a picture in the package that a screen shows, which arrives some frames after the screen first draws.
class NavigationTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    NavigationTest() : LuaUiFixture({{"content/icons/square.svg", R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><rect width="100" height="100" fill="#3366FF"/></svg>)"}}) {
        frame = mount(R"({"kind": "column", "gap": 0, "children": [{"kind": "row", "id": "bar", "height": 80, "children": [{"kind": "button", "id": "home", "text": "Home"}]}, {"kind": "row", "id": "middle", "grow": 1, "gap": 0, "align": "stretch", "children": [{"kind": "column", "id": "list", "grow": 1, "align": "stretch"}, {"kind": "column", "id": "detail", "grow": 1, "align": "stretch"}]}]})");
    }

    std::shared_ptr<test::RecordingScreen> make(const std::string& name) {
        return std::make_shared<test::RecordingScreen>(getUi(), name, log);
    }

    [[nodiscard]] haylen::ui::Navigation& getNavigation() {
        return getUi().getNavigation();
    }

    [[nodiscard]] haylen::ui::Region getArea(const std::string& node) const {
        return {.gui = frame, .node = node};
    }

    // Runs the frames of a transition of the default duration and one more.
    void settle() {
        frames(30);
    }

    // Makes the window as narrow as a phone in portrait, with one UI unit for each point of the screen.
    void usePhone() {
        getFixture().device().resize({480.0F, 1000.0F});
        getUi().setScaling({.mode = haylen::ui::Scaling::Mode::Physical, .factor = 1.0F});
        frames(3);
    }

    std::shared_ptr<haylen::ui::Gui> frame;
    std::vector<std::string> log;
};

// An effect that a script adds poses the screens of the transitions that name it, and an effect named after a built-in one covers it until its connection ends.
TEST_F(NavigationTest, PosesTheScreensWithAnEffectThatAScriptAdds) {
    const auto home = make("home");
    const auto profile = make("profile");
    const auto settings = make("settings");
    const std::shared_ptr<haylen::ui::NavigationStack> stack = getNavigation().createStack(getArea("list"), home);
    frames(2);
    const haylen::math::Rect2D list = getBounds(*frame, "list");
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        m = require('haylen.math')
        drop = ui.addNavigationEffect('slide', function(frame)
            return {offset = m.vec2(0, 100 * frame.distance)}
        end)
    )");
    // clang-format on

    stack->push(profile);
    frames(8);
    ASSERT_TRUE(stack->isTransitioning());
    EXPECT_FLOAT_EQ(getBounds(*profile->getGui(), "open").x, list.x);
    EXPECT_GT(getBounds(*profile->getGui(), "open").y, list.y);
    settle();
    EXPECT_FLOAT_EQ(getBounds(*profile->getGui(), "open").y, list.y);

    getFixture().runLua("drop:disconnect()");
    stack->push(settings);
    frames(8);
    ASSERT_TRUE(stack->isTransitioning());
    EXPECT_GT(getBounds(*settings->getGui(), "open").x, list.x);
    EXPECT_FLOAT_EQ(getBounds(*settings->getGui(), "open").y, list.y);
}

// A style that a script adds lays out the presentations that name it, may make them another style on a frame, and its end takes its presentations away at once.
TEST_F(NavigationTest, LaysOutAPresentationWithAStyleThatAScriptAdds) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        m = require('haylen.math')
        side = ui.addPresentationStyle('side', {
            modeless = true,
            transition = {effect = 'fade'},
            adapt = function(frame)
                if frame.compact then
                    return 'sheet'
                end
            end,
            layout = function(frame)
                local width = frame.width or 300
                local panel = m.rect2d(frame.safe.x + frame.safe.width - width, frame.safe.y, width, frame.safe.height)
                return {area = panel, surface = panel, shadow = true, backdrop = false}
            end,
        })
    )");
    // clang-format on

    const auto panel = make("panel");
    const std::shared_ptr<haylen::ui::Presentation> shown = getNavigation().present(panel, {.style = "side", .modal = false, .width = 400.0F});
    settle();
    const haylen::math::Rect2D safe = getUi().getBackend().getLiftedSafeRect();
    EXPECT_FLOAT_EQ(getBounds(*panel->getGui(), "open").x, safe.getRight() - 400.0F);
    EXPECT_EQ(getFixture().lua("return ui.presentations()[1].style"), "side");

    usePhone();
    settle();
    const haylen::math::Rect2D phone = getUi().getBackend().getLiftedSafeRect();
    EXPECT_FLOAT_EQ(getBounds(*panel->getGui(), "open").x, phone.x);

    getFixture().runLua("side:disconnect()");
    settle();
    EXPECT_TRUE(shown->isDismissed());
    EXPECT_EQ(shown->getReason(), haylen::ui::Presentation::Reason::Owner);
}

// A tab whose root asks for a login first leaves the login selected, and one whose root closes the tabs opens nothing.
TEST_F(NavigationTest, KeepsTheSelectionThatTheRootOfATabMakes) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        local function build() return ui.column{ui.label{text = 'Screen'}} end
        local function open() return {build = build} end
        frame = ui.mount(ui.column{ui.column{id = 'side', grow = 1, align = 'stretch'}}, {placement = 'screen'})
        changes = {}
        tabs = ui.newNavigationTabs{gui = frame, id = 'side', tabs = {
            {id = 'home', root = open},
            {id = 'account', root = function() tabs:select('login') return open() end},
            {id = 'login', root = open},
            {id = 'leave', root = function() tabs:close() return open() end},
        }, onChange = function(event) changes[#changes + 1] = event.previous .. ' to ' .. event.selected end}
        tabs:select('account')
        selected = tabs.selected
        tabs:select('leave')
    )");
    // clang-format on
    EXPECT_EQ(getFixture().lua("return selected .. ', ' .. table.concat(changes, ', ') .. ', ' .. tostring(tabs.closed)"), "login, home to login, true");
}

// A hook that only hides the stack finishes the change, and the handlers of the stack still hear it.
TEST_F(NavigationTest, TellsAChangeWhoseHookHidesTheStack) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        frame = ui.mount(ui.column{ui.column{id = 'middle', grow = 1, align = 'stretch'}}, {placement = 'screen'})
        changes = {}
        Home = {build = function() return ui.column{ui.label{text = 'Home'}} end, disappear = function() stack.shown = false end}
        Next = {build = function() return ui.column{ui.label{text = 'Next'}} end}
        stack = ui.newNavigationStack{gui = frame, id = 'middle', root = Home, onChange = function(event) changes[#changes + 1] = event.size end}
    )");
    // clang-format on
    frames(2);
    getFixture().runLua("stack:push(Next)");
    EXPECT_EQ(getFixture().lua("return table.concat(changes, ' ') .. ' ' .. tostring(stack.shown) .. ' ' .. tostring(stack.top == Next)"), "1 2 false true");
}

// Screens are tables of classes of `ui.Screen`, whose fields name their GUI and their stack, and the stack, the tabs and the presentation report their changes.
TEST_F(NavigationTest, NavigatesFromLua) {
    // clang-format off
    getFixture().runLua(R"(
        local haylen = require('haylen')
        ui = require('haylen.ui')
        log = {}
        Page = haylen.class('Page', ui.Screen)
        function Page:init(name) self.name = name end
        function Page:build() return ui.column{ui.button{id = 'open', text = self.name}} end
        function Page:appeared() log[#log + 1] = self.name .. ':appeared' end
        function Page:remove() log[#log + 1] = self.name .. ':remove' end
        frame = ui.mount(ui.column{gap = 0, ui.row{height = 80, ui.label{text = 'Bar'}}, ui.column{id = 'middle', grow = 1}, ui.column{id = 'side', grow = 1}}, {placement = 'screen'})
        changes = 0
        stack = ui.newNavigationStack{gui = frame, id = 'middle', root = Page('home'), onChange = function(event) changes = changes + 1 lastTop = event.top end}
        profile = Page('profile')
        stack:push(profile, {effect = 'fade', duration = 0.2})
    )");
    // clang-format on
    EXPECT_EQ(getFixture().lua("return tostring(profile.stack == stack) .. ui.screenState(profile) .. stack.size"), "trueappearing2");
    frames(20);
    EXPECT_EQ(getFixture().lua("return ui.screenState(profile) .. tostring(lastTop == profile) .. changes .. tostring(profile.gui.mounted)"), "showntrue2true");
    EXPECT_EQ(getFixture().lua("return tostring(stack.canGoBack) .. tostring(ui.canGoBack()) .. tostring(ui.goBack())"), "truetruetrue");
    frames(30);
    EXPECT_EQ(getFixture().lua("return ui.screenState(profile) .. tostring(profile.stack) .. table.concat(log, ',')"), "removednilhome:appeared,profile:appeared,home:appeared,profile:remove");

    // clang-format off
    getFixture().runLua(R"(
        tabs = ui.newNavigationTabs{gui = frame, id = 'side', tabs = {{id = 'a', root = function() return Page('a') end}, {id = 'b', root = function() return Page('b') end}}, onChange = function(event) picked = event.selected .. event.previous end}
        tabs:select('b')
        sheet = ui.present(Page('compose'), {style = 'dialog', onDismiss = function(event) closed = event.presentation == sheet end})
    )");
    // clang-format on
    frames(20);
    EXPECT_EQ(getFixture().lua("return picked .. tabs.current.top.name .. tostring(sheet.screen.presentation == sheet) .. sheet.style"), "babtruedialog");
    getFixture().runLua("sheet:dismiss()");
    frames(20);
    EXPECT_EQ(getFixture().lua("return tostring(closed) .. tostring(sheet.dismissed) .. ui.screenState(sheet.screen)"), "truetrueremoved");

    // The stack of a tab that does not show takes changes, a deep link replaces every screen of a stack, and a split shows its detail and takes it away.
    // clang-format off
    getFixture().runLua(R"(
        tabs:stack('a'):push(Page('song'))
        stack:replaceAll({Page('inbox'), Page('chat')}, {effect = 'none'})
        pane = ui.mount(ui.row{ui.column{id = 'list', grow = 1}, ui.column{id = 'detail', grow = 1}}, {placement = 'screen'})
        split = ui.newNavigationSplit{primary = {gui = pane, id = 'list'}, detail = {gui = pane, id = 'detail'}, root = Page('people')}
        person = Page('person')
        split:showDetail(person)
    )");
    // clang-format on
    frames(20);
    EXPECT_EQ(getFixture().lua("return tostring(tabs:stack('b') == tabs.current) .. ' ' .. tabs:stack('a').top.name .. ' ' .. stack.size .. ' ' .. stack.screens[1].name .. ' ' .. stack.top.name .. ' ' .. tostring(split.hasDetail)"), "true song 2 inbox chat true");
    getFixture().runLua("split:clearDetail()");
    frames(20);
    EXPECT_EQ(getFixture().lua("return tostring(split.hasDetail) .. ' ' .. ui.screenState(person)"), "false removed");
}

// A back hook that pops its stack itself takes the back, so the screen under it stays.
TEST_F(NavigationTest, PopsOnceForABackHookThatPopsItself) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        local function build() return ui.column{ui.button{id = 'open', text = 'Open'}} end
        frame = ui.mount(ui.column{ui.column{id = 'side', grow = 1, align = 'stretch'}}, {placement = 'screen'})
        stack = ui.newNavigationStack{gui = frame, id = 'side', root = {build = build}}
        stack:push({build = build})
        stack:push({build = build, back = function() stack:pop({effect = 'fade'}) end})
    )");
    // clang-format on
    frames(30);
    EXPECT_TRUE(getNavigation().goBack());
    frames(30);
    EXPECT_EQ(getFixture().lua("return stack.size"), "2");
}

// A presentation that its owner ends leaves without running the handlers of that owner, and its result rejects with the code `cancelled`, since nobody chose it.
TEST_F(NavigationTest, DismissesThePresentationOfAnOwnerThatEndsWithoutItsHandlers) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        local function build() return ui.column{ui.button{id = 'open', text = 'Open'}} end
        frame = ui.mount(ui.column{ui.column{id = 'side', grow = 1, align = 'stretch'}}, {placement = 'screen'})
        detail = {build = build}
        stack = ui.newNavigationStack{gui = frame, id = 'side', root = {build = build}}
        stack:push(detail)
        sheet = ui.present({build = build}, {owner = detail, onDismiss = function() heard = true end})
        require('async').spawn(function()
            local value, message, failure = sheet.result:await()
            outcome = tostring(value) .. ' ' .. failure.code .. ' ' .. message
        end)
    )");
    // clang-format on
    frames(30);
    getFixture().runLua("stack:pop()");
    frames(30);
    EXPECT_EQ(getFixture().lua("return tostring(sheet.dismissed) .. ' ' .. tostring(heard)"), "true nil");
    EXPECT_EQ(getFixture().lua("return outcome"), "nil cancelled The presentation ended with its owner.");
}

// Closed tabs, splits and routers let go of the functions of the app that made their screens, so what those functions hold is collected.
TEST_F(NavigationTest, LetsGoOfTheFactoriesOfWhatCloses) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        local function build() return ui.column{ui.button{id = 'open', text = 'Open'}} end
        frame = ui.mount(ui.column{ui.column{id = 'side', grow = 1, align = 'stretch'}, ui.column{id = 'list', grow = 1, align = 'stretch'}, ui.column{id = 'detail', grow = 1, align = 'stretch'}}, {placement = 'screen'})
        held = setmetatable({}, {__mode = 'k'})
        do
            local later = {build = build}
            local token = {}
            local empty = {build = build}
            local routed = {build = build}
            held[later] = true
            held[token] = true
            held[empty] = true
            held[routed] = true
            tabs = ui.newNavigationTabs{gui = frame, id = 'side', tabs = {{id = 'home', root = function() return {build = build} end}, {id = 'later', root = function() return later end}}, onChange = function() return token end}
            split = ui.newNavigationSplit{primary = {gui = frame, id = 'list'}, detail = {gui = frame, id = 'detail'}, root = {build = build}, collapsed = true, placeholder = function() return empty end}
            router = ui.newRouter{tabs = tabs, routes = {{name = 'a', path = 'a', screen = function() return routed end}}}
        end
    )");
    // clang-format on
    frames(2);
    getFixture().runLua("router:close() split:close() tabs:close() collectgarbage() collectgarbage()");
    EXPECT_EQ(getFixture().lua("return tostring(next(held))"), "nil");
}

// A presentation dismissed while it arrives tells its screen that it appeared first, and a dismissal from that hook is the one that stands.
TEST_F(NavigationTest, KeepsTheDismissalOfTheHookThatTellsTheScreenItAppeared) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        hooks = {}
        Page = {
            build = function() return ui.column{ui.label{text = 'Page'}} end,
            appeared = function() hooks[#hooks + 1] = 'appeared' sheet:dismiss({result = 'inner'}) end,
            disappear = function() hooks[#hooks + 1] = 'disappear' end,
        }
        sheet = ui.present(Page, {onDismiss = function(event) hooks[#hooks + 1] = 'dismissed ' .. event.result end})
        sheet:dismiss({result = 'outer'})
    )");
    // clang-format on
    frames(40);
    EXPECT_EQ(getFixture().lua("return table.concat(hooks, ', ')"), "appeared, disappear, dismissed inner");
    EXPECT_TRUE(getNavigation().getPresentations().empty());
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A presentation dismissed while it arrives goes back from where it shows, and one dismissed before it showed leaves unseen.
TEST_F(NavigationTest, SendsAPresentationBackFromWhereItIs) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        nearest = 1
        ui.addNavigationEffect('watched', function(frame)
            nearest = math.min(nearest, frame.distance)
            return {opacity = 1 - frame.distance}
        end)
        function open() return ui.present({build = function() return ui.column{ui.label{text = 'Loading'}} end}, {transition = {effect = 'watched', duration = 1}}) end
        sheet = open()
    )");
    // clang-format on
    frames(20);
    getFixture().runLua("reached = nearest sheet:dismiss()");
    frames(80);
    EXPECT_EQ(getFixture().lua("return tostring(reached > 0 and reached < 1) .. ' ' .. tostring(nearest == reached)"), "true true");
    EXPECT_TRUE(getNavigation().getPresentations().empty());

    getFixture().runLua("nearest = 1 open():dismiss()");
    frames(80);
    EXPECT_EQ(getFixture().lua("return tostring(nearest == 1)"), "true");
    EXPECT_TRUE(getNavigation().getPresentations().empty());
}

// A change that starts while a splash gives its place away works on the screens that the splash leaves, and a stack that closes there keeps no screen.
TEST_F(NavigationTest, ChangesTheScreensThatTheHooksOfTheChangeBeforeLeave) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        local function build() return ui.column{ui.label{text = 'Screen'}} end
        frame = ui.mount(ui.column{ui.column{id = 'side', grow = 1, align = 'stretch'}}, {placement = 'screen'})
        removed = 0
        function open()
            local stack = ui.newNavigationStack{gui = frame, id = 'side', root = {name = 'root', build = build}}
            stack:push({name = 'splash', build = build, remove = function() removed = removed + 1 end, appeared = function() stack:replace({name = 'home', build = build}) end})
            return stack
        end
        function names(stack)
            local list = {}
            for _, screen in ipairs(stack.screens) do list[#list + 1] = screen.name end
            return table.concat(list, ' ')
        end
        pushed = open()
        pushed:push({name = 'link', build = build})
        closing = open()
        closing:close()
    )");
    // clang-format on
    EXPECT_EQ(getFixture().lua("return names(pushed) .. ', ' .. tostring(closing.transitioning) .. ', ' .. removed"), "root home link, false, 2");
}

// A detail that takes itself away as it appears leaves the list, whether the split is collapsed or not, and a detail that the split refuses leaves the placeholder.
TEST_F(NavigationTest, ClearsADetailFromTheHookThatShowsIt) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        local function build() return ui.column{ui.label{text = 'Screen'}} end
        frame = ui.mount(ui.row{ui.column{id = 'list', grow = 1}, ui.column{id = 'detail', grow = 1}}, {placement = 'screen'})
        outcome = {}
        for _, collapsed in ipairs{true, false} do
            local list = {build = build}
            local split = ui.newNavigationSplit{primary = {gui = frame, id = 'list'}, detail = {gui = frame, id = 'detail'}, root = list, collapsed = collapsed, placeholder = function() return {build = build} end}
            split:showDetail({build = build, appear = function() split:clearDetail() end})
            outcome[#outcome + 1] = tostring(split.hasDetail) .. ' ' .. split.primary.size
            pcall(split.showDetail, split, list)
            outcome[#outcome + 1] = tostring(split.hasDetail)
            split:close()
        end
    )");
    // clang-format on
    EXPECT_EQ(getFixture().lua("return table.concat(outcome, ', ')"), "false 1, false, false 1, false");
}

// A screen that has nothing to ask dismisses its presentation as it appears, and whoever presented it hears it all the same.
TEST_F(NavigationTest, TellsADismissalOfTheHookThatShowsTheScreen) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        Only = {
            build = function() return ui.column{ui.label{text = 'Only'}} end,
            appear = function(self) self.presentation:dismiss({result = 'only', transition = {duration = 0}}) end,
        }
        ui.present(Only, {onDismiss = function(event) heard = event.result .. ' ' .. event.reason end})
    )");
    // clang-format on
    EXPECT_EQ(getFixture().lua("return heard"), "only dismissed");
}

// A stack whose root fails to join closes, so it lets go of its handler.
TEST_F(NavigationTest, ClosesAStackFromLuaWhoseRootFails) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        frame = ui.mount(ui.column{ui.column{id = 'left', grow = 1, align = 'stretch'}, ui.column{id = 'right', grow = 1, align = 'stretch'}}, {placement = 'screen'})
        shown = {build = function() return ui.column{ui.label{text = 'Shown'}} end}
        first = ui.newNavigationStack{gui = frame, id = 'left', root = shown}
        held = setmetatable({}, {__mode = 'k'})
        do
            local token = {}
            held[token] = true
            created, failure = pcall(ui.newNavigationStack, {gui = frame, id = 'right', root = shown, onChange = function() return token end})
        end
    )");
    // clang-format on
    EXPECT_EQ(getFixture().lua("return tostring(created)"), "false");
    EXPECT_NE(getFixture().lua("return failure").find("The screen already shows in another navigation stack or in a presentation."), std::string::npos);
    getFixture().runLua("collectgarbage() collectgarbage()");
    EXPECT_EQ(getFixture().lua("return tostring(next(held))"), "nil");
}

// A sheet reports its detents and changes them from Lua, a presented flow hands its result to the promise of its presentation, and an alert resolves with the action the person chose.
TEST_F(NavigationTest, PresentsSheetsAlertsAndTheirResultsFromLua) {
    // clang-format off
    getFixture().runLua(R"(
        local async = require('async')
        ui = require('haylen.ui')
        Page = {build = function() return ui.column{ui.button{id = 'open', text = 'Open'}} end}
        frame = ui.mount(ui.column{ui.button{id = 'share', text = 'Share'}}, {placement = 'screen'})
        sheet = ui.present(Page, {detents = {'medium', 'large', 320}, detent = 2, onDetentChange = function(event) moved = event.detent end, onDismiss = function(event) left = event.result.color .. ' ' .. event.reason end})
        async.spawn(function() picked = sheet.result:await().color end)
        alert = ui.presentAlert{title = 'Delete the song?', actions = {{id = 'keep', text = 'Keep', role = 'cancel'}, {id = 'delete', text = 'Delete', role = 'destructive'}}}
        async.spawn(function() answer = alert.result:await() end)
    )");
    // clang-format on
    frames(30);
    EXPECT_EQ(getFixture().lua("return sheet.detent .. ' ' .. tostring(sheet.modal) .. ' ' .. sheet.style"), "2 true sheet");
    // The sheet tells of its new detent once it rests there.
    getFixture().runLua("sheet.detent = 1");
    EXPECT_EQ(getFixture().lua("return tostring(moved)"), "nil");
    frames(30);
    EXPECT_EQ(getFixture().lua("return tostring(moved)"), "1");

    key(haylen::input::Key::Escape);
    frames(30);
    EXPECT_EQ(getFixture().lua("return tostring(answer)"), "keep");
    getFixture().runLua("sheet:dismiss({result = {color = 'teal'}, transition = {effect = 'fade', duration = 0.1}})");
    frames(30);
    EXPECT_EQ(getFixture().lua("return picked .. ' ' .. left .. ' ' .. tostring(sheet.dismissed)"), "teal teal dismissed true");

    // clang-format off
    getFixture().runLua(R"(
        menu = ui.presentAlert{style = 'actionSheet', anchor = {gui = frame, id = 'share'}, actions = {{id = 'copy', text = 'Copy link'}}}
        side = ui.present(Page, {style = 'drawer', width = 500})
    )");
    // clang-format on
    frames(30);
    EXPECT_EQ(getFixture().lua("return menu.style .. ' ' .. side.style .. ' ' .. tostring(menu.dismissible)"), "popover drawer true");
    EXPECT_EQ(getFixture().lua("local shown = ui.presentations() return tostring(shown[#shown] == side) .. ' ' .. tostring(shown[#shown - 1] == menu)"), "true true");
    EXPECT_NE(getFixture().lua("ui.present(Page, {detents = {'half'}})").find("A detent is \"medium\", \"large\", \"fit\" or a height in UI units, not half."), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.present(Page, {detents = {'large'}, detent = 3})").find("from 1 to 1"), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.present({build = Page.build}, {style = 'popover'})").find("A presentation of the style \"popover\" needs the node it points at as its anchor."), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.presentAlert{title = 'Hi'}").find("An alert lists its actions in \"actions\""), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.presentAlert{actions = {{id = 'ok', role = 'maybe'}}}").find("maybe"), std::string::npos);
    EXPECT_NE(getFixture().lua("side:dismiss({result = function() end})").find("cannot be converted to JSON"), std::string::npos);
}

// The edge of a stack follows the stack, then the choice for every stack, then the system.
TEST_F(NavigationTest, ChoosesTheEdgeThatGoesBackFromLua) {
    usePhone();
    getFixture().runLua("ui = require('haylen.ui') Page = require('haylen').class('Page', ui.Screen) function Page:build() return ui.column{} end frame = ui.mount(ui.column{id = 'middle', width = 480, height = 1000}, {placement = 'screen'}) stack = ui.newNavigationStack{gui = frame, id = 'middle', root = Page(), edgeBack = false} stack:replaceAll({Page(), Page()}, {effect = 'none'})");
    // clang-format off
    const auto swipe = [this] {
        using Type = haylen::platform::Event::Type;
        const float scale = getUi().getBackend().getScale();
        frames(1);
        for (int step = 0; step <= 8; ++step) {
            touch(step == 0 ? Type::TouchBegan : Type::TouchMoved, 1, haylen::math::Vec2{4.0F + 50.0F * static_cast<float>(step), 500.0F} * scale);
            frames(1);
        }

        touch(Type::TouchEnded, 1, haylen::math::Vec2{404.0F, 500.0F} * scale);
        settle();
        return getFixture().lua("return stack.size .. ' ' .. tostring(stack.edgeBack)");
    };
    // clang-format on
    getFixture().runLua("ui.setEdgeBack(true)");
    EXPECT_EQ(swipe(), "2 false");
    getFixture().runLua("stack.edgeBack = nil");
    EXPECT_EQ(swipe(), "1 nil");
}

TEST_F(NavigationTest, ReportsMistakesFromLua) {
    getFixture().runLua("ui = require('haylen.ui') frame = ui.mount(ui.column{ui.column{id = 'middle'}}, {placement = 'screen'}) stack = ui.newNavigationStack{gui = frame, id = 'middle'}");
    EXPECT_NE(getFixture().lua("ui.newNavigationStack{gui = frame, id = 'menu'}").find("no node with the id \"menu\""), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.newNavigationStack{gui = frame}").find("names the node of its area with \"id\""), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.newNavigationStack{gui = frame, id = 'middle', speed = 2}").find("Unknown option \"speed\""), std::string::npos);
    EXPECT_NE(getFixture().lua("stack:push(5)").find("A screen is a table with a \"build\" method, not number."), std::string::npos);
    EXPECT_NE(getFixture().lua("stack:push({build = function() end}, {speed = 1})").find("Unknown option \"speed\""), std::string::npos);
    EXPECT_NE(getFixture().lua("stack:push({build = function() end}, {effect = 'spin'})").find("No navigation effect is named \"spin\"."), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.present({build = function() end}, {style = 'popup'})").find("No presentation style is named \"popup\"."), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.addPresentationStyle('bare', {})").find("needs the function \"layout\""), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.newNavigationTabs{gui = frame, id = 'middle', tabs = {}}").find("at least one tab"), std::string::npos);

    // Durations, widths and heights are finite numbers.
    EXPECT_NE(getFixture().lua("stack:push({build = function() end}, {duration = 0 / 0})").find("The \"duration\" of a navigation transition is a finite number of seconds, 0 or more."), std::string::npos);
    EXPECT_NE(getFixture().lua("stack:push({build = function() end}, {duration = math.huge})").find("The \"duration\" of a navigation transition is a finite number of seconds, 0 or more."), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.present({build = function() end}, {detents = {0 / 0}})").find("The height of a detent must be finite and positive."), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.present({build = function() end}, {style = 'drawer', width = math.huge})").find("The widths and heights of a presentation must be finite and positive."), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.present({build = function() end}, {maxHeight = 0 / 0})").find("The widths and heights of a presentation must be finite and positive."), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.presentAlert{actions = {{id = 'keep'}}}").find("The action \"keep\" of an alert needs a text."), std::string::npos);
    EXPECT_TRUE(getNavigation().getPresentations().empty());
}

TEST_F(NavigationTest, NamesTheActionOfAnAlertThatIsNotATable) {
    EXPECT_NE(getFixture().lua("require('haylen.ui').presentAlert({title = 'Delete?', actions = {1}})").find("The item 1 of \"actions\" of \"presentAlert\" is invalid: table expected, got number."), std::string::npos);
}

// The app hears the back of a screen that has nothing to go back to at the root of the frame that it mounted around the screen, whatever holds the focus.
TEST_F(NavigationTest, SendsTheBackThatNoScreenTakesToTheFrameOfTheApp) {
    // clang-format off
    getFixture().runLua(R"(
        local ui = require('haylen.ui')
        local haylen = require('haylen')
        heard = 0
        outer = ui.mount(ui.column{onCancel = function() heard = heard + 1 end, ui.column{id = 'middle', grow = 1}}, {sharedFocus = true})
        local Inbox = haylen.class('Inbox', ui.Screen)
        function Inbox:build() return ui.column{ui.button{id = 'open', text = 'Open'}} end
        inbox = Inbox()
        ui.newNavigationStack{gui = outer, id = 'middle', root = inbox}
    )");
    // clang-format on
    settle();
    getFixture().runLua("inbox.gui:command('open', 'focus')");
    frames(2);
    ASSERT_EQ(getFixture().lua("return require('haylen.ui').focused().id"), "open");

    key(haylen::input::Key::Escape);
    frames(2);
    EXPECT_EQ(getFixture().lua("return heard"), "1");
}

} // namespace haylen::lua::ui
