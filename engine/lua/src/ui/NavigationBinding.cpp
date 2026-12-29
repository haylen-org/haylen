#include "ui/NavigationBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/ClassBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Message.hpp"
#include "haylen/ui/MessageStyle.hpp"
#include "haylen/ui/MessageStyles.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/NavigationEffects.hpp"
#include "haylen/ui/NavigationLink.hpp"
#include "haylen/ui/NavigationSplit.hpp"
#include "haylen/ui/NavigationStack.hpp"
#include "haylen/ui/NavigationTabs.hpp"
#include "haylen/ui/Presentation.hpp"
#include "haylen/ui/PresentationStyle.hpp"
#include "haylen/ui/PresentationStyles.hpp"
#include "haylen/ui/Screen.hpp"
#include "haylen/ui/Ui.hpp"
#include "runtime/Owners.hpp"
#include "toolkit/StackScope.hpp"
#include "ui/ScriptedNavigationEffect.hpp"
#include "ui/ScriptedPresentationStyle.hpp"
#include "ui/ScriptedScreen.hpp"
#include "ui/UiBinding.hpp"

namespace haylen::lua {

template <> struct Type<haylen::ui::NavigationStack> {
    static constexpr const char* kName = "haylen.NavigationStack";
    using Storage = std::shared_ptr<haylen::ui::NavigationStack>;
};

template <> struct Type<haylen::ui::NavigationTabs> {
    static constexpr const char* kName = "haylen.NavigationTabs";
    using Storage = std::shared_ptr<haylen::ui::NavigationTabs>;
};

template <> struct Type<haylen::ui::NavigationSplit> {
    static constexpr const char* kName = "haylen.NavigationSplit";
    using Storage = std::shared_ptr<haylen::ui::NavigationSplit>;
};

template <> struct Type<haylen::ui::Presentation> {
    static constexpr const char* kName = "haylen.Presentation";
    using Storage = std::shared_ptr<haylen::ui::Presentation>;
};

template <> struct Type<haylen::ui::Message> {
    static constexpr const char* kName = "haylen.Message";
    using Storage = std::shared_ptr<haylen::ui::Message>;
};

template <> struct Type<haylen::ui::Router> {
    static constexpr const char* kName = "haylen.Router";
    using Storage = std::shared_ptr<haylen::ui::Router>;
};

} // namespace haylen::lua

