#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>

#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/platform/EmbeddedRuntime.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::platform::EmbeddedRuntime> {
    static constexpr const char* kName = "haylen.EmbeddedRuntime";
    using Storage = std::shared_ptr<haylen::platform::EmbeddedRuntime>;
};

} // namespace haylen::lua

namespace haylen::lua::platform {

// Installs `haylen.embedded`, which runs apps inside the app with the `EmbeddedRuntime` class, and lets an app that another app runs talk to it.
class EmbeddedRuntimeBinding final {
  public:
    // What `embedded.on` listens to.
    enum class HostEvent : std::uint8_t {
        Message,
    };

    // What `runtime:on` listens to.
    enum class Event : std::uint8_t {
        Log,
        Error,
        StateChanged,
        Message,
        WindowChanged,
        Quit,
    };

    static void install(lua_State* L);

  private:
    // Holds the embedded app, whose frames run by themselves, and destroys it when its owner ends.
    class Release final : public haylen::core::Connection::Link {
      public:
        explicit Release(std::shared_ptr<haylen::platform::EmbeddedRuntime> target) : runtime(std::move(target)) {}
        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return !runtime->isDestroyed();
        }
        void setBlocked(bool) override {}
        [[nodiscard]] bool isBlocked() const noexcept override {
            return false;
        }

      private:
        std::shared_ptr<haylen::platform::EmbeddedRuntime> runtime;
    };

    static constexpr std::array<std::string_view, 12> kRuntimeOptions{"width", "height", "pixelDensity", "safeArea", "arguments", "nativeAccess", "executionBudget", "memoryBudget", "bus", "developmentServer", "console", "owner"};
    static constexpr std::array<std::string_view, 2> kResizeOptions{"pixelDensity", "safeArea"};
    static constexpr std::array<std::string_view, 1> kPlayOptions{"capture"};
    static constexpr std::array<std::string_view, 1> kListenerOptions{"owner"};

    static int open(lua_State* L);
    static int newRuntime(lua_State* L);
    static int hosted(lua_State* L);
    static int sendToHost(lua_State* L);
    static int onHost(lua_State* L);

    static int start(lua_State* L);
    static int stop(lua_State* L);
    static int restart(lua_State* L);
    static int pause(lua_State* L);
    static int resume(lua_State* L);
    static int destroy(lua_State* L);
    static int resize(lua_State* L);
    static int send(lua_State* L);
    static int capture(lua_State* L);
    static int startRecording(lua_State* L);
    static int stopRecording(lua_State* L);
    static int playAsync(lua_State* L);
    static int stopPlaying(lua_State* L);
    static int runCommandAsync(lua_State* L);
    static int on(lua_State* L);

    static int id(lua_State* L);
    static int focused(lua_State* L);
    static int state(lua_State* L);
    static int destroyed(lua_State* L);
    static int texture(lua_State* L);
    static int width(lua_State* L);
    static int height(lua_State* L);
    static int pixelDensity(lua_State* L);
    static int safeArea(lua_State* L);
    static int exitStatus(lua_State* L);
    static int title(lua_State* L);
    static int fullscreen(lua_State* L);
    static int cursor(lua_State* L);
    static int mouseMode(lua_State* L);
    static int orientation(lua_State* L);
    static int recording(lua_State* L);
    static int playing(lua_State* L);
    static int leaks(lua_State* L);

    static void pushLine(lua_State* L, const haylen::platform::EmbeddedRuntime::LogLine& line);
    static void pushError(lua_State* L, const haylen::core::AppError& error, std::string_view phase);
    static void pushMessage(lua_State* L, std::string_view name, const haylen::core::Json& data);
    static void pushRequests(lua_State* L, const haylen::platform::EmbeddedRuntime::WindowRequests& requests);
};

} // namespace haylen::lua::platform

namespace haylen::core {

template <> struct EnumNames<haylen::lua::platform::EmbeddedRuntimeBinding::HostEvent> : EnumTable<haylen::lua::platform::EmbeddedRuntimeBinding::HostEvent> {
    static constexpr std::array<Entry, 1> kNames{{{"message", Value::Message}}};
};

template <> struct EnumNames<haylen::lua::platform::EmbeddedRuntimeBinding::Event> : EnumTable<haylen::lua::platform::EmbeddedRuntimeBinding::Event> {
    static constexpr std::array<Entry, 6> kNames{{{"log", Value::Log}, {"error", Value::Error}, {"stateChanged", Value::StateChanged}, {"message", Value::Message}, {"windowChanged", Value::WindowChanged}, {"quit", Value::Quit}}};
};

} // namespace haylen::core
