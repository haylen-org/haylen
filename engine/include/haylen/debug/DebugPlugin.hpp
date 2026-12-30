#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/RingBuffer.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/debug/Breadcrumb.hpp"
#include "haylen/debug/Console.hpp"
#include "haylen/debug/Counters.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/Inspector.hpp"
#include "haylen/debug/LogLine.hpp"
#include "haylen/debug/Monitor.hpp"
#include "haylen/debug/Picking.hpp"
#include "haylen/debug/Stats.hpp"
#include "haylen/debug/StatsDisplay.hpp"
#include "haylen/debug/TraceRecorder.hpp"
#include "haylen/debug/TypeInspector.hpp"
#include "haylen/debug/Window.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureDisplay.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/platform/CrashReportsClient.hpp"
#include "haylen/platform/Event.hpp"

namespace haylen::platform {
class ConsoleRelay;
class DevelopmentSession;
} // namespace haylen::platform

namespace haylen::ui {
class Gui;
class Ui;
} // namespace haylen::ui

namespace haylen::debug {

class AudioDrawing;
class ConsoleCommandsService;
class ConsoleService;
class WindowFrame;
class WindowsService;
class DrawingsService;
class InspectorRootsService;
class InspectorService;
class InspectorWindow;
class MonitorsService;
class SelectionOverlay;
class StatisticsService;
class StatsWindow;
class TexturesWindow;

// Shows the debug statistics and the debug drawings. Compact mode draws the main numbers in a corner with the renderer, and full mode shows the statistics window with frame times, profiler scopes, the scenes, the drawings, rendering, memory, GPU pools, counters, object counts, signals and event listeners, monitors and recent log lines. A key cycles through `off`, `compact` and `full`, F3 unless the app picks another, and `haylen.json` picks the mode the app starts with. Drawings draw over every canvas and view the app draws, by name: `physics2d` shows the bodies, shapes, joints and contacts of every physics world of 2D, `bounds2d` outlines the sprites and text blocks and names each sprite after its texture, and drawers that apps and plugins add show anything else, such as `navigation3d` and `physics3d` in the views of 3D. Another key, F4 unless the app picks another, turns every drawing on or off, and `haylen.json` names the drawings the app starts with. The developer console runs the commands of the engine and the app, from the lines that the terminal of the development server and the web page send, in development runs and wherever `haylen.json` turns it on. The statistics, the inspector and the textures are windows of the debug tools, which `addWindow` adds next to the windows of the app and its plugins. The inspector window lists and edits the values of the scenes, the autoloads, the watched values, the globals, the selection and the native objects that `watch` names, opened by F2 unless the app picks another key, by the terminal or by the console. In development it picks what the app draws under a press and shows gizmos that move, turn and scale the selection. The texture window shows what every texture on the GPU holds, opened by the console or by the app.
class DebugPlugin final : public core::Plugin {
  public:
    // A breadcrumb that the app added, valid while the event is delivered, which the plugin registers when it starts with the counts of objects.
    struct BreadcrumbAdded {
        const debug::Breadcrumb* breadcrumb = nullptr;

        static void describe(core::TypeBuilder<BreadcrumbAdded>& type) {
            type.name("BreadcrumbAdded").category(core::TypeDescriptor::Category::Event);
        }
    };

    // Objects of a counted type came or went, with how many of them did at once. Objects come and go on any thread, so these events reach their listeners at the end of the frame.
    struct ObjectCreated {
        std::string type;
        std::size_t count = 0;

        static void describe(core::TypeBuilder<ObjectCreated>& builder) {
            builder.name("ObjectCreated").category(core::TypeDescriptor::Category::Event).field<&ObjectCreated::type>("type").field<&ObjectCreated::count>("count");
        }
    };
    struct ObjectDestroyed {
        std::string type;
        std::size_t count = 0;

        static void describe(core::TypeBuilder<ObjectDestroyed>& builder) {
            builder.name("ObjectDestroyed").category(core::TypeDescriptor::Category::Event).field<&ObjectDestroyed::type>("type").field<&ObjectDestroyed::count>("count");
        }
    };

