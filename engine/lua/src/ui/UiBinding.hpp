#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/Ui.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::ui {
class Gui;
}

namespace haylen::ui {
struct Event;
}

namespace haylen::lua::ui {
// Installs `haylen.ui`, which mounts GUIs of components built from Lua tables, and the `Gui` class.
class UiBinding final {
  public:
    // What `ui.on` listens to.
    enum class ModuleEvent : std::uint8_t {
        Event,
    };

    static void install(lua_State* L);

    // Calls the Lua handler a GUI declared for the event, when it has one.
    static void deliverEvent(lua_State* L, haylen::ui::Gui& gui, const haylen::ui::NodeEvent& event);

    // Drops the handlers of a GUI that is no longer mounted and ends everything its userdata owns.
    static void forgetGui(lua_State* L, const haylen::ui::Gui& gui);

    // Builds a GUI that is not mounted yet from the node table at the index, with its handlers, and pushes its userdata.
    [[nodiscard]] static std::shared_ptr<haylen::ui::Gui> buildGui(lua_State* L, int tree, haylen::ui::Placement placement, bool sharedFocus);

    // Pushes the userdata of a GUI, or `nil` for a GUI mounted from C++.
    static void pushGui(lua_State* L, const std::shared_ptr<haylen::ui::Gui>& gui);

    // Returns the GUI of the userdata at the index, or null for any other value.
    [[nodiscard]] static std::shared_ptr<haylen::ui::Gui> toGui(lua_State* L, int index);

    // Returns the GUI of the method that runs, the userdata at index 1, or raises an error for any other value.
    [[nodiscard]] static haylen::ui::Gui& checkGui(lua_State* L);

    [[nodiscard]] static haylen::ui::Ui& getUi(lua_State* L);

    // Converts the node table at the index into the template of a cell, which takes no handlers, such as the cell of a property editor.
    [[nodiscard]] static haylen::core::Json convertTemplate(lua_State* L, int index);

    // Converts the node table at the index into the tree that the component kind of Lua `kind` builds, which takes no handlers, since its nodes are built again whenever a property of their component changes.
    [[nodiscard]] static haylen::core::Json convertComponentTree(lua_State* L, int index, std::string_view kind);

  private:
    // The registry keeps one entry per mounted GUI, keyed by the GUI address: its userdata and the handlers of its nodes by id and event name.
    static constexpr const char* kHandlersKey = "haylen.ui.handlers";
    static constexpr std::array<std::string_view, 6> kMountFields{"placement", "layer", "owner", "sharedFocus", "model", "surface"};
    static constexpr std::array<std::string_view, 1> kSetThemeFields{"transition"};
    static constexpr std::array<std::string_view, 2> kTransitionFields{"duration", "ease"};

    // The longest transition between two themes, in seconds.
    static constexpr float kMaximumTransition = 10.0F;
    static constexpr std::array<std::string_view, 1> kOwnerFields{"owner"};
    static constexpr std::array<std::string_view, 2> kThemeFields{"base", "owner"};
    static constexpr std::array<std::string_view, 3> kPopupFields{"side", "align", "gap"};
    static constexpr float kMinimumTextScale = 0.5F;
    static constexpr float kMaximumTextScale = 4.0F;

    static void pushRoot(lua_State* L);
    [[nodiscard]] static std::optional<std::string> handlerEvent(lua_State* L, int key, int value);
    static void storeHandler(lua_State* L, int handlers, const std::string& id, const std::string& event, int value);
    static void storeHandlers(lua_State* L, int handlers, const std::string& id, int collected);

    // Throws `std::invalid_argument` for a handler of the table at the collected index whose event no node of the kind reports. A collection takes those of its cells too, whose templates `types` holds, as `ComponentRegistry::findReporting` tells. A kind that nobody registered fails when its node is made.
    static void requireEvents(lua_State* L, int collected, std::string_view kind, const haylen::core::Json& types);
    [[nodiscard]] static std::string toHandler(std::string_view event);
    [[nodiscard]] static std::string nextGeneratedId(lua_State* L);

    // Converts a node table, pulling its handlers into the handlers table at the given index. A handlers index of 0 converts the node of a collection template, which takes no handlers.
    [[nodiscard]] static haylen::core::Json convertNode(lua_State* L, int index, int handlers, std::size_t depth, std::size_t& count);

    // Returns the places of the nodes in a list, in order. A `nil` or a `false` between them is a node that a condition left out, so what follows it counts, which the length of a table does not tell.
    [[nodiscard]] static std::vector<lua_Integer> listChildren(lua_State* L, int index);

    // Reads the value of a property of a kind, and names the property when it holds what no property takes, such as a function or a color object.
    [[nodiscard]] static haylen::core::Json convertValue(lua_State* L, int index, std::string_view name, std::string_view kind);
    [[nodiscard]] static haylen::core::Json convertTypes(lua_State* L, int index, std::size_t depth, std::size_t& count);

    // Whether the name means the collection of the engine, whose types hold templates.
    [[nodiscard]] static bool isCollection(lua_State* L, std::string_view kind);

