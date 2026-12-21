#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/debug/DebugWindow.hpp"
#include "haylen/math/Vec2.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua::debug {

// A window of the debug tools that a script adds with `debug.addWindow`: its body function returns the node tables of its body each time it shows or refreshes, its listener hears the events of its nodes and its close function learns when the person closed it. The functions belong to the owner of the window, so the window shows an empty body once the owner ended.
class ScriptedDebugWindow final : public haylen::debug::DebugWindow {
  public:
    // The functions of the window, of which only the body is required.
    struct Functions {
        std::shared_ptr<lua::Owners::Function> body;
        std::shared_ptr<lua::Owners::Function> listener;
        std::shared_ptr<lua::Owners::Function> closed;
    };

    ScriptedDebugWindow(lua_State* L, std::string windowTitle, Side windowSide, math::Vec2 windowSize, Functions windowFunctions);

    [[nodiscard]] std::string_view getTitle() const override {
        return title;
    }
    [[nodiscard]] bool isShown() const override {
        return shown;
    }
    [[nodiscard]] math::Vec2 getSize() const override {
        return size;
    }
    [[nodiscard]] Side getSide() const override {
        return side;
    }

    [[nodiscard]] core::Json buildBody() override;
    void update(ui::Gui& gui, double seconds) override;
    void hear(ui::Gui& gui, const ui::NodeEvent& event) override;
    void close() override;

    void setShown(bool value) noexcept {
        shown = value;
    }

    // Builds the body again from the body function in the next frame that shows the window.
    void refresh() noexcept {
        refreshing = true;
    }

    // Takes the window out of the debug tools for good, which let go of it, so the caller keeps the window while it leaves.
    void remove();

    void setConnection(core::Connection value) noexcept {
        connection = std::move(value);
    }

  private:
    lua_State* state;
    std::string title;
    Side side;
    math::Vec2 size;
    Functions functions;
    core::Connection connection;
    bool shown = true;
    bool refreshing = false;
};

} // namespace haylen::lua::debug
