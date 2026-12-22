#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/Window.hpp"

namespace haylen::platform {

// An app that runs inside another app, such as the app that an editor edits, with an engine, a Lua state, a package, a configuration, services, jobs and storage of its own over a surface of the size, density and safe area that the app around it gives. It draws into a texture of the GPU device of the app around it, which that app shows like any texture, with no copy through the CPU, plays its sound through a voice of the mixer of the app around it, and reaches only the services of the process that every app shares, such as the system information, the network and the clipboard, never the window, the native views, the links or the audio output of the app around it. Its Lua runs with an execution budget whether or not it runs in development, so a loop that never ends, an error or a quit of the embedded app stops it alone. A native crash or the memory of the system that runs out ends the whole process. The two apps exchange messages through `send` and `haylen.platform.EmbeddedHost`, and share nothing else. `EmbeddedRuntimesPlugin::create` makes it, and its frames run inside the frames of the app around it, on the frame thread.
class EmbeddedRuntime final {
  public:
    // Whether the app runs: stopped, before it started or after it quit, failed to start or was stopped, running, or paused in the background, where it runs as its lifecycle options in `haylen.json` say an app in the background runs.
    enum class Status : std::uint8_t {
        Stopped,
        Running,
        Paused,
    };

    // What the embedded app asks of its window, which holds for its surface alone and which the app around it applies to the view that shows it, such as a cursor over the view or the view in fullscreen.
    struct WindowRequests {
        std::string title;
        bool fullscreen = false;
        Window::Cursor cursor = Window::Cursor::Default;
        Window::MouseMode mouseMode = Window::MouseMode::Normal;
        Orientation orientation = Orientation::Any;

        [[nodiscard]] bool operator==(const WindowRequests&) const = default;
    };

    // How the embedded app runs: its package, the application that plays it, which is the application of the program unless another one is named, the size of its surface in points, the pixels of each point, its safe area in points, its launch arguments, whether it reaches native code through `ffi`, `process` and `haylen.native`, the budget of its Lua, the bus of the mixer of the app around it that its sound plays through, and the address of the development server that gives it a development session of its own, or none.
    struct Options {
        std::shared_ptr<io::Package> package;
        std::function<std::unique_ptr<core::Application>()> createApplication = &core::Application::create;
        math::Vec2 size{640.0F, 360.0F};
        float density = 1.0F;
        math::Insets safeArea{};
        std::vector<std::string> arguments;
        bool nativeAccess = false;
        core::Engine::Budget budget{};
        std::string bus{"master"};
        std::string developmentServer;
    };

    // A line of the log that the embedded app wrote on the frame thread, with its level.
    struct LogLine {
        core::Log::Level level = core::Log::Level::Info;
        std::string text;
    };

    // The longest side of the surface in pixels.
    static constexpr int kMaxSide = 8192;

    // The bounds of the budget of its Lua, which the section `lua` of `haylen.json` keeps too.
    static constexpr std::chrono::milliseconds kMinBudgetTime{100};
    static constexpr std::chrono::milliseconds kMaxBudgetTime{600000};
    static constexpr std::size_t kMinBudgetMemory = std::size_t{16} * 1024 * 1024;
    static constexpr std::size_t kMaxBudgetMemory = std::size_t{4096} * 1024 * 1024;

    // Takes the number that names the app among the embedded apps of the app around it. Throws `std::invalid_argument` for options without a package, a size or a density that is not positive and finite, or a surface whose side in pixels passes `kMaxSide` or a budget outside its bounds, and for a bus that the mixer of the app around it does not have.
    EmbeddedRuntime(core::Engine& host, std::uint64_t id, Options options);
    ~EmbeddedRuntime();

    EmbeddedRuntime(const EmbeddedRuntime&) = delete;
    EmbeddedRuntime& operator=(const EmbeddedRuntime&) = delete;

    // Starts the app from its package, which loads it again, and shows the error screen of the app in its texture when the package cannot open or its `haylen.json` is invalid. Throws `std::logic_error` while the app runs.
    void start();

    // Stops the app and closes its engine, whose texture keeps its last frame.
    void stop();

    // Stops the app when it runs and starts it again from its package.
    void restart();

