#pragma once

#include "haylen/math/Insets.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "haylen/ui/motion/Transition.hpp"

struct lua_State;

namespace haylen::lua::ui {

// Adds the inspector of the GUIs to `haylen.ui` and to the `Gui` class: the tree of a GUI, the style of a node with the origin of every value, the path and the targets of the focus, the log of events, the counters of the frame and the layout bounds drawn over the GUIs. Sizes and places are in design units.
class InspectorBinding final {
  public:
    // Adds the functions of the inspector to the module table at the index.
    static void addTo(lua_State* L, int module);

    // The methods `inspect` and `inspectStyle` of the `Gui` class.
    static int inspectGui(lua_State* L);
    static int inspectStyle(lua_State* L);

  private:
    static int inspecting(lua_State* L);
    static int setInspecting(lua_State* L);
    static int layoutBoundsVisible(lua_State* L);
    static int setLayoutBoundsVisible(lua_State* L);
    static int focusPath(lua_State* L);
    static int focusTargets(lua_State* L);
    static int eventLog(lua_State* L);
    static int clearEventLog(lua_State* L);
    static int counters(lua_State* L);

    static void addTargets(lua_State* L, const haylen::ui::Ui::View& view);
    static void pushStates(lua_State* L, const haylen::ui::InteractionState& states);
    static void pushConstraints(lua_State* L, const haylen::ui::Context& context, const haylen::ui::Constraints& constraints);
    static void pushAxis(lua_State* L, haylen::ui::Constraints::Mode mode, float minimum, float maximum, float scale);
    static void pushTransition(lua_State* L, const haylen::ui::Transition& transition);

    [[nodiscard]] static haylen::math::Insets toDesignInsets(const haylen::ui::Context& context, const haylen::math::Insets& insets);
    [[nodiscard]] static float getDesignScale(const haylen::ui::Context& context);
};

} // namespace haylen::lua::ui
