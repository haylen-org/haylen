#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/audio/OutputSettings.hpp"
#include "haylen/audio/Session.hpp"
#include "haylen/content/Delivery.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/debug/StatsDisplay.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/DeviceOptions.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/FoldSimulation.hpp"
#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/SafeAreaSimulation.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowPlacement.hpp"
#include "haylen/ui/Scaling.hpp"

namespace haylen::io {
class Package;
}

namespace haylen::core {

class JsonReader;

// App settings read from `haylen.json` before any script runs, because the window exists before `source/main.lua`.
struct AppConfig {
    // The category of the app in the stores and the app menus of the systems, which the tooling maps to the category of each platform.
    enum class Category : std::uint8_t {
        Game,
        Entertainment,
        Education,
        Productivity,
        Utility,
        Graphics,
        Music,
        Video,
        Social,
        Developer,
    };

    // A transparent window opens able to let the desktop show through its transparent pixels, which it keeps for the whole run, and clears to transparent unless `clearColor` says otherwise. The desktop options change at run time through the window, and `position` places the window when it opens. The status bar of phones and tablets launches as `statusBar` says, and the engine paints `statusBarColor` behind it while it shows. The system gestures at the edges of phones and tablets follow `systemGestures`.
    struct Window {
        std::string title = "Haylen";
        int width = 1280;
        int height = 720;
        bool fullscreen = false;

        // The most framebuffer pixels in each point of the window, or nothing for every pixel of the display, as `platform::Window::setMaxPixelDensity` describes.
        std::optional<float> maxPixelDensity{};
        bool resizable = true;
        bool vsync = true;

        // The frames per second the app aims for, or nothing for every refresh of the display, as `platform::Window::setFrameRate` describes.
        std::optional<int> frameRate{};

        // Whether the frames that Vulkan draws into an Android window aim at the refreshes of the display through the Android Frame Pacing library. Without it each frame shows as soon as it is ready.
        bool framePacing = true;
        int sampleCount = 1;

        // Whether the window carries a depth and a stencil, for a plugin that draws with depth straight into the window. The renderers of the engine need none.
        bool depthStencil = false;
        bool decorated = true;
        bool transparent = false;
        bool alwaysOnTop = false;
        bool showInTaskbar = true;
        bool focusable = true;
        platform::Window::Passthrough mousePassthrough = platform::Window::Passthrough::Off;
        bool keepScreenOn = false;

        // Whether a link that opens the app while it runs brings its window forward on Windows and Linux, restored when it was minimized, where the system lets an app come forward. Every other platform brings the app forward itself.
        bool raiseOnLink = true;
        std::optional<platform::WindowPlacement> position{};
        platform::Window::StatusBar statusBar = platform::Window::StatusBar::Hidden;
        std::optional<math::Color> statusBarColor{};

        // Whether the navigation bar of Android shows, as `platform::Window::setNavigationBarVisible` describes.
        bool navigationBar = false;
        platform::Window::SystemGestures systemGestures = platform::Window::SystemGestures::System;

        // Whether the app updates and draws in every frame or only in the frames that something changed in, as `core::Engine::setRedraw` describes.
        platform::Window::Redraw redraw = platform::Window::Redraw::Always;

        // The range of light that the GPU device of the window shows, which the player hands the device as it starts it.
        platform::Window::DynamicRange dynamicRange = platform::Window::DynamicRange::Standard;

        // The colors that the GPU device of the window shows, which the player hands the device as it starts it.
        platform::Window::ColorSpace colorSpace = platform::Window::ColorSpace::Srgb;

        // Whether the app shows outputs on the external displays of an iPhone or an iPad of iOS 27 and later, whose scene UIKit connects only for an app that registers the scene accessory of external displays, while such a display mirrors the app without it. Every other platform connects external displays on its own.
        bool externalDisplays = false;

        // The graphics APIs the window tries first, in order, before the other APIs of the build in the order of the platform, which an empty list leaves as it is.
        std::vector<gpu::Api> graphicsApis{};

        // The adapter that the app draws with, the most powerful GPU by default.
        gpu::DeviceOptions::Adapter adapter = gpu::DeviceOptions::Adapter::HighPerformance;
    };