    static constexpr std::size_t kLogLines = 200;
    static constexpr std::string_view kBoundsDrawing = "bounds2d";
    static constexpr std::string_view kAudioDrawing = "audio";
    static constexpr float kBoundsLabelSize = 12.0F;
    static constexpr math::Color kBoundsColor = math::Color{1.0F, 0.62F, 0.18F, 1.0F};
    static constexpr float kLabelPadding = 3.0F;
    static constexpr float kLabelLift = 4.0F;
    static constexpr math::Color kLabelBackground = math::Color{0.043F, 0.059F, 0.094F, 0.75F};
    static constexpr std::size_t kBreadcrumbs = 100;
    static constexpr std::size_t kReportBreadcrumbs = 30;
    static constexpr std::size_t kReportLogLines = 20;
    static constexpr std::size_t kReportTextSize = 256;
    static constexpr std::string_view kCrashReportFile = "crash-report.json";
    static constexpr std::string_view kGpuCaptureFolder = "gpu-captures";

    // Draws a drawing into the debug drawing of the open canvas or view, which tells where it draws.
    using Drawer = std::function<void(const debug::DebugDrawClient& target)>;

    // A development run, which has the development session of the process, turns the console on whatever `haylen.json` says, offers the command `lua` and reports its GPU captures to the development server.
    // Runs the lines and inspections that reach the console relay of the process.
    DebugPlugin(platform::DevelopmentSession* developmentSession, platform::ConsoleRelay& consoleRelay);
    ~DebugPlugin() override;

    DebugPlugin(const DebugPlugin&) = delete;
    DebugPlugin& operator=(const DebugPlugin&) = delete;

    static constexpr std::string_view kService = "haylen.debug.Debug";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);
    void renderUi(core::Engine& engine, const core::Plugin::StageContext& context);
    void renderOverlay(core::Engine& engine, const core::Plugin::StageContext& context);
    void endFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    void setStatsMode(debug::StatsDisplay::Mode value) noexcept {
        statsMode = value;
    }
    [[nodiscard]] debug::StatsDisplay::Mode getStatsMode() const noexcept {
        return statsMode;
    }

    // The display of the compact statistics, whose items the overlay and the API pick.
    [[nodiscard]] debug::StatsDisplay& getStatsDisplay() noexcept {
        return statsDisplay;
    }
    void setToggleKey(std::optional<input::Key> value) noexcept {
        toggleKey = value;
    }
    [[nodiscard]] std::optional<input::Key> getToggleKey() const noexcept {
        return toggleKey;
    }

    void setDrawing(std::string_view name, bool enabled);
    [[nodiscard]] bool isDrawing(std::string_view name) const;

    // The names of the drawings that are on, and of every drawing with a drawer, each in order of name. The names of every drawing fill the vector of the reader in the storage it holds.
    [[nodiscard]] std::vector<std::string> getDrawings() const;
    void readDrawingNames(std::vector<std::string>& names) const;

    // Adds a drawer to a drawing by name, which several drawers may share, and disconnecting the connection removes it. A drawer whose owner ended draws no more, and its drawing goes with its last drawer.
    core::Connection addDrawer(std::string name, Drawer drawer, core::Lifetime lifetime = {});

    // Hands a debug drawing that a renderer opens, such as a canvas of 2D or a view of 3D, to every drawer of every drawing that is on.
    void draw(const debug::DebugDrawClient& target);

    // Draws a label over the screen in the frame, above a point in design units, with its size in points of the screen, in the dark panel and the font of the windows of the debug tools. The labels draw over every canvas in the stage `haylen.stage.overlay` and leave with the frame.
    void addLabel(math::Vec2 position, std::string_view text, float size, math::Color color);

    void setDrawKey(std::optional<input::Key> value) noexcept {
        drawKey = value;
    }
    [[nodiscard]] std::optional<input::Key> getDrawKey() const noexcept {
        return drawKey;
    }

    // Publishes `objectCreated` and `objectDestroyed` on the event bus, queued for the end of the frame, for every object the statistics count. It costs time with many objects, so it starts off.
    void setObjectEvents(bool value);
    [[nodiscard]] bool hasObjectEvents() const noexcept {
        return objectEvents.isConnected();
    }

    // Measures how long the GPU takes for each pass, whose times `graphics::Device::getPassTimes` returns, where the GPU device has the capability `passTiming`. It costs the GPU a little, so it starts off, and a trace measures the passes while it records.
    void setPassTiming(bool value);
    [[nodiscard]] bool isPassTiming() const noexcept {
        return passTiming;
    }

    // Takes a snapshot of the engine statistics, with the rendering of the last frame the renderer finished, or takes it again into one that a reader keeps.
    [[nodiscard]] debug::Stats captureStats(core::Engine& engine) const;
    void updateStats(core::Engine& engine, debug::Stats& stats) const;