namespace haylen::lua::ui {

haylen::ui::Navigation& NavigationBinding::getNavigation(lua_State* L) {
    return UiBinding::getUi(L).getNavigation();
}

template <typename T> void NavigationBinding::pushObject(lua_State* L, const std::shared_ptr<T>& object) {
    if (!object) {
        lua_pushnil(L);
        return;
    }

    lua::Owners::pushWeakTable(L, kObjects, "v");
    if (lua_rawgetp(L, -1, object.get()) == LUA_TUSERDATA) {
        lua_remove(L, -2);
        return;
    }

    lua_pop(L, 1);
    lua::Userdata::emplace<T>(L, object);
    lua_pushvalue(L, -1);
    lua_rawsetp(L, -3, object.get());
    lua_remove(L, -2);
}

// The list is a copy, since a userdata that a push makes may run the collector, which may end a presentation or a message.
template <typename T> void NavigationBinding::pushObjects(lua_State* L, const std::vector<std::shared_ptr<T>>& objects) {
    const std::vector<std::shared_ptr<T>> copies = objects;
    lua_createtable(L, static_cast<int>(copies.size()), 0);
    for (std::size_t index = 0; index < copies.size(); ++index) {
        pushObject(L, copies[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

void NavigationBinding::pushStack(lua_State* L, const std::shared_ptr<haylen::ui::NavigationStack>& stack) {
    pushObject(L, stack);
}

void NavigationBinding::pushPresentation(lua_State* L, const std::shared_ptr<haylen::ui::Presentation>& presentation) {
    pushObject(L, presentation);
}

haylen::ui::Region NavigationBinding::readRegion(lua_State* L, int index, std::string_view option) {
    const int table = lua_absindex(L, index);
    haylen::ui::Region region;
    lua_getfield(L, table, "gui");
    region.gui = UiBinding::toGui(L, -1);
    if (!region.gui) {
        throw std::runtime_error(std::format("{} names the GUI that holds its area with \"gui\".", option));
    }

    lua_pop(L, 1);
    if (lua_getfield(L, table, "id") != LUA_TSTRING) {
        throw std::runtime_error(std::format("{} names the node of its area with \"id\".", option));
    }

    region.node = lua::Stack::read<std::string>(L, -1);
    lua_pop(L, 1);
    return region;
}

lua::Owners::Listener NavigationBinding::readListener(lua_State* L, std::string_view kind, Event event) {
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    if (haylen::core::EnumNames<Event>::fromName(name) != event) {
        throw std::invalid_argument(std::format("{} has no event \"{}\". Its only event is \"{}\".", kind, name, haylen::core::EnumNames<Event>::name(event)));
    }

    return lua::Owners::readListener(L, 3, 4);
}

template <typename Push> void NavigationBinding::tell(lua_State* L, const lua::Owners::Function& listener, const Push& push) {
    // clang-format off
    lua::Runtime::runReporting(L, [&] {
        const lua::StackScope scope(L);
        if (listener.push(L)) {
            push();
            lua::Runtime::protectedCall(L, 1, 0);
        }
    });
    // clang-format on
}

// Listens to a stack with `on('change', listener, {owner})`, which hears `{stack, top, size}` for every change of the list of screens, until the stack closes.
int NavigationBinding::stackOn(lua_State* L) {
    const std::shared_ptr<haylen::ui::NavigationStack>& stack = lua::Userdata::checkShared<haylen::ui::NavigationStack>(L, 1);
    const lua::Owners::Listener listener = readListener(L, "A navigation stack", Event::Change);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    haylen::core::Connection connection = stack->changed.connect([function = listener.function, main](haylen::ui::NavigationStack& changed) {
        tell(main, *function, [&] {
            lua_createtable(main, 0, 3);
            pushStack(main, changed.shared_from_this());
            lua_setfield(main, -2, "stack");
            ScriptedScreen::push(main, changed.getTop());
            lua_setfield(main, -2, "top");
            lua_pushinteger(main, static_cast<lua_Integer>(changed.size()));
            lua_setfield(main, -2, "size");
        });
    }, {.owner = listener.lifetime});
    // clang-format on
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

// Listens to tabs with `on('change', listener, {owner})`, which hears `{selected, previous}` for every other tab that shows, until the tabs close.
int NavigationBinding::tabsOn(lua_State* L) {
    const std::shared_ptr<haylen::ui::NavigationTabs>& tabs = lua::Userdata::checkShared<haylen::ui::NavigationTabs>(L, 1);
    const lua::Owners::Listener listener = readListener(L, "A set of navigation tabs", Event::Change);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    haylen::core::Connection connection = tabs->selectionChanged.connect([function = listener.function, main](const std::string& current, const std::string& previous) {
        tell(main, *function, [&] {
            lua_createtable(main, 0, 2);
            lua::Stack::push(main, current);
            lua_setfield(main, -2, "selected");
            lua::Stack::push(main, previous);
            lua_setfield(main, -2, "previous");
        });
    }, {.owner = listener.lifetime});
    // clang-format on
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

// Listens to a presentation with `on('detentChange', listener, {owner})`, which hears `{presentation, detent}` as its sheet rests at another detent, until it left.
int NavigationBinding::presentationOn(lua_State* L) {
    const std::shared_ptr<haylen::ui::Presentation>& presentation = lua::Userdata::checkShared<haylen::ui::Presentation>(L, 1);
    const lua::Owners::Listener listener = readListener(L, "A presentation", Event::DetentChange);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    haylen::core::Connection connection = presentation->detentChanged.connect([function = listener.function, main](haylen::ui::Presentation& moved) {
        tell(main, *function, [&] {
            lua_createtable(main, 0, 2);
            pushPresentation(main, moved.shared_from_this());
            lua_setfield(main, -2, "presentation");
            lua_pushinteger(main, static_cast<lua_Integer>(moved.getDetent() + 1));
            lua_setfield(main, -2, "detent");
        });
    }, {.owner = listener.lifetime});
    // clang-format on
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

// Listens to a router with `on('unmatched', listener, {owner})`, which hears `{url}` for a link that no route matches, until the router closes.
int NavigationBinding::routerOn(lua_State* L) {
    const std::shared_ptr<haylen::ui::Router>& router = lua::Userdata::checkShared<haylen::ui::Router>(L, 1);
    const lua::Owners::Listener listener = readListener(L, "A router", Event::Unmatched);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    haylen::core::Connection connection = router->unmatched.connect([function = listener.function, main](const std::string& url) {
        tell(main, *function, [&] {
            lua_createtable(main, 0, 1);
            lua::Stack::push(main, url);
            lua_setfield(main, -2, "url");
        });
    }, {.owner = listener.lifetime});
    // clang-format on
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

// A transition is a table with an `effect`, a `duration` and an `ease`, each of which keeps the fallback when it is missing.
haylen::ui::NavigationTransition NavigationBinding::readTransition(lua_State* L, int index, const haylen::ui::NavigationTransition& fallback) {
    haylen::ui::NavigationTransition transition = fallback;
    if (lua_isnoneornil(L, index)) {
        return transition;
    }

    lua::ValueCheck::requireType(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kTransitionFields});
    fields.read("effect", transition.effect);
    fields.read("duration", transition.duration);
    fields.read("ease", transition.ease);
    if (!(transition.duration >= 0.0F) || !std::isfinite(transition.duration)) {
        throw std::runtime_error("The \"duration\" of a navigation transition is a finite number of seconds, 0 or more.");
    }

    return transition;
}

std::shared_ptr<haylen::ui::Screen> NavigationBinding::readScreen(lua_State* L, int index) {
    if (!lua_istable(L, index)) {
        throw std::runtime_error(std::format("A screen is a table with a \"build\" method, not {}.", luaL_typename(L, index)));
    }

    return ScriptedScreen::get(L, index);
}

std::function<std::shared_ptr<haylen::ui::Screen>()> NavigationBinding::readFactory(lua_State* L, int index, std::string_view option) {
    if (!lua_isfunction(L, index)) {
        throw std::runtime_error(std::format("The \"{}\" option is a function that returns a screen.", option));
    }

    auto function = std::make_shared<lua::Reference>(L, index);
    // clang-format off
    return [function]() {
        std::shared_ptr<haylen::ui::Screen> made;
        lua::Runtime::protectedRun(function->getState(), [&](lua_State* state) {
            function->push(state);
            lua_call(state, 0, 1);
            made = readScreen(state, -1);
            lua_pop(state, 1);
        });
        return made;
    };
    // clang-format on
}

int NavigationBinding::pushOwner(lua_State* L, int options) {
    return lua::Owners::pushOwner(L, lua::Options::unchecked(L, options));
}

// Creates a stack with `ui.newNavigationStack{gui = frame, id = 'middle', root = screen, owner = scene}`.
int NavigationBinding::navigationStack(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua::Table::checkFields(L, 1, {kStackFields});
    haylen::ui::Region region = readRegion(L, 1, "A navigation stack");
    std::shared_ptr<haylen::ui::Screen> root;
    if (lua_getfield(L, 1, "root") != LUA_TNIL) {
        root = readScreen(L, -1);
    }

    lua_pop(L, 1);
    static_cast<void>(lua_getfield(L, 1, "edgeBack"));
    const std::optional<bool> edgeBack = readEdgeBack(L, -1);
    lua_pop(L, 1);
    const int owner = pushOwner(L, 1);
    const std::shared_ptr<haylen::ui::NavigationStack> stack = getNavigation(L).createStack({.region = std::move(region), .root = std::move(root)});
    stack->setEdgeBack(edgeBack);
    if (owner != 0) {
        lua::Owners::add(L, owner, std::make_shared<haylen::ui::NavigationLink>(std::weak_ptr<haylen::ui::NavigationStack>(stack)));
    }

    pushStack(L, stack);
    lua::Owners::hold(L, owner);
    return 1;
}

// Creates tabs with `ui.newNavigationTabs{gui = frame, id = 'middle', tabs = {{id = 'home', root = function() return Home() end}}, selected = 'home', owner = scene}`.
int NavigationBinding::navigationTabs(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fieldsAt1(L, 1, {kTabsFields});
    haylen::ui::Region region = readRegion(L, 1, "Navigation tabs");
    std::vector<haylen::ui::NavigationTabs::Tab> list;
    if (lua_getfield(L, 1, "tabs") != LUA_TTABLE) {
        throw std::runtime_error("Navigation tabs list their tabs in \"tabs\", each a table with an \"id\" and a \"root\" function.");
    }

    const auto count = static_cast<int>(lua_rawlen(L, -1));
    for (int position = 1; position <= count; ++position) {
        lua_rawgeti(L, -1, position);
        lua::Table::requireItemType(L, "tabs", position, LUA_TTABLE);
        const lua::Options topFields(L, -1, {kTabFields});
        haylen::ui::NavigationTabs::Tab tab;
        topFields.read("id", tab.id);
        lua_getfield(L, -1, "root");
        tab.root = readFactory(L, -1, "root");
        lua_pop(L, 2);
        list.push_back(std::move(tab));
    }

    lua_pop(L, 1);
    std::string selected;
    fieldsAt1.read("selected", selected);
    const int owner = pushOwner(L, 1);
    const std::shared_ptr<haylen::ui::NavigationTabs> tabs = getNavigation(L).createTabs({.region = std::move(region), .tabs = std::move(list), .selected = selected});
    if (owner != 0) {
        lua::Owners::add(L, owner, std::make_shared<haylen::ui::NavigationLink>(std::weak_ptr<haylen::ui::NavigationTabs>(tabs)));
    }

    pushObject(L, tabs);
    lua::Owners::hold(L, owner);
    return 1;
}

// Creates a split with `ui.newNavigationSplit{primary = {gui = frame, id = 'list'}, detail = {gui = frame, id = 'detail'}, root = screen, placeholder = function() return Empty() end, collapsed = false, owner = scene}`.
int NavigationBinding::navigationSplit(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fieldsAt1(L, 1, {kSplitFields});
    if (lua_getfield(L, 1, "primary") != LUA_TTABLE) {
        throw std::runtime_error("A navigation split names the area of its list with \"primary\", such as {gui = frame, id = \"list\"}.");
    }

    const lua::Options topFields(L, -1, {kRegionFields});
    haylen::ui::Region primary = readRegion(L, -1, "The \"primary\" area of a navigation split");
    lua_pop(L, 1);
    if (lua_getfield(L, 1, "detail") != LUA_TTABLE) {
        throw std::runtime_error("A navigation split names the area of its detail with \"detail\", such as {gui = frame, id = \"detail\"}.");
    }

    lua::Table::checkFields(L, -1, {kRegionFields});
    haylen::ui::Region detail = readRegion(L, -1, "The \"detail\" area of a navigation split");
    lua_pop(L, 1);
    lua_getfield(L, 1, "root");
    std::shared_ptr<haylen::ui::Screen> root = readScreen(L, -1);
    lua_pop(L, 1);
    haylen::ui::NavigationSplit::Factory placeholder;
    if (lua_getfield(L, 1, "placeholder") != LUA_TNIL) {
        placeholder = readFactory(L, -1, "placeholder");
    }

    lua_pop(L, 1);
    bool collapsed = false;
    fieldsAt1.read("collapsed", collapsed);
    const int owner = pushOwner(L, 1);
    const std::shared_ptr<haylen::ui::NavigationSplit> split = getNavigation(L).createSplit({.primary = std::move(primary), .detail = std::move(detail), .root = std::move(root), .placeholder = std::move(placeholder), .collapsed = collapsed});
    if (owner != 0) {
        lua::Owners::add(L, owner, std::make_shared<haylen::ui::NavigationLink>(std::weak_ptr<haylen::ui::NavigationSplit>(split)));
    }

    pushObject(L, split);
    lua::Owners::hold(L, owner);
    return 1;
}

int NavigationBinding::pushHandler(lua_State* L, int options, const char* name) {
    if (lua_getfield(L, options, name) == LUA_TNIL) {
        lua_pop(L, 1);
        return 0;
    }

    lua::Table::requireType(L, name, LUA_TFUNCTION);
    return lua_gettop(L);
}

// A detent is `medium`, `large`, `fit` or a height in UI units, listed from the lowest to the highest.
std::vector<haylen::ui::Presentation::Detent> NavigationBinding::readDetents(lua_State* L, int index) {
    lua::ValueCheck::requireType(L, index, LUA_TTABLE);
    std::vector<haylen::ui::Presentation::Detent> detents;
    const auto count = static_cast<int>(lua_rawlen(L, index));
    for (int position = 1; position <= count; ++position) {
        lua_rawgeti(L, index, position);
        if (lua_type(L, -1) == LUA_TNUMBER) {
            detents.push_back({.kind = haylen::ui::Presentation::Detent::Kind::Height, .height = static_cast<float>(lua_tonumber(L, -1))});
            lua_pop(L, 1);
            continue;
        }

        const std::string_view name = lua_type(L, -1) == LUA_TSTRING ? lua::Stack::read<std::string_view>(L, -1) : std::string_view{};
        const std::optional<haylen::ui::Presentation::Detent::Kind> kind = haylen::core::EnumNames<haylen::ui::Presentation::Detent::Kind>::fromName(name);
        if (!kind || *kind == haylen::ui::Presentation::Detent::Kind::Height) {
            throw std::runtime_error(std::format("A detent is \"medium\", \"large\", \"fit\" or a height in UI units, not {}.", luaL_tolstring(L, -1, nullptr)));
        }

        detents.push_back({.kind = *kind});
        lua_pop(L, 1);
    }

    return detents;
}

void NavigationBinding::readPresentOptions(lua_State* L, int index, haylen::ui::Presentation::Options& options) {
    lua::ValueCheck::requireType(L, index, LUA_TTABLE);
    const lua::Options indexFields(L, index, {kPresentFields});
    indexFields.read("style", options.style);
    indexFields.read("dismissible", options.dismissible);
    indexFields.read("modal", options.modal);
    indexFields.read("contentDrags", options.contentDrags);
    indexFields.read("maxWidth", options.maxWidth);
    indexFields.read("maxHeight", options.maxHeight);
    indexFields.read("size", options.size);
    if (lua_getfield(L, index, "color") != LUA_TNIL) {
        options.color = lua::Stack::read<haylen::math::Color>(L, -1);
    }

    lua_pop(L, 1);
    for (const auto& [field, target] : {std::pair{"blur", &options.blur}, std::pair{"opacity", &options.opacity}, std::pair{"width", &options.width}}) {
        if (lua_getfield(L, index, field) != LUA_TNIL) {
            *target = lua::Stack::read<float>(L, -1);
        }

        lua_pop(L, 1);
    }

    if (lua_getfield(L, index, "transition") != LUA_TNIL) {
        options.transition = readTransition(L, -1, {});
    }

    lua_pop(L, 1);
    if (lua_getfield(L, index, "detents") != LUA_TNIL) {
        options.detents = readDetents(L, -1);
    }

    lua_pop(L, 1);
    std::optional<lua_Integer> detent;
    indexFields.read("detent", detent);
    if (detent) {
        const lua_Integer position = *detent;
        if (position < 1 || position > static_cast<lua_Integer>(options.detents.size())) {
            throw std::runtime_error(std::format("The \"detent\" a sheet opens at is the place of one of its detents, from 1 to {}.", options.detents.size()));
        }

        options.detent = static_cast<std::size_t>(position - 1);
    }

    if (lua_getfield(L, index, "grabber") != LUA_TNIL) {
        options.grabber = lua::Stack::read<bool>(L, -1);
    }

    lua_pop(L, 1);
    if (lua_getfield(L, index, "anchor") != LUA_TNIL) {
        lua::Table::requireType(L, "anchor", LUA_TTABLE);
        lua::Table::checkFields(L, -1, {kRegionFields});
        options.anchor = readRegion(L, -1, "The anchor of a popover");
    }

    lua_pop(L, 1);
}

bool NavigationBinding::hasLeft(const haylen::ui::Navigation& navigation, const haylen::ui::Presentation& presentation) {
    const std::vector<std::shared_ptr<haylen::ui::Presentation>>& shown = navigation.getPresentations();
    return presentation.isDismissed() && std::ranges::none_of(shown, [&presentation](const std::shared_ptr<haylen::ui::Presentation>& entry) { return entry.get() == &presentation; });
}

bool NavigationBinding::hasLeft(const haylen::ui::Navigation& navigation, const haylen::ui::Message& message) {
    const std::vector<std::shared_ptr<haylen::ui::Message>>& shown = navigation.getMessages();
    return message.isDismissed() && std::ranges::none_of(shown, [&message](const std::shared_ptr<haylen::ui::Message>& entry) { return entry.get() == &message; });
}

void NavigationBinding::settleResult(const lua::Promise& promise, const haylen::ui::Presentation& presentation) {
    if (presentation.getReason() == haylen::ui::Presentation::Reason::Owner) {
        promise.rejectHandled(haylen::core::Failure{.code = "cancelled", .message = "The presentation ended with its owner."});
        return;
    }

    promise.resolve(presentation.getResult());
}

void NavigationBinding::settleResult(const lua::Promise& promise, const haylen::ui::Message& message) {
    if (message.getReason() == haylen::ui::Message::Reason::Owner) {
        promise.rejectHandled(haylen::core::Failure{.code = "cancelled", .message = "The message ended with its owner."});
        return;
    }

    promise.resolve(std::string(haylen::core::EnumNames<haylen::ui::Message::Reason>::name(*message.getReason())));
}

// The promise of the result lives in the userdata, so it lasts while Lua holds the object, and a userdata pushed again for an object that left makes a promise that already holds its result.
template <typename T> void NavigationBinding::pushResult(lua_State* L, int index) {
    const int self = lua_absindex(L, index);
    lua::Userdata::pushField(L, self, "result");
    if (!lua_isnil(L, -1)) {
        return;
    }

    lua_pop(L, 1);
    const std::shared_ptr<T>& object = lua::Userdata::checkShared<T>(L, self);
    lua::Promise promise(lua::Runtime::getEngine(L));
    if (hasLeft(getNavigation(L), *object)) {
        settleResult(promise, *object);
    } else {
        // clang-format off
        static_cast<void>(object->dismissed.connect([promise](T& left) {
            settleResult(promise, left);
        }));
        // clang-format on
    }

    promise.push(L);
    lua::Userdata::setField(L, self, "result", lua_gettop(L));
}

void NavigationBinding::finishPresentation(lua_State* L, const std::shared_ptr<haylen::ui::Presentation>& presentation, int owner, int dismissHandler) {
    if (owner != 0) {
        lua::Owners::add(L, owner, std::make_shared<haylen::ui::NavigationLink>(std::weak_ptr<haylen::ui::Presentation>(presentation)));
    }

    if (dismissHandler != 0) {
        auto function = std::make_shared<lua::Reference>(L, dismissHandler);
        // clang-format off
        const auto tell = [function](haylen::ui::Presentation& left) {
            lua_State* main = function->getState();
            lua::Runtime::runReporting(main, [&] {
                function->push(main);
                lua_createtable(main, 0, 3);
                pushPresentation(main, left.shared_from_this());
                lua_setfield(main, -2, "presentation");
                lua::JsonConverter::push(main, left.getResult());
                lua_setfield(main, -2, "result");
                lua::Stack::push(main, haylen::core::EnumNames<haylen::ui::Presentation::Reason>::name(*left.getReason()));
                lua_setfield(main, -2, "reason");
                lua::Runtime::protectedCall(main, 1, 0);
            });
        };
        // clang-format on

        // A hook of the screen may dismiss the presentation at once, before anyone hears it.
        if (hasLeft(getNavigation(L), *presentation)) {
            tell(*presentation);
        } else {
            lua::Owners::add(L, owner, presentation->dismissed.connect(tell));
        }
    }

    pushPresentation(L, presentation);
    lua::Owners::hold(L, owner);
    pushResult<haylen::ui::Presentation>(L, -1);
    lua_pop(L, 1);
}

// Presents a screen with `ui.present(screen, {style = 'sheet', detents = {'medium', 'large'}, transition = {...}, dismissible = true, owner = scene, onDismiss = function(event) end})`.
int NavigationBinding::present(lua_State* L) {
    std::shared_ptr<haylen::ui::Screen> screen = readScreen(L, 1);
    haylen::ui::Presentation::Options options;
    int dismissHandler = 0;
    int owner = 0;
    if (!lua_isnoneornil(L, 2)) {
        readPresentOptions(L, 2, options);
        dismissHandler = pushHandler(L, 2, "onDismiss");
        owner = pushOwner(L, 2);
    } else {
        owner = lua::Owners::pushDefault(L);
    }

    const std::shared_ptr<haylen::ui::Presentation> presentation = getNavigation(L).present(std::move(screen), std::move(options));
    finishPresentation(L, presentation, owner, dismissHandler);
    return 1;
}

// Presents an alert with `ui.presentAlert{style = 'alert', title = 'Delete?', message = '...', actions = {{id = 'cancel', text = 'Cancel', role = 'cancel'}, {id = 'delete', text = 'Delete', role = 'destructive'}}, anchor = {gui = gui, id = 'share'}, owner = scene, onDismiss = function(event) end}`.
int NavigationBinding::presentAlert(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fieldsAt1(L, 1, {kAlertFields});
    haylen::ui::Navigation::Alert alert;
    fieldsAt1.read("style", alert.style);
    if (lua_getfield(L, 1, "title") != LUA_TNIL) {
        alert.title = lua::JsonConverter::read(L, -1);
    }

    lua_pop(L, 1);
    if (lua_getfield(L, 1, "message") != LUA_TNIL) {
        alert.message = lua::JsonConverter::read(L, -1);
    }

    lua_pop(L, 1);
    if (lua_getfield(L, 1, "actions") != LUA_TTABLE) {
        throw std::runtime_error("An alert lists its actions in \"actions\", each a table with an \"id\", a \"text\" and a \"role\".");
    }

    const auto count = static_cast<int>(lua_rawlen(L, -1));
    for (int position = 1; position <= count; ++position) {
        lua_rawgeti(L, -1, position);
        lua::Table::requireItemType(L, "actions", position, LUA_TTABLE);
        const lua::Options topFields(L, -1, {kActionFields});
        haylen::ui::Navigation::Alert::Action action;
        topFields.read("id", action.id);
        topFields.read("role", action.role);
        if (lua_getfield(L, -1, "text") != LUA_TNIL) {
            action.text = lua::JsonConverter::read(L, -1);
        }

        lua_pop(L, 2);
        alert.actions.push_back(std::move(action));
    }

    lua_pop(L, 1);
    if (lua_getfield(L, 1, "anchor") != LUA_TNIL) {
        lua::Table::requireType(L, "anchor", LUA_TTABLE);
        lua::Table::checkFields(L, -1, {kRegionFields});
        alert.anchor = readRegion(L, -1, "The anchor of an action sheet");
    }

    lua_pop(L, 1);
    const int dismissHandler = pushHandler(L, 1, "onDismiss");
    const int owner = pushOwner(L, 1);
    const std::shared_ptr<haylen::ui::Presentation> presentation = getNavigation(L).presentAlert(std::move(alert));
    finishPresentation(L, presentation, owner, dismissHandler);
    return 1;
}

haylen::core::Json NavigationBinding::readMessageProperties(lua_State* L, int index, std::span<const std::string_view> keys) {
    const int table = lua_absindex(L, index);
    haylen::core::Json properties = haylen::core::Json::object();
    for (const std::string_view key : keys) {
        lua_pushlstring(L, key.data(), key.size());
        if (lua_gettable(L, table) != LUA_TNIL) {
            properties[std::string(key)] = lua::JsonConverter::read(L, -1);
        }

        lua_pop(L, 1);
    }

    return properties;
}

void NavigationBinding::connectMessage(lua_State* L, haylen::core::Signal<haylen::ui::Message&>& signal, int handler, int owner) {
    if (handler == 0) {
        return;
    }

    auto function = std::make_shared<lua::Reference>(L, handler);
    // clang-format off
    haylen::core::Connection connection = signal.connect([function](haylen::ui::Message& message) {
        lua_State* main = function->getState();
        lua::Runtime::runReporting(main, [&] {
            function->push(main);
            lua_createtable(main, 0, 2);
            pushObject(main, message.shared_from_this());
            lua_setfield(main, -2, "message");
            if (message.getReason()) {
                lua::Stack::push(main, haylen::core::EnumNames<haylen::ui::Message::Reason>::name(*message.getReason()));
                lua_setfield(main, -2, "reason");
            }

            lua::Runtime::protectedCall(main, 1, 0);
        });
    });
    // clang-format on
    lua::Owners::add(L, owner, connection);
}

// Adds an effect of the transitions of the navigation with `ui.addNavigationEffect(name, function(frame) return {offset = offset} end, {owner})`, which transitions then name in their `effect`, and returns the connection that removes it.
int NavigationBinding::addEffect(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 2, 3);
    auto effect = std::make_shared<ScriptedNavigationEffect>(L, listener.function);
    haylen::core::Connection connection = getNavigation(L).getEffects().add(std::move(name), std::move(effect), listener.lifetime);
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

// Adds a style of presentations with `ui.addPresentationStyle(name, {layout = function(frame) return {area = area} end, adapt = function(frame) end, transition, modeless, anchored}, {owner})`, which presentations then name in their `style`, and returns the connection that removes it.
int NavigationBinding::addPresentationStyle(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kPresentationStyleFields});
    haylen::ui::PresentationStyle::Traits traits;
    fields.read("modeless", traits.modeless);
    fields.read("anchored", traits.anchored);
    if (lua_getfield(L, 2, "transition") != LUA_TNIL) {
        traits.transition = readTransition(L, -1, traits.transition);
    }

    lua_pop(L, 1);
    if (lua_getfield(L, 2, "layout") != LUA_TFUNCTION) {
        throw std::invalid_argument("The presentation style \"" + name + "\" needs the function \"layout\", which returns where a presentation lays out and how it looks.");
    }

    lua_pop(L, 1);
    const lua::Owners::Listener listener = lua::Owners::readOwner(L, 3);
    auto layOut = lua::Owners::readFunction(L, 2, "layout", listener.owner);
    auto adapt = lua::Owners::readFunction(L, 2, "adapt", listener.owner);
    auto style = std::make_shared<ScriptedPresentationStyle>(L, std::move(traits), std::move(layOut), std::move(adapt));
    haylen::core::Connection connection = getNavigation(L).getPresentationStyles().add(std::move(name), std::move(style), listener.lifetime);
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

// Adds a style of messages with `ui.addMessageStyle(name, {position = 'top', duration = 4, actionDuration = 6, limit = 1, replaces = true, fill = true, corners = 'panel', travel = 'height'}, {owner})`, which messages then name in their `style`, and returns the connection that removes it. A field that the table leaves out takes the value of a toast.
int NavigationBinding::addMessageStyle(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kMessageStyleFields});
    haylen::ui::MessageStyle style;
    fields.read("position", style.position);
    fields.read("duration", style.duration);
    fields.read("actionDuration", style.actionDuration);
    fields.read("limit", style.limit);
    fields.read("replaces", style.replaces);
    fields.read("fill", style.fill);
    fields.read("corners", style.corners);
    fields.read("travel", style.travel);

    const lua::Owners::Listener listener = lua::Owners::readOwner(L, 3);
    haylen::core::Connection connection = getNavigation(L).getMessageStyles().add(std::move(name), style, listener.lifetime);
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

// Shows a message with `ui.showMessage{style = 'snackbar', text = 'Photo deleted.', action = 'Undo', priority = 'high', owner = scene, onShow = function(event) end, onAction = function(event) end, onTap = function(event) end, onDismiss = function(event) end}`.
int NavigationBinding::showMessage(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua::Table::checkFields(L, 1, {haylen::ui::Message::kContentKeys, haylen::ui::Message::kPlacementKeys, kMessageHandlerFields});
    haylen::core::Json properties = readMessageProperties(L, 1, haylen::ui::Message::kPlacementKeys);
    properties.update(readMessageProperties(L, 1, haylen::ui::Message::kContentKeys));
    const int showHandler = pushHandler(L, 1, "onShow");
    const int actionHandler = pushHandler(L, 1, "onAction");
    const int tapHandler = pushHandler(L, 1, "onTap");
    const int dismissHandler = pushHandler(L, 1, "onDismiss");
    const int owner = pushOwner(L, 1);

    const std::shared_ptr<haylen::ui::Message> message = getNavigation(L).showMessage(properties);
    if (owner != 0) {
        lua::Owners::add(L, owner, std::make_shared<haylen::ui::NavigationLink>(std::weak_ptr<haylen::ui::Message>(message)));
    }

    connectMessage(L, message->appeared, showHandler, owner);
    connectMessage(L, message->actionPressed, actionHandler, owner);
    connectMessage(L, message->tapped, tapHandler, owner);
    connectMessage(L, message->dismissed, dismissHandler, owner);
    pushObject(L, message);
    lua::Owners::hold(L, owner);
    pushResult<haylen::ui::Message>(L, -1);
    lua_pop(L, 1);
    return 1;
}

// A route reads `{name = 'artist', path = 'artist/{id}', query = {tab = 'string'}, tab = 'search', parent = 'search', detail = false, present = {style = 'sheet'}, screen = function(parameters) return Artist(parameters.id) end}`.
haylen::ui::Router::Route NavigationBinding::readRoute(lua_State* L, int index) {
    const int table = lua_absindex(L, index);
    luaL_checktype(L, table, LUA_TTABLE);
    const lua::Options fields(L, table, {kRouteFields});
    haylen::ui::Router::Route route;
    fields.read("name", route.name);
    fields.read("path", route.path);
    fields.read("tab", route.tab);
    fields.read("parent", route.parent);
    fields.read("detail", route.detail);
    if (lua_getfield(L, table, "query") != LUA_TNIL) {
        lua::Table::requireType(L, "query", LUA_TTABLE);
        lua_pushnil(L);
        while (lua_next(L, -2) != 0) {
            const std::string name = lua::Stack::read<std::string>(L, -2);
            haylen::ui::Router::Type type = haylen::ui::Router::Type::String;
            lua::Table::readValue(L, "query", type);
            route.query.emplace_back(name, type);
            lua_pop(L, 1);
        }

        std::ranges::sort(route.query, {}, &std::pair<std::string, haylen::ui::Router::Type>::first);
    }

    lua_pop(L, 1);
    if (lua_getfield(L, table, "present") != LUA_TNIL) {
        haylen::ui::Presentation::Options presentation;
        readPresentOptions(L, -1, presentation);
        route.presentation = std::move(presentation);
    }

    lua_pop(L, 1);
    if (lua_getfield(L, table, "screen") != LUA_TNIL) {
        if (!lua_isfunction(L, -1)) {
            throw std::runtime_error("The \"screen\" of a route is a function that returns a screen for the parameters of the route.");
        }

        auto function = std::make_shared<lua::Reference>(L, -1);
        // clang-format off
        route.screen = [function](const haylen::core::Json& parameters) {
            std::shared_ptr<haylen::ui::Screen> made;
            lua::Runtime::protectedRun(function->getState(), [&](lua_State* state) {
                function->push(state);
                lua::JsonConverter::push(state, parameters);
                lua_call(state, 1, 1);
                made = readScreen(state, -1);
                lua_pop(state, 1);
            });
            return made;
        };
        // clang-format on
    }

    lua_pop(L, 1);
    return route;
}

// Creates a router with `ui.newRouter{tabs = tabs, schemes = {'music'}, hosts = {'music.example.com'}, links = true, restore = true, routes = {...}, owner = scene}`.
int NavigationBinding::router(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kRouterFields});
    haylen::ui::Router::Options options;
    if (lua_getfield(L, 1, "tabs") != LUA_TNIL) {
        options.tabs = lua::Userdata::checkShared<haylen::ui::NavigationTabs>(L, -1);
    }

    lua_pop(L, 1);
    if (lua_getfield(L, 1, "stack") != LUA_TNIL) {
        options.stack = lua::Userdata::checkShared<haylen::ui::NavigationStack>(L, -1);
    }

    lua_pop(L, 1);
    fields.read("schemes", options.schemes);
    fields.read("hosts", options.hosts);
    fields.read("links", options.links);
    fields.read("restore", options.restores);
    if (lua_getfield(L, 1, "routes") != LUA_TTABLE) {
        throw std::runtime_error("A router lists its routes in \"routes\", each a table with a \"name\" and a \"path\".");
    }

    const auto count = static_cast<int>(lua_rawlen(L, -1));
    for (int position = 1; position <= count; ++position) {
        lua_rawgeti(L, -1, position);
        options.routes.push_back(readRoute(L, -1));
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
    const int owner = pushOwner(L, 1);
    const std::shared_ptr<haylen::ui::Router> created = getNavigation(L).createRouter(std::move(options));
    if (owner != 0) {
        lua::Owners::add(L, owner, std::make_shared<haylen::ui::NavigationLink>(std::weak_ptr<haylen::ui::Router>(created)));
    }

    pushObject(L, created);
    lua::Owners::hold(L, owner);
    return 1;
}

int NavigationBinding::routerOpen(lua_State* L) {
    haylen::ui::Router& router = lua::Userdata::check<haylen::ui::Router>(L, 1);
    const std::string link = lua::Stack::read<std::string>(L, 2);
    router.open(link, readTransition(L, 3, {}));
    return 0;
}

int NavigationBinding::routerPush(lua_State* L) {
    haylen::ui::Router& router = lua::Userdata::check<haylen::ui::Router>(L, 1);
    const std::string location = lua::Stack::read<std::string>(L, 2);
    router.push(location, readTransition(L, 3, {}));
    return 0;
}

// Returns the name of the route a link matches and its parameters, or nothing.
int NavigationBinding::routerMatch(lua_State* L) {
    const haylen::ui::Router& router = lua::Userdata::check<haylen::ui::Router>(L, 1);
    const std::optional<haylen::ui::Router::Match> found = router.match(lua::Stack::read<std::string_view>(L, 2));
    if (!found) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, found->route->name);
    lua::JsonConverter::push(L, found->parameters);
    return 2;
}

int NavigationBinding::routerLocation(lua_State* L) {
    const haylen::ui::Router& router = lua::Userdata::check<haylen::ui::Router>(L, 1);
    const std::shared_ptr<haylen::ui::Screen> screen = readScreen(L, 2);
    const std::optional<std::string> location = router.getLocation(*screen);
    if (!location) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *location);
    return 1;
}

int NavigationBinding::routerSave(lua_State* L) {
    lua::JsonConverter::push(L, lua::Userdata::check<haylen::ui::Router>(L, 1).save());
    return 1;
}

int NavigationBinding::routerRestore(lua_State* L) {
    haylen::ui::Router& router = lua::Userdata::check<haylen::ui::Router>(L, 1);
    router.restore(lua::JsonConverter::read(L, 2));
    return 0;
}

int NavigationBinding::routerClose(lua_State* L) {
    lua::Userdata::check<haylen::ui::Router>(L, 1).close();
    return 0;
}

int NavigationBinding::routerClosed(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<haylen::ui::Router>(L, 1).isClosed() ? 1 : 0);
    return 1;
}

int NavigationBinding::routerWaitingLink(lua_State* L) {
    const std::optional<std::string> link = lua::Userdata::check<haylen::ui::Router>(L, 1).getWaitingLink();
    if (!link) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *link);
    return 1;
}

int NavigationBinding::routerDropWaitingLink(lua_State* L) {
    lua::Userdata::check<haylen::ui::Router>(L, 1).dropWaitingLink();
    return 0;
}

// Keeps the messages inside the area of a node with `ui.setMessageArea{gui = frame, id = 'middle'}`, or in the safe area again with `ui.setMessageArea(nil)`.
int NavigationBinding::setMessageArea(lua_State* L) {
    if (lua_isnoneornil(L, 1)) {
        getNavigation(L).setMessageArea(std::nullopt);
        return 0;
    }

    luaL_checktype(L, 1, LUA_TTABLE);
    lua::Table::checkFields(L, 1, {kRegionFields});
    getNavigation(L).setMessageArea(readRegion(L, 1, "The area of the messages"));
    return 0;
}

int NavigationBinding::goBack(lua_State* L) {
    lua_pushboolean(L, getNavigation(L).goBack() ? 1 : 0);
    return 1;
}

int NavigationBinding::canGoBack(lua_State* L) {
    lua_pushboolean(L, getNavigation(L).canGoBack() ? 1 : 0);
    return 1;
}

// Returns the presentations that show or leave with `presentations()`, from the bottom up.
int NavigationBinding::presentations(lua_State* L) {
    pushObjects(L, getNavigation(L).getPresentations());
    return 1;
}

// Returns the messages that wait, show or leave with `messages()`, in the order they asked to show.
int NavigationBinding::messages(lua_State* L) {
    pushObjects(L, getNavigation(L).getMessages());
    return 1;
}

int NavigationBinding::screenState(lua_State* L) {
    if (!lua_istable(L, 1)) {
        throw std::runtime_error(std::format("A screen is a table with a \"build\" method, not {}.", luaL_typename(L, 1)));
    }

    lua::Stack::push(L, haylen::core::EnumNames<haylen::ui::Screen::State>::name(ScriptedScreen::findState(L, 1)));
    return 1;
}

int NavigationBinding::stackPush(lua_State* L) {
    haylen::ui::NavigationStack& stack = lua::Userdata::check<haylen::ui::NavigationStack>(L, 1);
    std::shared_ptr<haylen::ui::Screen> screen = readScreen(L, 2);
    stack.push(std::move(screen), readTransition(L, 3, {}));
    return 0;
}

int NavigationBinding::stackPop(lua_State* L) {
    lua::Userdata::check<haylen::ui::NavigationStack>(L, 1).pop(readTransition(L, 2, {}));
    return 0;
}

int NavigationBinding::stackPopTo(lua_State* L) {
    haylen::ui::NavigationStack& stack = lua::Userdata::check<haylen::ui::NavigationStack>(L, 1);
    const std::shared_ptr<haylen::ui::Screen> screen = readScreen(L, 2);
    stack.popTo(*screen, readTransition(L, 3, {}));
    return 0;
}

int NavigationBinding::stackPopToRoot(lua_State* L) {
    lua::Userdata::check<haylen::ui::NavigationStack>(L, 1).popToRoot(readTransition(L, 2, {}));
    return 0;
}

int NavigationBinding::stackReplace(lua_State* L) {
    haylen::ui::NavigationStack& stack = lua::Userdata::check<haylen::ui::NavigationStack>(L, 1);
    std::shared_ptr<haylen::ui::Screen> screen = readScreen(L, 2);
    stack.replace(std::move(screen), readTransition(L, 3, {}));
    return 0;
}

int NavigationBinding::stackReplaceAll(lua_State* L) {
    haylen::ui::NavigationStack& stack = lua::Userdata::check<haylen::ui::NavigationStack>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    std::vector<std::shared_ptr<haylen::ui::Screen>> next;
    const auto count = static_cast<int>(lua_rawlen(L, 2));
    for (int position = 1; position <= count; ++position) {
        lua_rawgeti(L, 2, position);
        next.push_back(readScreen(L, -1));
        lua_pop(L, 1);
    }

    stack.replaceAll(std::move(next), readTransition(L, 3, {}));
    return 0;
}

int NavigationBinding::stackClose(lua_State* L) {
    lua::Userdata::check<haylen::ui::NavigationStack>(L, 1).close();
    return 0;
}

int NavigationBinding::stackScreens(lua_State* L) {
    const std::vector<std::shared_ptr<haylen::ui::Screen>>& screens = lua::Userdata::check<haylen::ui::NavigationStack>(L, 1).getScreens();
    lua_createtable(L, static_cast<int>(screens.size()), 0);
    for (std::size_t position = 0; position < screens.size(); ++position) {
        ScriptedScreen::push(L, screens[position]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
    }

    return 1;
}

int NavigationBinding::stackTop(lua_State* L) {
    ScriptedScreen::push(L, lua::Userdata::check<haylen::ui::NavigationStack>(L, 1).getTop());
    return 1;
}

int NavigationBinding::stackSize(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<haylen::ui::NavigationStack>(L, 1).size()));
    return 1;
}

