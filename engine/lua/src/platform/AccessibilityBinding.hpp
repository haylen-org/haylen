#pragma once

#include <array>
#include <string_view>

#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/AccessibilitySettings.hpp"

struct lua_State;

namespace haylen::lua::platform {
// Installs `haylen.accessibility`, which reads the accessibility settings of the system with the text size and the forced colors, says announcements and reads and acts on the elements that screen readers read.
class AccessibilityBinding final {
  public:
    static void install(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 1> kAnnounceOptions{"interrupt"};
    static constexpr std::array<std::string_view, 3> kPerformOptions{"selectionStart", "selectionEnd", "text"};

    static void pushElement(lua_State* L, const haylen::platform::AccessibilityElement& element);
    static void pushText(lua_State* L, const haylen::platform::AccessibilityElement::TextRuns& text);
    static void pushSettings(lua_State* L, const haylen::platform::AccessibilitySettings& value);
    static void pushSettingsChanged(lua_State* L, const haylen::platform::Accessibility::AccessibilitySettingsChanged& event);

    static int settings(lua_State* L);
    static int scaleText(lua_State* L);
    static int announce(lua_State* L);
    static int elements(lua_State* L);
    static int focused(lua_State* L);
    static int perform(lua_State* L);
    static int setTreeEnabled(lua_State* L);
    static int treeEnabled(lua_State* L);
    static int setOutputMirrorEnabled(lua_State* L);
    static int outputMirrorEnabled(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::platform