    // The launch screen that every platform shows while the app starts, with a logo relative to the content folder, or the Haylen logo when it is empty, over a background color that defaults to the clear color, and another one while the system uses dark colors. It stays until the app drew its first complete frame, which `Engine::isFrameComplete` tells, and at least the duration in seconds since the launch, and fades out into the app over the fade-out in seconds. The backends of the tooling turn it into the launch storyboard on Apple platforms, the splash screen on Android and the loading page on the web.
    struct Splash {
        std::string logo;
        math::Color background = math::Color::black();
        std::optional<math::Color> darkBackground;
        float duration = 0.0F;
        float fadeOut = 0.25F;
    };

    // How the app reacts when it leaves the foreground. Halting stops updates, so timers, tweens, physics and scenes stand still, while the event loop keeps delivering network replies. An app in the background also stops rendering. The halt names the first app state that halts the app, and every state after it halts it too, so an app that halts while it is inactive also halts in the background.
    struct Lifecycle {
        enum class Halt { Never, Background, Inactive };

        Halt halt = Halt::Background;
        bool muteOnFocusLoss = false;
    };

    // Whether the mouse acts as a finger, so an app made for touch screens runs with a mouse, and whether a finger acts as the mouse, so an app that reads the mouse runs on a touch screen. Both change at run time through `input::PointerEmulation`. The scroll speed multiplies every scroll of the wheels and the trackpads, and changes at run time through `input::Input`. The return hold turns each gesture of `platform::ReturnHoldGestures` on or off for the app when another app launches it, whatever the launcher picked, and a gesture without a value follows the launcher.
    struct Input {
        struct ReturnHold {
            std::optional<bool> escape;
            std::optional<bool> playPause;
            std::optional<bool> gamepad;
            std::optional<bool> fingers;
            std::optional<bool> back;
        };

        bool mouseAsTouch = false;
        bool touchAsMouse = false;
        bool touchResampling = true;
        float scrollSpeed = 1.0F;
        ReturnHold returnHold{};
    };

    // Whether a platform whose screen reader reaches no window of an output, such as iOS and iPadOS, reads the GUIs on each output in the window of the app, which changes at run time through `platform::Accessibility`.
    struct Accessibility {
        bool outputMirror = true;
    };

    // The debug statistics and the debug drawings the app starts with, whether counted objects publish `objectCreated` and `objectDestroyed`, whether the developer console works outside development, the safe area to simulate instead of the one of the device and whether the safe area shows over the app.
    struct Debug {
        debug::StatsDisplay::Mode stats = debug::StatsDisplay::Mode::Off;
        std::vector<std::string> statsItems = debug::StatsDisplay::getDefaultItems();
        std::vector<std::string> drawings;
        bool objectEvents = false;
        bool console = false;
        std::optional<platform::SafeAreaSimulation> safeArea;
        std::optional<platform::FoldSimulation> fold;
        bool showSafeArea = false;
        bool xrSimulator = true;
    };

    // What the engine reads of the `xr` object, whose `modes` only the tooling reads: whether the app reaches the XR runtime of the system through OpenXR on Windows, Linux and Android, and the extensions of OpenXR that the instance enables besides those of the engine where the runtime offers them, such as one that a plugin reaches through the handles of the session.
    struct Xr {
        bool openXr = false;
        std::vector<std::string> openXrExtensions;
    };

    // How the content of a protected release reaches the device, from the `content` object: the server of its updates and downloads, and the files that need not be on the device before the app starts.
    struct Content {
        // The publication tree that serves the updates of the content and the files that download, with its address ending in a slash and the update channel. While updates are off, the server still serves the files that download.
        struct Updates {
            std::string baseUrl;
            std::string channel = "stable";
            bool enabled = true;
        };

        // The files under `content` whose path matches the pattern, relative to `content`, take the delivery, and with a pack name they go into shards of that pack, which a store delivers on its own, such as the content of a downloadable expansion. A rule may name a preload group instead of a pattern, which `expandGroups` replaces with a rule for each entry of the group in the manifest that `groups` names.
        struct Rule {
            std::string match;
            content::Delivery mode = content::Delivery::Required;
            std::string pack;
            std::string group;
        };

        std::optional<Updates> updates;
        std::vector<Rule> delivery;

        // The group manifest of the rules that name groups, by its path relative to `content`, such as `groups.json`, which the asset manager loads with `assets.defineGroups` too.
        std::string groups;