    // Adds a monitor sampled once per frame, replacing the monitor with the same name. Disconnecting the connection removes the monitor, and blocking it holds the value and history without sampling. A monitor whose owner ended samples no more and leaves after the next sampling pass.
    core::Connection addMonitor(std::string name, debug::Monitor::Sampler sampler, core::Lifetime lifetime = {});
    bool removeMonitor(std::string_view name);
    void readMonitors(std::vector<std::shared_ptr<debug::Monitor>>& registered) const;

    // Fills `recent` with the latest printed lines, oldest first, from any thread that logged, in the storage it holds.
    void readRecentLog(std::vector<debug::LogLine>& recent) const;

    // Starts recording the scopes and frames of the profiler, the jobs of the workers and the times of the frames and the passes of the GPU into a new trace, for a number of frames or until it stops. Starting while a trace records throws `std::logic_error`.
    void startTrace(std::optional<int> frames, std::size_t capacity);

    // Stops recording and returns the trace, or null when no trace was started since the last stop.
    std::shared_ptr<debug::TraceRecorder> stopTrace();
    [[nodiscard]] bool isTracing() const noexcept {
        return tracing;
    }

    // Records the next frames of the GPU device into a capture of the capture tool of its graphics API, in the folder `gpu-captures` of the storage of the app under the time it started, and hands the path of its file to the callback, or the reason it failed. The end of the capture also reaches the log and, in development, the development server. The end of the lifetime drops the call, and the capture still reaches its file. Throws like `graphics::Device::captureFrames`.
    void captureGpu(int frames, graphics::Device::CaptureCallback done, core::Lifetime lifetime = {});

    // Names a file that a tool writes now, such as a capture, after the time in UTC to the millisecond, so the names sort in the order the files were made.
    [[nodiscard]] static std::string makeCaptureName();

    // Adds a breadcrumb that the report of a crash carries, and publishes `breadcrumbAdded` for the plugins that forward breadcrumbs to their services.
    void addBreadcrumb(std::string message, core::Json data);
    [[nodiscard]] const core::RingBuffer<debug::Breadcrumb>& getBreadcrumbs() const noexcept {
        return breadcrumbs;
    }

    // The report of the native crash that ended the last run of the app, as `{reason, context}` with the breadcrumbs and log lines of its context, or null.
    [[nodiscard]] const core::Json& getLastCrash() const noexcept {
        return lastCrash;
    }

    [[nodiscard]] debug::Console& getConsole() noexcept {
        return console;
    }

    // Whether the console runs the lines of the development server and the web page and the inspector opens, which a development run and the setting `debug.console` of `haylen.json` allow. The app runs its own commands either way.
    [[nodiscard]] bool isConsoleEnabled() const noexcept {
        return consoleEnabled;
    }
    void setInspectorVisible(bool value);

    [[nodiscard]] bool isInspectorVisible() const noexcept {
        return inspectorVisible;
    }
    void setInspectorKey(std::optional<input::Key> value) noexcept {
        inspectorKey = value;
    }

    // Shows or hides the texture window, which lists every texture that lives on the GPU and shows what the chosen one holds. Throws `std::logic_error` where the console is off, as the inspector does.
    void setTexturesVisible(bool value);
    [[nodiscard]] bool isTexturesVisible() const noexcept {
        return texturesVisible;
    }

    // Shows a texture in the texture window, which opens for it, with the mip level, the layer, the channels and the range of the display. Throws `std::logic_error` where the console is off and `std::invalid_argument` for a view of another texture, for the frames of a stream of the system and for a display that the texture cannot take.
    void showTexture(const graphics::Texture& texture, const graphics::TextureDisplay& display);

    // Fills the list with the textures that the texture window lists: those of the app, of its render targets and of the renderers.
    void readTextures(std::vector<graphics::Texture>& textures) const;

    // Turns on the pick on the screen while the inspector shows: a press on the app selects what draws under it instead of reaching the app, and gizmos move, turn and scale the selection. Throws `std::logic_error` outside development, where the renderer offers nothing to pick.
    void setPicking(bool value);
    [[nodiscard]] bool isPicking() const noexcept {
        return picking;
    }

    // The picking that the drawers of things that can be selected offer them to, which the 2D renderer reaches on its own and other renderers, such as those of plugins, reach here.
    [[nodiscard]] debug::Picking& getPicking() noexcept {
        return picker;
    }
    [[nodiscard]] std::optional<input::Key> getInspectorKey() const noexcept {
        return inspectorKey;
    }

    // Adds a window of the debug tools, which shows over every GUI of the app while it says it is shown, over the windows added before it. Disconnecting the connection removes the window, blocking it hides it, and a window whose owner ended leaves before the next frame shows the windows. The statistics, the inspector and the textures are the windows that the plugin adds itself.
    core::Connection addWindow(std::shared_ptr<debug::Window> window, core::Lifetime lifetime = {});