int NavigationBinding::stackCanGoBack(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<haylen::ui::NavigationStack>(L, 1).canGoBack() ? 1 : 0);
    return 1;
}

int NavigationBinding::stackTransitioning(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<haylen::ui::NavigationStack>(L, 1).isTransitioning() ? 1 : 0);
    return 1;
}

int NavigationBinding::stackShown(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<haylen::ui::NavigationStack>(L, 1).isShown() ? 1 : 0);
    return 1;
}

int NavigationBinding::stackSetShown(lua_State* L) {
    lua::Userdata::check<haylen::ui::NavigationStack>(L, 1).setShown(lua::Stack::read<bool>(L, 3));
    return 0;
}

int NavigationBinding::stackEdgeBack(lua_State* L) {
    const std::optional<bool>& chosen = lua::Userdata::check<haylen::ui::NavigationStack>(L, 1).getEdgeBack();
    if (chosen) {
        lua_pushboolean(L, *chosen ? 1 : 0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

int NavigationBinding::stackSetEdgeBack(lua_State* L) {
    lua::Userdata::check<haylen::ui::NavigationStack>(L, 1).setEdgeBack(readEdgeBack(L, 3));
    return 0;
}

// Without a value, the stacks follow the system.
std::optional<bool> NavigationBinding::readEdgeBack(lua_State* L, int index) {
    return lua_isnoneornil(L, index) ? std::nullopt : std::optional(lua::Stack::read<bool>(L, index));
}

// Chooses whether a finger from the edge goes back in the stacks that do not choose for themselves with `ui.setEdgeBack(false)`, or as the system does again with `ui.setEdgeBack(nil)`.
int NavigationBinding::setEdgeBack(lua_State* L) {
    getNavigation(L).setEdgeBack(readEdgeBack(L, 1));
    return 0;
}

int NavigationBinding::stackClosed(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<haylen::ui::NavigationStack>(L, 1).isClosed() ? 1 : 0);
    return 1;
}

int NavigationBinding::tabsSelect(lua_State* L) {
    lua::Userdata::check<haylen::ui::NavigationTabs>(L, 1).select(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

int NavigationBinding::tabsStack(lua_State* L) {
    pushStack(L, lua::Userdata::check<haylen::ui::NavigationTabs>(L, 1).getStack(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int NavigationBinding::tabsClose(lua_State* L) {
    lua::Userdata::check<haylen::ui::NavigationTabs>(L, 1).close();
    return 0;
}

int NavigationBinding::tabsSelected(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::ui::NavigationTabs>(L, 1).getSelected());
    return 1;
}

int NavigationBinding::tabsCurrent(lua_State* L) {
    haylen::ui::NavigationTabs& tabs = lua::Userdata::check<haylen::ui::NavigationTabs>(L, 1);
    if (tabs.isClosed()) {
        lua_pushnil(L);
        return 1;
    }

    pushStack(L, tabs.getCurrent());
    return 1;
}

int NavigationBinding::tabsClosed(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<haylen::ui::NavigationTabs>(L, 1).isClosed() ? 1 : 0);
    return 1;
}

int NavigationBinding::splitShowDetail(lua_State* L) {
    haylen::ui::NavigationSplit& split = lua::Userdata::check<haylen::ui::NavigationSplit>(L, 1);
    std::shared_ptr<haylen::ui::Screen> screen = readScreen(L, 2);
    const std::optional<haylen::ui::NavigationTransition> transition = lua_isnoneornil(L, 3) ? std::nullopt : std::optional(readTransition(L, 3, {}));
    split.showDetail(std::move(screen), transition);
    return 0;
}

int NavigationBinding::splitClearDetail(lua_State* L) {
    haylen::ui::NavigationSplit& split = lua::Userdata::check<haylen::ui::NavigationSplit>(L, 1);
    const std::optional<haylen::ui::NavigationTransition> transition = lua_isnoneornil(L, 2) ? std::nullopt : std::optional(readTransition(L, 2, {}));
    split.clearDetail(transition);
    return 0;
}

int NavigationBinding::splitClose(lua_State* L) {
    lua::Userdata::check<haylen::ui::NavigationSplit>(L, 1).close();
    return 0;
}

int NavigationBinding::splitCollapsed(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<haylen::ui::NavigationSplit>(L, 1).isCollapsed() ? 1 : 0);
    return 1;
}

int NavigationBinding::splitSetCollapsed(lua_State* L) {
    lua::Userdata::check<haylen::ui::NavigationSplit>(L, 1).setCollapsed(lua::Stack::read<bool>(L, 3));
    return 0;
}

int NavigationBinding::splitHasDetail(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<haylen::ui::NavigationSplit>(L, 1).hasDetail() ? 1 : 0);
    return 1;
}

int NavigationBinding::splitPrimary(lua_State* L) {
    pushStack(L, lua::Userdata::check<haylen::ui::NavigationSplit>(L, 1).getPrimary());
    return 1;
}

int NavigationBinding::splitDetail(lua_State* L) {
    pushStack(L, lua::Userdata::check<haylen::ui::NavigationSplit>(L, 1).getDetail());
    return 1;
}

int NavigationBinding::splitClosed(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<haylen::ui::NavigationSplit>(L, 1).isClosed() ? 1 : 0);
    return 1;
}

// Dismisses with `presentation:dismiss{result = value, transition = {...}}`, where the result is a value that JSON holds.
int NavigationBinding::presentationDismiss(lua_State* L) {
    haylen::ui::Presentation& presentation = lua::Userdata::check<haylen::ui::Presentation>(L, 1);
    haylen::core::Json result;
    std::optional<haylen::ui::NavigationTransition> transition;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua::Table::checkFields(L, 2, {kDismissFields});
        if (lua_getfield(L, 2, "result") != LUA_TNIL) {
            result = lua::JsonConverter::read(L, -1);
        }

        lua_pop(L, 1);
        if (lua_getfield(L, 2, "transition") != LUA_TNIL) {
            transition = readTransition(L, -1, {});
        }

        lua_pop(L, 1);
    }

    presentation.dismiss(std::move(result), transition);
    return 0;
}

int NavigationBinding::presentationScreen(lua_State* L) {
    ScriptedScreen::push(L, lua::Userdata::check<haylen::ui::Presentation>(L, 1).getScreen());
    return 1;
}

int NavigationBinding::presentationStyle(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::ui::Presentation>(L, 1).getStyle());
    return 1;
}