    // Stops the app and lets go of its texture, after which `start`, `restart`, `setPaused`, `resize`, `capture` and `getTexture` throw `std::logic_error`. The runtime lives no longer than the engine of the app around it, whose plugin destroys every runtime it made as it stops.
    void destroy();
    [[nodiscard]] bool isDestroyed() const noexcept;

    // Sends the app to the background, or brings it back to the foreground. An app that goes to the background with the input of the player loses that input first, so every key, button and finger that went down in it goes up.
    void setPaused(bool value);

    // Gives the app the input of the player, or takes it away, as the window of an app gains or loses the focus. While it has it, the gamepads of the app around it are gamepads of the app, and the text fields of the app edit through the text input of the app around it, with the input methods and the on-screen keyboard of the system. Losing it releases every key, button and finger that went down in the app, and the gamepads stay with the app at rest.
    void setFocused(bool value);
    [[nodiscard]] bool isFocused() const noexcept;

    // Where the app around it shows the surface, in framebuffer pixels of its window, which places the text field that the app edits for the input methods and the on-screen keyboard of the system.
    void setPlacement(const math::Rect2D& pixels);

    // Gives the surface a new size and density, which the app hears as a resize of its window from its next frame. Throws `std::invalid_argument` as the constructor does.
    void resize(math::Vec2 size, float density, const math::Insets& safeArea);

    // Sends the app a message, which it hears on `haylen.platform.EmbeddedHost` at the start of its next frame. Throws `std::logic_error` while the app does not run.
    void send(std::string_view name, const core::Json& data);

    // Hands the app an event of the platform, such as input in pixels of its surface, which it handles at the start of its next frame. Events reach no app that does not run.
    void handleEvent(const Event& event);

    // Reads the pixels of the last frame of the app, which a read whose owner ended by then never hands over.
    void capture(graphics::Device::ReadCallback done, core::Lifetime owner = {});

    // Runs a frame of the app, which `EmbeddedRuntimes` does in every frame of the app around it.
    void frame(double seconds);

    [[nodiscard]] Status getStatus() const noexcept;

    // The number that names the app among the embedded apps of the app around it, such as in the property `runtime` of a `runtimeView`, which no other embedded app of that app takes.
    [[nodiscard]] std::uint64_t getId() const noexcept;

    // The texture that the app draws into, as large as its surface in pixels, which holds its last frame.
    [[nodiscard]] const graphics::Texture& getTexture() const;

    [[nodiscard]] math::Vec2 getSize() const noexcept;
    [[nodiscard]] float getDensity() const noexcept;
    [[nodiscard]] const math::Insets& getSafeArea() const noexcept;
    [[nodiscard]] const WindowRequests& getWindowRequests() const noexcept;

    // The status the app quit with, which a running app has not set yet and reads as 0.
    [[nodiscard]] std::uint8_t getExitStatus() const noexcept;

    // The engine of the app while it runs, or none.
    [[nodiscard]] core::Engine* getEngine() noexcept;

    // The lines of the log that the app writes on the frame thread.
    core::Signal<const LogLine&> logged;

    // An error that stopped the app, with the phase it happened in, such as `startup`, `lifecycle` or `frame`, which its error screen shows in its texture.
    core::Signal<const core::AppError&, std::string_view> failed;

    core::Signal<Status> statusChanged;

    // The app changed what it asks of its window, such as fullscreen, which the app around it applies to the view that shows the app, such as the whole screen for a fullscreen app.
    core::Signal<const WindowRequests&> windowRequested;

    // A message that the app sends through `haylen.platform.EmbeddedHost`.
    core::Signal<std::string_view, const core::Json&> messageReceived;

    // The app quit with its status.
    core::Signal<std::uint8_t> quit;

  private:
    struct State;

    void open(std::shared_ptr<io::Package> source);
    void reopen(std::shared_ptr<io::Package> source);
    void launch(const core::Engine::Launch& request);
    void end();
    void close();
    void requireAlive() const;
    void setStatus(Status value);
    void followFocus(bool before);
    void report();

    std::unique_ptr<State> state;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::EmbeddedRuntime::Status> : EnumTable<haylen::platform::EmbeddedRuntime::Status> {
    static constexpr std::array<Entry, 3> kNames{{{"stopped", Value::Stopped}, {"running", Value::Running}, {"paused", Value::Paused}}};
};

} // namespace haylen::core