        // The delivery of an asset by its path relative to `content`: the mode of the first rule that matches it, or required.
        [[nodiscard]] content::Delivery getDelivery(std::string_view path) const noexcept;

        // The pack of an asset by its path relative to `content`: the pack of the first rule that matches it, empty for the content that is no pack of its own.
        [[nodiscard]] std::string_view getPack(std::string_view path) const noexcept;

        // Whether a rule names a preload group that `expandGroups` has not replaced yet, so the deliveries and packs of the rules need the group manifest first.
        [[nodiscard]] bool hasGroupRules() const noexcept;

        // Replaces every rule that names a preload group with a rule for each entry of the group in the group manifest of the package, the path of a file or every file under a folder. The group manifest is content, which a release may not hold on the device yet, so the content manager brings it before it calls this. Throws `std::invalid_argument` for a manifest that the package lacks, a group that it does not define or an entry outside the `content` folder.
        void expandGroups(const io::Package& package);
    };

    // The texts the app ships, from the `localization` object: the folder under `content` whose JSON files load as languages before any script runs, the fallback language among them, and the language the app starts in. Without a language the app follows the languages of the system. The languages are in their canonical form, such as `pt-BR`.
    struct Localization {
        std::string folder;
        std::string fallback;
        std::string language;
    };

    // The name of an app whose `haylen.json` gives none, an empty one or null, which the tooling gives its projects too.
    static constexpr std::string_view kDefaultName = "Haylen App";

    // The value of `audio.channels` that lets the mix follow the layout of the output.
    static constexpr std::string_view kAutoChannels = "auto";

    std::string name{kDefaultName};
    // The identifier of the app, which `fromPackage` gives every package. A configuration that no package gave, such as the one of the screen of an app that did not load, has none and keeps no files.
    std::string identifier;
    std::string version = "1.0.0";

    // The build number of the app, a whole number that grows with every upload to a store, while `version` is the version that people see. It is the bundle version of Apple platforms, the version code of Android and the app build that protected releases and content updates match.
    std::uint32_t build = 1;

    std::string description{kDefaultName};
    std::string company{kDefaultName};
    std::string copyright = std::string("Copyright \xC2\xA9 ").append(kDefaultName);
    std::string website;
    Window window{};
    math::Vec2 designSize{1920.0F, 1080.0F};
    viewport::ScalingPolicy scaling = viewport::ScalingPolicy::Expand;
    platform::Orientation orientation = platform::Orientation::Landscape;
    double fixedRate = 60.0;
    double maxFrameTime = 0.25;
    std::uint32_t maxFixedSteps = FrameClock::kDefaultMaxFixedSteps;
    math::Color clearColor = math::Color::black();
    Splash splash{};
    Lifecycle lifecycle{};

    // How the app shares sound with the system and other apps, from the `audio` object with `session` and `mixWithOthers`, and how its output plays, with `latency` and `limiter`.
    audio::Session::Request audioSession{.category = audio::Session::Category::Ambient, .mixWithOthers = false, .record = false, .voice = false, .yield = audio::Session::Yield::None};
    audio::OutputSettings audioOutput{};

    Input input{};

    // How large the interface draws, from the `ui` object with `scaleMode` and `scale`.
    ui::Scaling uiScaling{};

    Accessibility accessibility{};
    Debug debug{};
    Xr xr{};
    Content content{};
    Localization localization{};

    // The native libraries the app ships by name, which the backend of each target builds and places in the app. The engine keeps the section as `haylen.json` wrote it.
    Json native = Json::object();

    // A plugin that the app uses: where the tooling takes it from, an empty `path`, `git` and `archive` meaning the folder `plugins/<id>` of the app, and the values of its parameters and its settings as `haylen.json` wrote them, where null settings are those that the app left out. The package always holds the plugin at `plugins/<id>`, with its `plugin.json` and its Lua modules, wherever it comes from.
    struct Plugin {
        std::string path;
        std::string git;
        std::string ref;
        std::string archive;
        Json parameters = Json::object();
        Json settings = nullptr;

        friend bool operator==(const Plugin&, const Plugin&) = default;
    };

    // The plugins the app uses by id.
    std::map<std::string, Plugin> plugins;