int NavigationBinding::presentationDismissible(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<haylen::ui::Presentation>(L, 1).isDismissible() ? 1 : 0);
    return 1;
}

int NavigationBinding::presentationDismissed(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<haylen::ui::Presentation>(L, 1).isDismissed() ? 1 : 0);
    return 1;
}

int NavigationBinding::presentationModal(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<haylen::ui::Presentation>(L, 1).isModal() ? 1 : 0);
    return 1;
}

int NavigationBinding::presentationResult(lua_State* L) {
    static_cast<void>(lua::Userdata::check<haylen::ui::Presentation>(L, 1));
    pushResult<haylen::ui::Presentation>(L, 1);
    return 1;
}

int NavigationBinding::presentationDetent(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<haylen::ui::Presentation>(L, 1).getDetent() + 1));
    return 1;
}

int NavigationBinding::presentationSetDetent(lua_State* L) {
    haylen::ui::Presentation& presentation = lua::Userdata::check<haylen::ui::Presentation>(L, 1);
    const lua_Integer position = luaL_checkinteger(L, 3);
    const auto count = static_cast<lua_Integer>(presentation.getOptions().detents.size());
    if (position < 1 || position > count) {
        throw std::runtime_error(std::format("A sheet rests at the place of one of its detents, from 1 to {}.", count));
    }

    presentation.setDetent(static_cast<std::size_t>(position - 1));
    return 0;
}