    [[nodiscard]] static haylen::core::Json convertProperties(lua_State* L, int index, int collected, std::string_view kind);
    static void collectIds(const haylen::core::Json& node, std::vector<std::string>& ids);
    [[nodiscard]] static bool pushHandlers(lua_State* L, const haylen::ui::Gui& gui);
    static void pruneHandlers(lua_State* L, int handlers, const haylen::ui::Gui& gui, std::vector<std::string> left);
    static void keepLastHandler(lua_State* L, int handlers, const std::string& id, bool disappears, int disappearing);
    static void listenToHandlers(lua_State* L, haylen::ui::Gui& gui, int handlers);
    static void listenToEvents(lua_State* L, haylen::ui::Gui& gui, std::string_view id, int events);
    static void pushEventTable(lua_State* L, const haylen::ui::Gui& gui, const haylen::ui::NodeEvent& event);
    static void pushCell(lua_State* L, const haylen::ui::NodeEvent::Cell& cell);
    static void callListener(lua_State* L, const lua::Owners::Function& listener, haylen::ui::Gui& gui, const haylen::ui::NodeEvent& event);
    template <typename Mount> static void pushGuiEvent(lua_State* L, const Mount& event);

    static int mount(lua_State* L);
    static int guiSet(lua_State* L);
    static int guiReplaceChildren(lua_State* L);
    static int guiSetStyle(lua_State* L);
    static int guiRemoveHandler(lua_State* L);
    static int guiGet(lua_State* L);
    static int guiBounds(lua_State* L);
    static int guiMeasure(lua_State* L);
    static int guiHitTest(lua_State* L);
    static int guiStates(lua_State* L);
    static int guiHas(lua_State* L);
    static int guiCommand(lua_State* L);
    static int guiClose(lua_State* L);
    static int guiVisible(lua_State* L);
    static int guiSetVisible(lua_State* L);
    static int guiSharedFocus(lua_State* L);
    static int guiSetSharedFocus(lua_State* L);
    static int guiModel(lua_State* L);
    static int guiSetModel(lua_State* L);

    // Binds the GUI to the model at the index, or lets it go for nil, and keeps the object of the model with the GUI, so `gui.model` returns the same object.
    static void bindModel(lua_State* L, const std::shared_ptr<haylen::ui::Gui>& gui, int model);
    static int guiMounted(lua_State* L);
    static int guiPlacement(lua_State* L);
    static int guiAnchorTo(lua_State* L);
    static int guiAnchor(lua_State* L);
    static int guiTransform(lua_State* L);
    static int guiNode(lua_State* L);
    static int guiCollection(lua_State* L);
    static int node(lua_State* L);
    static int kindBuilder(lua_State* L);
    static int moduleIndex(lua_State* L);
    static int setTheme(lua_State* L);
    static int themeToken(lua_State* L);
    static int setForcedColors(lua_State* L);
    [[nodiscard]] static haylen::ui::Ui::ThemeTransition readTransition(lua_State* L, int index, const haylen::ui::Theme& theme);
    [[nodiscard]] static float readThemeDuration(lua_State* L, int index, const haylen::ui::Theme& theme);
    [[nodiscard]] static haylen::ui::Theme::Bezier readThemeEasing(lua_State* L, int index, const haylen::ui::Theme& theme);
    static void pushTypeStyle(lua_State* L, const haylen::ui::Theme::TypeStyle& type);
    static void pushElevation(lua_State* L, const haylen::ui::Theme::Elevation& elevation);

    // Sets a field of the table on the top of the stack.
    template <typename T> static void setField(lua_State* L, const char* field, const T& value) {
        lua::Stack::push(L, value);
        lua_setfield(L, -2, field);
    }
    static int theme(lua_State* L);
    static int themes(lua_State* L);

    // The theme that the option `base` names, or the default one.
    [[nodiscard]] static std::string readThemeBase(const std::optional<lua::Options>& options);
    static int loadTheme(lua_State* L);
    static int addTheme(lua_State* L);
    static int themeColor(lua_State* L);
    static int themeMetric(lua_State* L);
    static int themeFont(lua_State* L);
    static int themeImageFilter(lua_State* L);
    static int addImage(lua_State* L);
    static int themeSurface(lua_State* L);
    static int themeSound(lua_State* L);
    static int on(lua_State* L);
    static int covering(lua_State* L);
    static int usingPointer(lua_State* L);
    static int gestureDecisions(lua_State* L);
    static int usingWheel(lua_State* L);
    static int usingKeyboard(lua_State* L);
    static int focused(lua_State* L);
    static int focusOwner(lua_State* L);
    static int clearFocus(lua_State* L);
    static int focusRingVisible(lua_State* L);
    static int popupArea(lua_State* L);
    static int placePopup(lua_State* L);
    static int safeAreaVisible(lua_State* L);
    static int setSafeAreaVisible(lua_State* L);
    static int setDirection(lua_State* L);
    static int setScaleMode(lua_State* L);
    static int scaleMode(lua_State* L);
    static int setScale(lua_State* L);
    static int scale(lua_State* L);
    static int scaling(lua_State* L);
    static int setTextScale(lua_State* L);
    static int textScale(lua_State* L);
    static int resolvedTextScale(lua_State* L);
    static int direction(lua_State* L);
    static int resolvedDirection(lua_State* L);
    static int kinds(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::ui

namespace haylen::core {

template <> struct EnumNames<haylen::lua::ui::UiBinding::ModuleEvent> : EnumTable<haylen::lua::ui::UiBinding::ModuleEvent> {
    static constexpr std::array<Entry, 1> kNames{{{"event", Value::Event}}};
};

} // namespace haylen::core