    // The plugins of the engine that are off by default and that the app adds, such as `haylen.gltf.draco`, the ones that it removes, such as `haylen.physics3d`, and the plugin that it chooses for each service that several plugins provide, which the engine applies to the plugin set of the app before any plugin starts and before any Lua runs. The generated project of an app links no optional built-in plugin that the app removes, and one that is off by default only for an app that adds it.
    struct EnginePlugins {
        std::vector<std::string> add{};
        std::vector<std::string> remove{};
        std::map<std::string, std::string, std::less<>> choose{};

        friend bool operator==(const EnginePlugins&, const EnginePlugins&) = default;
    };

    // The `engine` section of `haylen.json`.
    EnginePlugins engine;

    // The sections of `haylen.json` that the plugins of the engine read, or the plugins that take their places, such as the `lua` section of the Lua layer and the `physics3d` section of the 3D physics plugin, by name and as `haylen.json` wrote them.
    std::map<std::string, Json, std::less<>> sections;

    // Reads every present field and validates it, keeping the sections that the plugins of the plugin set read, which `PluginSet::getConfigSections` names, in `sections`. Throws `std::invalid_argument` with the offending field on bad values and on a key that neither the engine nor a plugin of the set reads.
    [[nodiscard]] static AppConfig fromJson(const Json& document, std::span<const std::string_view> pluginSections = {});

    // Reads like `fromJson` for a reader of the manifest of an app that runs none of its plugins, such as the content tool or an app that shows another app, which reads the identity of the app and a section that it knows, keeping every key that the engine does not read in `sections` as `haylen.json` wrote it, since the schema of the tooling checks them when the app builds and the plugins that read them check them when the app runs.
    [[nodiscard]] static AppConfig fromJsonKeepingSections(const Json& document);

    // Reads `haylen.json` of the package like `fromJson` and also checks that the package holds `plugins/<id>/plugin.json` for every plugin the app lists, which a folder that the player runs directly lacks for a plugin that `haylen.json` references elsewhere. A package whose `haylen.json` names no identifier takes the one of its location, which the tooling generates for the same folder too, and a package without a location, such as a damaged bundle of an app, throws. It reads no content, so the rules that name preload groups stay until `Content::expandGroups`.
    [[nodiscard]] static AppConfig fromPackage(const io::Package& package, std::span<const std::string_view> pluginSections = {});

    // Reads `haylen.json` of the package like `fromPackage`, keeping its sections as `fromJsonKeepingSections` does.
    [[nodiscard]] static AppConfig fromPackageKeepingSections(const io::Package& package);

    // Reads only the plugins that `haylen.json` of the package lists, as `fromPackage` checks them, for a runtime that loads their native parts before it creates the application.
    [[nodiscard]] static std::map<std::string, Plugin> readPlugins(const io::Package& package);

    // Reads only the `engine` section of `haylen.json` of the package, as `fromPackage` checks them, which the plugin set of the app follows before the plugins read their sections.
    [[nodiscard]] static EnginePlugins readEnginePlugins(const io::Package& package);

    // Reads the `kind` of the `haylen.json` of a package before any plugin starts, `lua` for a package that names none, so the player makes the application of that kind. Throws `std::invalid_argument` for a kind that is no name of lowercase letters and digits that starts with a letter.
    [[nodiscard]] static std::string readKind(const io::Package& package);
    [[nodiscard]] Json toJson() const;

    // The largest build number, the largest version code that Google Play takes.
    static constexpr std::uint32_t kMaxBuild = 2'100'000'000;

  private:
    // Whether a reader keeps only the sections that the plugins of the set read, or every key that the engine does not read.
    enum class Sections : std::uint8_t {
        Named,
        Every,
    };

    static const std::array<std::string_view, 36> kKeys;

    // Reads a key that holds a number above 0, or a whole number of at least 1, into the target, which keeps its value without the key.
    template <typename Value> static void readPositive(const JsonReader& section, std::string_view key, Value& target);

    // Reads a key that holds a number of at least 0 into the target, which keeps its value without the key.
    // The value of a key that the app may leave to the engine, or nothing for a key that is missing or `null`.
    [[nodiscard]] static std::optional<JsonReader> findChosen(const JsonReader& section, std::string_view key);
    static void readNonNegative(const JsonReader& section, std::string_view key, float& target);

