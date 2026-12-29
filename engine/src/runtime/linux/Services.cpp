#include "runtime/linux/Services.hpp"

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "content/FolderStoreFiles.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/content/Bootstrap.hpp"
#include "haylen/content/BundledPackage.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#include "io/CompositePackage.hpp"
#include "platform/ClipboardService.hpp"
#include "platform/DesktopService.hpp"
#include "platform/GamepadsService.hpp"
#include "platform/MainThreadService.hpp"
#include "platform/NativeHandlesService.hpp"
#include "platform/OutputsService.hpp"
#include "platform/SystemDisplaysService.hpp"
#include "platform/SystemService.hpp"
#include "platform/SystemVideoDecodersService.hpp"
#include "platform/TextInputService.hpp"
#include "runtime/AccessibilityService.hpp"
#include "runtime/CrashReportsService.hpp"
#include "runtime/NativeViewMakersService.hpp"
#include "runtime/PluginViews.hpp"
#include "runtime/Process.hpp"
#include "runtime/SharedContainerService.hpp"
#include "runtime/SystemFontReader.hpp"
#include "runtime/SystemFontsService.hpp"
#include "runtime/UserDataService.hpp"
#include "runtime/cldr/Formatter.hpp"
#include "runtime/linux/Accessibility.hpp"
#include "runtime/linux/AccessibilitySettings.hpp"
#include "runtime/linux/AudioPorts.hpp"
#include "runtime/linux/AudioRoute.hpp"
#include "runtime/linux/Battery.hpp"
#include "runtime/linux/Fonts.hpp"
#include "runtime/linux/Glib.hpp"
#include "runtime/linux/Gstreamer.hpp"
#include "runtime/linux/Languages.hpp"
#include "runtime/linux/Links.hpp"
#include "runtime/linux/Memory.hpp"
#include "runtime/linux/Network.hpp"
#include "runtime/linux/PowerSaving.hpp"
#include "runtime/linux/System.hpp"
#include "runtime/linux/Theme.hpp"
#include "runtime/linux/TimeZone.hpp"
#include "runtime/linux/VideoDecoder.hpp"
#include "runtime/linux/X11ChildWindows.hpp"
#include "runtime/openxr/Runtime.hpp"
#include "runtime/sdl/Clipboard.hpp"
#include "runtime/sdl/Runtime.hpp"
#include "runtime/sdl/WindowService.hpp"
#include "runtime/sdl/linux/Desktop.hpp"
#include "runtime/sdl/linux/Displays.hpp"