// Changes a message with `message:update{text = 'Uploaded.', tone = 'success', indicator = 'icon', duration = 2}`.
int NavigationBinding::messageUpdate(lua_State* L) {
    haylen::ui::Message& message = lua::Userdata::check<haylen::ui::Message>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    lua::Table::checkFields(L, 2, {haylen::ui::Message::kContentKeys});
    message.update(readMessageProperties(L, 2, haylen::ui::Message::kContentKeys));
    return 0;
}

int NavigationBinding::messageDismiss(lua_State* L) {
    lua::Userdata::check<haylen::ui::Message>(L, 1).dismiss();
    return 0;
}

int NavigationBinding::messageStyle(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::ui::Message>(L, 1).getStyle());
    return 1;
}

int NavigationBinding::messageShown(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<haylen::ui::Message>(L, 1).isShown() ? 1 : 0);
    return 1;
}

int NavigationBinding::messageDismissed(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<haylen::ui::Message>(L, 1).isDismissed() ? 1 : 0);
    return 1;
}

int NavigationBinding::messageResult(lua_State* L) {
    static_cast<void>(lua::Userdata::check<haylen::ui::Message>(L, 1));
    pushResult<haylen::ui::Message>(L, 1);
    return 1;
}

void NavigationBinding::addTo(lua_State* L, int module) {
    const int target = lua_absindex(L, module);
    // clang-format off
    const auto functions = std::to_array<luaL_Reg>({
        {"newNavigationStack", &lua::Binding::native<&navigationStack>},
        {"newNavigationTabs", &lua::Binding::native<&navigationTabs>},
        {"newNavigationSplit", &lua::Binding::native<&navigationSplit>},
        {"present", &lua::Binding::native<&present>},
        {"presentAlert", &lua::Binding::native<&presentAlert>},
        {"showMessage", &lua::Binding::native<&showMessage>},
        {"addNavigationEffect", &lua::Binding::native<&addEffect>},
        {"addPresentationStyle", &lua::Binding::native<&addPresentationStyle>},
        {"addMessageStyle", &lua::Binding::native<&addMessageStyle>},
        {"setMessageArea", &lua::Binding::native<&setMessageArea>},
        {"setEdgeBack", &lua::Binding::native<&setEdgeBack>},
        {"newRouter", &lua::Binding::native<&router>},
        {"goBack", &lua::Binding::native<&goBack>},
        {"canGoBack", &lua::Binding::native<&canGoBack>},
        {"presentations", &lua::Binding::native<&presentations>},
        {"messages", &lua::Binding::native<&messages>},
        {"screenState", &lua::Binding::native<&screenState>},
        {nullptr, nullptr},
    });
    // clang-format on
    for (const luaL_Reg* entry = functions.data(); entry->name != nullptr; ++entry) {
        lua_pushcfunction(L, entry->func);
        lua_setfield(L, target, entry->name);
    }

    // The `Screen` base class names the screens that apps build with `haylen.class`.
    lua::core::ClassBinding::push(L);
    lua_pushliteral(L, "Screen");
    lua_call(L, 1, 1);
    lua_setfield(L, target, "Screen");
}

void NavigationBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<haylen::ui::NavigationStack>(L)
        .function("on", &lua::Binding::native<&stackOn>)
        .function("push", &lua::Binding::native<&stackPush>)
        .function("pop", &lua::Binding::native<&stackPop>)
        .function("popTo", &lua::Binding::native<&stackPopTo>)
        .function("popToRoot", &lua::Binding::native<&stackPopToRoot>)
        .function("replace", &lua::Binding::native<&stackReplace>)
        .function("replaceAll", &lua::Binding::native<&stackReplaceAll>)
        .function("close", &lua::Binding::native<&stackClose>)
        .property("screens", &lua::Binding::native<&stackScreens>)
        .property("top", &lua::Binding::native<&stackTop>)
        .property("size", &lua::Binding::native<&stackSize>)
        .property("canGoBack", &lua::Binding::native<&stackCanGoBack>)
        .property("transitioning", &lua::Binding::native<&stackTransitioning>)
        .property("shown", &lua::Binding::native<&stackShown>, &lua::Binding::native<&stackSetShown>)
        .property("edgeBack", &lua::Binding::native<&stackEdgeBack>, &lua::Binding::native<&stackSetEdgeBack>)
        .property("closed", &lua::Binding::native<&stackClosed>)
        .install();

    lua::ClassBuilder<haylen::ui::NavigationTabs>(L)
        .function("on", &lua::Binding::native<&tabsOn>)
        .function("select", &lua::Binding::native<&tabsSelect>)
        .function("stack", &lua::Binding::native<&tabsStack>)
        .function("close", &lua::Binding::native<&tabsClose>)
        .property("selected", &lua::Binding::native<&tabsSelected>)
        .property("current", &lua::Binding::native<&tabsCurrent>)
        .property("closed", &lua::Binding::native<&tabsClosed>)
        .install();

    lua::ClassBuilder<haylen::ui::NavigationSplit>(L)
        .function("showDetail", &lua::Binding::native<&splitShowDetail>)
        .function("clearDetail", &lua::Binding::native<&splitClearDetail>)
        .function("close", &lua::Binding::native<&splitClose>)
        .property("collapsed", &lua::Binding::native<&splitCollapsed>, &lua::Binding::native<&splitSetCollapsed>)
        .property("hasDetail", &lua::Binding::native<&splitHasDetail>)
        .property("primary", &lua::Binding::native<&splitPrimary>)
        .property("detail", &lua::Binding::native<&splitDetail>)
        .property("closed", &lua::Binding::native<&splitClosed>)
        .install();

    lua::ClassBuilder<haylen::ui::Presentation>(L)
        .function("on", &lua::Binding::native<&presentationOn>)
        .function("dismiss", &lua::Binding::native<&presentationDismiss>)
        .property("screen", &lua::Binding::native<&presentationScreen>)
        .property("style", &lua::Binding::native<&presentationStyle>)
        .property("dismissible", &lua::Binding::native<&presentationDismissible>)
        .property("dismissed", &lua::Binding::native<&presentationDismissed>)
        .property("modal", &lua::Binding::native<&presentationModal>)
        .property("result", &lua::Binding::native<&presentationResult>)
        .property("detent", &lua::Binding::native<&presentationDetent>, &lua::Binding::native<&presentationSetDetent>)
        .install();

    lua::ClassBuilder<haylen::ui::Message>(L)
        .function("update", &lua::Binding::native<&messageUpdate>)
        .function("dismiss", &lua::Binding::native<&messageDismiss>)
        .property("style", &lua::Binding::native<&messageStyle>)
        .property("shown", &lua::Binding::native<&messageShown>)
        .property("dismissed", &lua::Binding::native<&messageDismissed>)
        .property("result", &lua::Binding::native<&messageResult>)
        .install();

    lua::ClassBuilder<haylen::ui::Router>(L)
        .function("on", &lua::Binding::native<&routerOn>)
        .function("open", &lua::Binding::native<&routerOpen>)
        .function("push", &lua::Binding::native<&routerPush>)
        .function("match", &lua::Binding::native<&routerMatch>)
        .function("location", &lua::Binding::native<&routerLocation>)
        .function("save", &lua::Binding::native<&routerSave>)
        .function("restore", &lua::Binding::native<&routerRestore>)
        .function("dropWaitingLink", &lua::Binding::native<&routerDropWaitingLink>)
        .function("close", &lua::Binding::native<&routerClose>)
        .property("closed", &lua::Binding::native<&routerClosed>)
        .property("waitingLink", &lua::Binding::native<&routerWaitingLink>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::ui