    // Reads a list of texts that are not empty, each of which needs what the sentence says.
    [[nodiscard]] static std::vector<std::string> readNames(const JsonReader& list, std::string_view needs);
    [[nodiscard]] static std::string readName(const JsonReader& file);
    [[nodiscard]] static std::uint32_t readBuild(const JsonReader& file);
    static void readIdentity(const JsonReader& file, AppConfig& config);
    [[nodiscard]] static bool isVersion(std::string_view text);
    [[nodiscard]] static AppConfig read(const Json& document, std::span<const std::string_view> pluginSections, Sections sections);
    [[nodiscard]] static Json readDocument(const io::Package& package);
    [[nodiscard]] static AppConfig readPackage(const io::Package& package, std::span<const std::string_view> pluginSections, Sections sections);
    static void readKeys(const JsonReader& file, std::span<const std::string_view> pluginSections, Sections sections, AppConfig& config);
    static void readPlugins(const JsonReader& section, AppConfig& config);
    [[nodiscard]] static EnginePlugins readEngine(const JsonReader& section);

    // Reads the list `key` of the section `engine`, whose plugins it names once each.
    [[nodiscard]] static std::vector<std::string> readEngineList(const JsonReader& section, std::string_view key, std::string_view example);
    static void requirePluginManifests(const io::Package& package, const AppConfig& config);
    [[nodiscard]] static Plugin readPlugin(const JsonReader& entry, const std::string& id);
    static void readPluginText(const JsonReader& entry, std::string_view key, std::string& target);
    static void requireToolingSections(const JsonReader& file);
    [[nodiscard]] static std::string readKind(const JsonReader& kind);
    [[nodiscard]] static std::vector<gpu::Api> readGraphicsApis(const JsonReader& list);
    [[nodiscard]] static bool isContentPattern(std::string_view pattern) noexcept;
    static void readWindow(const JsonReader& section, AppConfig& config);
    static void readDesign(const JsonReader& section, AppConfig& config);
    static void readFrames(const JsonReader& file, AppConfig& config);
    static void readSplash(const JsonReader& section, AppConfig& config);
    static void readLifecycle(const JsonReader& section, AppConfig& config);
    static void readAudio(const JsonReader& section, AppConfig& config);

    // Reads `audio.channels`, a channel layout or `auto`, which leaves the layout to the output.
    static void readChannels(const JsonReader& section, AppConfig& config);
    static void readInput(const JsonReader& section, AppConfig& config);
    static void readReturnHold(const JsonReader& section, AppConfig& config);
    static void readChoice(const JsonReader& section, std::string_view key, std::optional<bool>& target);
    [[nodiscard]] Json getReturnHoldJson() const;
    static void readUi(const JsonReader& section, AppConfig& config);
    static void readAccessibility(const JsonReader& section, AppConfig& config);
    static void readDebug(const JsonReader& section, AppConfig& config);
    static void readXr(const JsonReader& section, AppConfig& config);
    [[nodiscard]] static Content::Updates readUpdates(const JsonReader& section);
    [[nodiscard]] static Content::Rule readDeliveryRule(const JsonReader& section, std::string_view groups);
    static void readContent(const JsonReader& section, AppConfig& config);
    [[nodiscard]] static std::string readLanguageTag(const JsonReader& section, std::string_view key);
    static void readLocalization(const JsonReader& section, AppConfig& config);
    [[nodiscard]] static bool isServerAddress(std::string_view url) noexcept;
};

template <> struct EnumNames<haylen::core::AppConfig::Lifecycle::Halt> : EnumTable<haylen::core::AppConfig::Lifecycle::Halt> {
    static constexpr std::array<Entry, 3> kNames{{{"never", Value::Never}, {"background", Value::Background}, {"inactive", Value::Inactive}}};
};

template <> struct EnumNames<haylen::core::AppConfig::Category> : EnumTable<haylen::core::AppConfig::Category> {
    static constexpr std::array<Entry, 10> kNames{{{"game", Value::Game}, {"entertainment", Value::Entertainment}, {"education", Value::Education}, {"productivity", Value::Productivity}, {"utility", Value::Utility}, {"graphics", Value::Graphics}, {"music", Value::Music}, {"video", Value::Video}, {"social", Value::Social}, {"developer", Value::Developer}}};
};

} // namespace haylen::core