namespace haylen::platform::linux {

void Services::provide(RuntimePlugin& runtime, const std::shared_ptr<Accessibility>& accessibility, const std::shared_ptr<platform::sdl::linux::Desktop>& desktop) {
    CrashReportsService::install(runtime);
    const auto glib = std::make_shared<Glib>();
    runtime.addCapability(glib);
    // clang-format off
    const auto system = std::make_shared<SystemService>("linux", &System::getInfo, [] { return true; }, [] { return true; }, [] { return false; });
    // clang-format on
    const auto userData = std::make_shared<UserDataService>(UserDataService::Functions{.directory = &Services::getUserDataDirectory, .cacheDirectory = &Services::getCacheDirectory});
    const auto displays = std::make_shared<SystemDisplaysService>(&platform::sdl::linux::Displays::read, &platform::sdl::linux::Displays::getWindowDisplayId, &platform::sdl::linux::Desktop::getFrame);
    // clang-format off
    const auto window = std::make_shared<sdl::WindowService>(sdl::WindowService::Parts{.applyStyle = [desktop](const WindowStyle& value) { desktop->applyStyle(value); }});
    runtime.addCapability(window);
    const auto desktopService = std::make_shared<DesktopService>(DesktopService::Functions{
        .style = [window](const WindowStyle& value) {
            platform::sdl::linux::Desktop::checkStyle(value);
            window->setStyle(value);
        },
        .background = &platform::sdl::linux::Desktop::setBackground,
        .frame = [desktop](const math::Rect2D& value) { desktop->setFrame(value); },
        .passthrough = [desktop](Window::Passthrough mode, std::span<const math::Polygon2D::Outline> regions) { desktop->setPassthrough(mode, regions); },
        .drag = [desktop] { desktop->startDrag(); },
        .limits = &platform::sdl::linux::Desktop::getLimits,
        .watch = [desktop] { desktop->watch(); },
        .update = [desktop, glib] {
            desktop->update();
            glib->iterate();
        }});
    // clang-format on
    const auto clipboard = std::make_shared<ClipboardService>(ClipboardService::Functions{.write = &sdl::Clipboard::write, .text = &sdl::Clipboard::getText, .read = &sdl::Clipboard::read});
    const auto gamepads = std::make_shared<GamepadsService>(GamepadsService::Functions{.poll = &sdl::Runtime::pollGamepads, .motion = &sdl::Runtime::setGamepadMotion, .rumble = &sdl::Runtime::rumbleGamepad});
    const auto textInput = std::make_shared<TextInputService>(&sdl::Runtime::getPlayingTextInput);
    const auto outputs = std::make_shared<OutputsService>(OutputsService::Functions{.open = &sdl::Runtime::openOutput, .close = &sdl::Runtime::closeOutput, .report = &sdl::Runtime::getOutputReport});
    runtime.provide(port::Provision::of(window));
    runtime.provide(port::Provision::of(clipboard));
    runtime.provide(port::Provision::of(gamepads));
    runtime.provide(port::Provision::of(textInput));
    runtime.provide(port::Provision::of(outputs));
    runtime.provide(port::Provision::of(system));
    runtime.provide(port::Provision::of(desktopService));
    runtime.provide(port::Provision::of(std::make_shared<NativeHandlesService>(&sdl::Runtime::getNativeHandles)));
    // clang-format off
    const auto mainThread = std::make_shared<MainThreadService>(MainThreadService::Functions{
        .lifetimes = []() -> core::LifetimesService& { return Process::getCurrent().getKernel().getLifetimes(); },
        .dispatch = &sdl::Runtime::postToMain,
        .post = &sdl::Runtime::postToMain,
        .frameOnMain = true});
    // clang-format on
    runtime.provide(port::Provision::of(mainThread));
    runtime.provide(port::Provision::of(userData));
    runtime.provide(port::Provision::of(std::make_shared<SharedContainerService>(&Services::getAppGroupFolder)));
    runtime.provide(port::Provision::of(displays));
    // clang-format off
    runtime.provide(port::Provision::of(std::make_shared<AccessibilityService>(
        [accessibility] { return accessibility->isWanted(); },
        [accessibility](const std::shared_ptr<const AccessibilityElements>& source, const AccessibilityElements::Changes& changes) { accessibility->update(source, changes); },
        [accessibility](std::string_view text, bool interrupt) { accessibility->announce(text, interrupt); },
        AccessibilityService::LiveRegions::Said,
        AccessibilityService::OutputTrees{
            .wanted = [accessibility](std::uint32_t output) { return accessibility->isOutputWanted(output); },
            .show = [accessibility](std::uint32_t output, const std::shared_ptr<const AccessibilityElements>& source, const AccessibilityElements::Changes& changes) { accessibility->updateOutput(output, source, changes); }})));
    // clang-format on
    const auto fonts = std::make_shared<Fonts>();
    runtime.provide(port::Provision::of(std::make_shared<SystemFontsService>([fonts](char32_t codePoint) { return fonts->find(codePoint); }, &SystemFontReader::read)));
    const auto links = std::make_shared<Links>();
    runtime.addCapability(links);
    runtime.provide(port::Provision::of(links));
    runtime.provide(port::Provision::of(std::make_shared<cldr::Formatter>()));
    const auto gstreamer = std::make_shared<Gstreamer>();
    // clang-format off
    runtime.provide(port::Provision::of(std::make_shared<SystemVideoDecodersService>([gstreamer](std::shared_ptr<io::PackageReader> file, std::string_view path) {
        return std::make_unique<VideoDecoder>(gstreamer, std::move(file), path);
    })));
    // clang-format on
    const auto audioRoute = std::make_shared<AudioRoute>();
    runtime.provide(port::Provision::of(audioRoute));
    openxr::Runtime::provide(runtime, {});

    const auto makers = std::make_shared<NativeViewMakersService>(runtime.getLifetimes());
    const auto children = std::make_shared<X11ChildWindows>();
    // clang-format off
    const auto pluginViews = std::make_shared<PluginViews>(makers, PluginViews::Children{
        .getMissing = &platform::sdl::linux::Desktop::getChildWindowsMissing,
        .getParent = [children](std::uint32_t output) { return children->getParent(output); },
        .adopt = [accessibility](std::uint64_t view, std::uint64_t, std::string_view accessible) {
            if (!accessible.empty()) {
                accessibility->addPlug(view, accessible);
            }
        },
        .place = [children](std::uint64_t child, std::uint32_t output, const NativeViewClient::Frame& frame, NativeViewsClient::Interaction interaction) { children->place(child, output, frame, interaction != NativeViewsClient::Interaction::None); },
        .forget = [children, accessibility](std::uint64_t view, std::uint64_t child) {
            accessibility->removePlug(view);
            children->forget(child);
        },
        .blur = [children](std::uint32_t output) { children->blur(output); },
        .commit = [children] { children->commit(); },
        .canOverlay = [] { return false; }});
    // clang-format on
    runtime.addCapability(children);
    runtime.addCapability(pluginViews);
    runtime.provide(port::Provision::of(makers));
    runtime.provide(port::Provision::of(pluginViews));
    runtime.addObserver(std::make_unique<Languages>());
    runtime.addObserver(std::make_unique<TimeZone>());
    runtime.addObserver(std::make_unique<Battery>());
    runtime.addObserver(std::make_unique<PowerSaving>());
    runtime.addObserver(std::make_unique<Theme>());
    runtime.addObserver(std::make_unique<AccessibilitySettings>());
    runtime.addObserver(std::make_unique<Network>());
    runtime.addObserver(std::make_unique<Memory>());
    runtime.addObserver(std::make_unique<AudioPorts>(audioRoute));
    // clang-format off
    runtime.setPhases({
        .launch = [accessibility] { accessibility->start(); },
        .end = [accessibility, fonts] {
            accessibility->stop();
            fonts->release();
        }});
    // clang-format on
}

std::shared_ptr<io::Package> Services::openBundledPackage() {
    const std::filesystem::path directory = std::filesystem::read_symlink("/proc/self/exe").parent_path();
    // A release build plays only the release next to it, while a development build may also ship its package as a zip.
    const content::Bootstrap* bootstrap = content::Bootstrap::find();
    if (bootstrap != nullptr || std::filesystem::is_directory(directory / "app")) {
        // The shards of the packs that a store installs on their own, such as the expansions of a desktop game, land in `packs` next to the release.
        std::shared_ptr<io::Package> files = io::Package::openDirectory(directory / "app");
        if (std::filesystem::is_directory(directory / "packs")) {
            files = std::make_shared<io::CompositePackage>("app", std::vector<std::shared_ptr<const io::Package>>{files, io::Package::openDirectory(directory / "packs")});
        }

        return content::BundledPackage::open(std::move(files), bootstrap, [](std::string_view identifier) { return std::make_unique<content::FolderStoreFiles>(getContentStoreDirectory(identifier)); });
    }

    return io::Package::open(directory / "app.zip");
}

// The data folder of the user, which the XDG Base Directory Specification names.
std::filesystem::path Services::getDataHome() {
    if (const char* data = std::getenv("XDG_DATA_HOME"); data != nullptr && *data != '\0') {
        return data;
    }

    const char* home = std::getenv("HOME");
    if (home == nullptr) {
        throw std::runtime_error("The home folder is unknown, so there is no place for user data.");
    }

    return std::filesystem::path(home) / ".local" / "share";
}

std::filesystem::path Services::getUserDataDirectory(std::string_view identifier) {
    return getDataHome() / std::string(identifier);
}

// Every app of the user that names a group finds its folder there.
std::filesystem::path Services::getAppGroupFolder(std::string_view group) {
    return getDataHome() / "app-groups" / std::string(group);
}

std::filesystem::path Services::getCacheDirectory(std::string_view identifier) {
    if (const char* cache = std::getenv("XDG_CACHE_HOME"); cache != nullptr && *cache != '\0') {
        return std::filesystem::path(cache) / std::string(identifier);
    }

    const char* home = std::getenv("HOME");
    if (home == nullptr) {
        throw std::runtime_error("The home folder is unknown, so there is no place for the caches of the app.");
    }

    return std::filesystem::path(home) / ".cache" / std::string(identifier);
}

// Downloaded content comes back with a download, so it lives among the caches of the user.
std::filesystem::path Services::getContentStoreDirectory(std::string_view identifier) {
    return getCacheDirectory(identifier) / "content";
}

} // namespace haylen::platform::linux