    // The GUI of the window with the title, once it showed, or null, such as for tests and tools that read what a window shows.
    [[nodiscard]] std::shared_ptr<ui::Gui> findWindow(std::string_view title) const;

    // Moves the statistics to the next mode, from `off` to `compact` to `full` and back to `off`, as their key does.
    void cycleStatsMode() noexcept;

    // Gives the statistics the reader of the bytes that the scripts of the app hold, which the plugin that runs them sets while they run, or an empty reader once they stopped. Throws `std::logic_error` while another runtime holds the place, since the memory of a second one counts through the service `haylen.core.Memory`.
    void setScriptMemory(std::function<std::size_t()> reader);

    // The bytes that the scripts of the app hold, or 0 for an app without scripts.
    [[nodiscard]] std::size_t getScriptMemory() const;

    // Gives the statistics the reader of the named signals of the scripts of the app with their listeners, or an empty reader once the scripts stopped. Throws `std::logic_error` while another runtime holds the place, since a second one shows its counts through the service `haylen.debug.Monitors`.
    void setScriptSignals(std::function<void(std::vector<core::EventBus::Topic>&)> reader);

    // Reads the named signals of the scripts of the app into the storage of the list, which an app without scripts leaves empty.
    void readScriptSignals(std::vector<core::EventBus::Topic>& signals) const;

    // Gives the inspector the provider of the values of the scripts of the app, such as the values of its Lua state, or none. Throws `std::logic_error` while another runtime holds the place, since a second one adds a root of its own through the service `haylen.debug.InspectorRoots`.
    void setScriptValues(debug::Inspector::Provider* value);

    // Lists the object under the name in the root `objects` of the inspector, with the properties that its registered type marks with `inspect`, until its lifetime ends. Throws `std::invalid_argument` for a name that another object holds and `std::logic_error` for a type that is not registered.
    template <typename T> void watch(std::string name, T& object, core::Lifetime lifetime) {
        inspector.watch(std::move(name), getTypes().template get<T>(), &object, std::move(lifetime));
    }
    void unwatch(std::string_view name) noexcept;

    // Returns the inspector, which lists the objects that native code watches and the values of the scripts of the app.
    [[nodiscard]] debug::TypeInspector& getInspector() noexcept {
        return inspector;
    }

    // Turns every drawing off while any is on, and otherwise turns on every drawing the engine and the app know, as the key of the drawings does.
    void toggleDrawings();

  private:
    // A label of the frame, whose text lies in `labelText` from its first byte.
    struct Label {
        math::Vec2 position;
        float size = 0.0F;
        math::Color color;
        std::size_t first = 0;
        std::size_t length = 0;
    };

    // Whether the statistics, the inspector or a trace show what changes from frame to frame.
    [[nodiscard]] bool isMoving() const;

    // The keys of the statistics, the drawings and the inspector.
    void handleKey(const platform::Event& event);

    // A registered monitor and the link of its connection, which ends once the monitor is removed or replaced.
    struct MonitorEntry final : core::Connection::Link {
        DebugPlugin* plugin = nullptr;
        std::shared_ptr<debug::Monitor> monitor;
        core::Lifetime owner;
        bool blocked = false;

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return plugin != nullptr && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    // A window of the debug tools with the frame that shows it and the link of its connection, which ends once the window is removed.
    struct WindowEntry final : core::Connection::Link {
        DebugPlugin* plugin = nullptr;
        std::shared_ptr<debug::WindowFrame> frame;
        core::Lifetime owner;
        bool blocked = false;

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return plugin != nullptr && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    // A drawer and the link of its connection, which ends once the drawer is removed.
    struct DrawerEntry final : core::Connection::Link {
        DebugPlugin* plugin = nullptr;
        std::string name;
        Drawer drawer;
        core::Lifetime owner;
        bool blocked = false;

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return plugin != nullptr && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    void record(core::Log::Level level, std::string_view line);
    void requireTexturesWindow() const;
    void addBuiltInCommands(core::Engine& engine);
    void addGuiCommands(ui::Ui& ui);
    void runRelayedLines(core::Engine& engine);
    // Throws `std::logic_error` before the plugin started.
    [[nodiscard]] const core::TypeRegistry& getTypes() const;

    // Hands the hit of the pick that looked through the draws of this frame to the inspector, which selects it, or clears the selection when nothing drew under the press.
    void resolvePick();

    void answerInspection(const std::vector<std::string>& path, const std::function<void(bool ok, const core::Json& result)>& reply);
    [[nodiscard]] core::Json describeCommands() const;
    void detachTrace();
    void recordGpuTimes(core::Engine& engine);
    void readLastCrash(core::Engine& engine);
    void publishCrashContext(core::Engine& engine);
    [[nodiscard]] static std::string cut(std::string_view text);
    [[nodiscard]] static std::string describeNames(const std::vector<std::string>& names);
    void reportCapture(int frames, const core::Result<std::filesystem::path>& path);

    // Draws the drawings that are on into the canvas that is about to close.
    void drawOverlay(core::Engine& engine, graphics2d::Renderer2D& renderer);

    // Draws the labels of the frame over the screen and forgets them, keeping the room they took for the next frame.
    void drawLabels(core::Engine& engine);

    void removeEndedDrawers();

    // Removes the entries that match, ending their connections.
    bool removeMonitors(const std::function<bool(const MonitorEntry&)>& matches);
    void removeWindows(const std::function<bool(const WindowEntry&)>& matches);

    // Shows the windows of the debug tools that are shown, `seconds` of real time after the last frame, from a snapshot, since a window may add or remove windows.
    void showWindows(ui::Ui& ui, double seconds);

    mutable std::mutex linesMutex;
    std::deque<debug::LogLine> lines;
    std::vector<std::shared_ptr<MonitorEntry>> monitors;
    std::vector<std::shared_ptr<DrawerEntry>> drawers;
    std::vector<std::shared_ptr<MonitorEntry>> monitorSnapshot;
    std::vector<std::shared_ptr<DrawerEntry>> drawerSnapshot;
    std::vector<Label> labels;
    std::string labelText;
    std::vector<std::shared_ptr<WindowEntry>> windows;
    std::vector<std::shared_ptr<WindowEntry>> windowSnapshot;
    std::set<std::string, std::less<>> drawings;
    core::Engine* owner = nullptr;
    platform::DevelopmentSession* session = nullptr;
    platform::ConsoleRelay& relay;
    HaylenObject inputObject{};
    HaylenObject rendererObject{};
    HaylenObject viewportObject{};
    HaylenObject fontsObject{};
    HaylenObject mixerObject{};
    HaylenObject crashReportsObject{};
    platform::CrashReportsClient crashReports;
    debug::Counters lastRendering;
    std::uint64_t listener = 0;
    core::Connection overlay;
    std::optional<input::Key> toggleKey = input::Key::F3;
    std::optional<input::Key> drawKey = input::Key::F4;
    debug::StatsDisplay::Mode statsMode = debug::StatsDisplay::Mode::Off;
    debug::StatsDisplay statsDisplay;
    debug::Console console;
    std::unique_ptr<DrawingsService> drawingsService;
    std::unique_ptr<MonitorsService> monitorsService;
    std::unique_ptr<ConsoleCommandsService> consoleCommandsService;
    std::unique_ptr<ConsoleService> consoleService;
    std::unique_ptr<StatisticsService> statisticsService;
    std::unique_ptr<InspectorService> inspectorService;
    std::unique_ptr<InspectorRootsService> inspectorRootsService;
    std::unique_ptr<WindowsService> windowsService;
    std::shared_ptr<debug::InspectorWindow> inspectorWindow;
    std::shared_ptr<debug::StatsWindow> statsWindow;
    std::shared_ptr<debug::TexturesWindow> texturesWindow;
    std::vector<core::Connection> builtInWindows;
    std::unique_ptr<debug::SelectionOverlay> selectionOverlay;
    std::unique_ptr<AudioDrawing> audioDrawing;
    debug::Picking picker;
    std::vector<core::Connection> builtInCommands;
    core::Connection objectEvents;
    std::optional<input::Key> inspectorKey = input::Key::F2;
    std::function<std::size_t()> scriptMemory;
    std::function<void(std::vector<core::EventBus::Topic>&)> scriptSignals;
    debug::TypeInspector inspector;
    core::RingBuffer<debug::Breadcrumb> breadcrumbs{kBreadcrumbs};
    core::Json lastCrash;
    std::atomic<bool> logChanged = false;
    bool breadcrumbsChanged = false;
    std::shared_ptr<debug::TraceRecorder> trace;
    std::optional<int> traceFramesLeft;
    std::uint64_t lastGpuFrame = 0;
    std::uint64_t lastPassFrame = 0;
    bool passTiming = false;
    bool tracing = false;
    bool development = false;
    bool consoleEnabled = false;
    bool inspectorVisible = false;
    bool texturesVisible = false;
    bool picking = false;
};

} // namespace haylen::debug
