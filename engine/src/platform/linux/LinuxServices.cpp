#include "platform/linux/LinuxServices.hpp"

#include <cstdlib>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "content/FolderStoreFiles.hpp"
#include "haylen/content/Bootstrap.hpp"
#include "haylen/content/BundledPackage.hpp"
#include "haylen/io/Package.hpp"
#include "io/CompositePackage.hpp"
#include "platform/AccessibilityService.hpp"
#include "platform/ClipboardService.hpp"
#include "platform/CrashReportsService.hpp"
#include "platform/DesktopService.hpp"
#include "platform/GamepadsService.hpp"
#include "platform/NativeWindow.hpp"
#include "platform/OutputsService.hpp"
#include "platform/SystemDisplaysService.hpp"
#include "platform/SystemFontReader.hpp"
#include "platform/SystemFontsService.hpp"
#include "platform/SystemService.hpp"
#include "platform/TextInputService.hpp"
#include "platform/UserDataService.hpp"
#include "platform/linux/LinuxAccessibility.hpp"
#include "platform/linux/LinuxAccessibilitySettings.hpp"
#include "platform/linux/LinuxBattery.hpp"
#include "platform/linux/LinuxFonts.hpp"
#include "platform/linux/LinuxGlib.hpp"
#include "platform/linux/LinuxLanguages.hpp"
#include "platform/linux/LinuxLinks.hpp"
#include "platform/linux/LinuxMemory.hpp"
#include "platform/linux/LinuxNetwork.hpp"
#include "platform/linux/LinuxPowerSaving.hpp"
#include "platform/linux/LinuxSystem.hpp"
#include "platform/linux/LinuxTheme.hpp"
#include "platform/linux/LinuxTimeZone.hpp"
#include "platform/sdl/Clipboard.hpp"
#include "platform/sdl/Runtime.hpp"
#include "platform/sdl/WindowService.hpp"
#include "platform/sdl/linux/LinuxDesktop.hpp"
#include "platform/sdl/linux/LinuxDisplays.hpp"

namespace haylen::platform {

void LinuxServices::provide(RuntimePlugin& runtime, const std::shared_ptr<LinuxAccessibility>& accessibility, const std::shared_ptr<sdl::LinuxDesktop>& desktop) {
    CrashReportsService::install(runtime);
    const auto glib = std::make_shared<LinuxGlib>();
    runtime.addCapability(glib);
    // clang-format off
    const auto system = std::make_shared<SystemService>("linux", &LinuxSystem::getInfo, [] { return true; }, [] { return true; });
    // clang-format on
    const auto userData = std::make_shared<UserDataService>(&LinuxServices::getUserDataDirectory, nullptr, nullptr);
    const auto displays = std::make_shared<SystemDisplaysService>(&sdl::LinuxDisplays::read, &sdl::LinuxDisplays::getWindowDisplayId, &sdl::LinuxDesktop::getFrame);
    // clang-format off
    const auto window = std::make_shared<sdl::WindowService>(sdl::WindowService::Parts{.applyStyle = [desktop](const WindowStyle& value) { desktop->applyStyle(value); }});
    runtime.addCapability(window);
    const auto desktopService = std::make_shared<DesktopService>(DesktopService::Functions{
        .style = [window](const WindowStyle& value) {
            sdl::LinuxDesktop::checkStyle(value);
            window->setStyle(value);
        },
        .background = &sdl::LinuxDesktop::setBackground,
        .frame = [desktop](const math::Rect2D& value) { desktop->setFrame(value); },
        .passthrough = [desktop](Window::Passthrough mode, std::span<const math::Polygon2D::Outline> regions) { desktop->setPassthrough(mode, regions); },
        .drag = [desktop] { desktop->startDrag(); },
        .limits = &sdl::LinuxDesktop::getLimits,
        .watch = [desktop] { desktop->watch(); },
        .update = [desktop, glib] {
            desktop->update();
            glib->iterate();
        },
        .nativeWindow = &LinuxServices::getNativeWindow});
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
    runtime.provide(port::Provision::of(userData));
    runtime.provide(port::Provision::of(displays));
    // clang-format off
    runtime.provide(port::Provision::of(std::make_shared<AccessibilityService>(
        [accessibility] { return accessibility->isWanted(); },
        [accessibility](const std::shared_ptr<const AccessibilityElements>& source, const AccessibilityElements::Changes& changes) { accessibility->update(source, changes); },
        [accessibility](std::string_view text, bool interrupt) { accessibility->announce(text, interrupt); },
        AccessibilityService::LiveRegions::Said)));
    // clang-format on
    const auto fonts = std::make_shared<LinuxFonts>();
    runtime.provide(port::Provision::of(std::make_shared<SystemFontsService>([fonts](char32_t codePoint) { return fonts->find(codePoint); }, &SystemFontReader::read)));
    runtime.provide(port::Provision::of(std::make_shared<LinuxLinks>()));
    runtime.addObserver(std::make_unique<LinuxLanguages>());
    runtime.addObserver(std::make_unique<LinuxTimeZone>());
    runtime.addObserver(std::make_unique<LinuxBattery>());
    runtime.addObserver(std::make_unique<LinuxPowerSaving>());
    runtime.addObserver(std::make_unique<LinuxTheme>());
    runtime.addObserver(std::make_unique<LinuxAccessibilitySettings>());
    runtime.addObserver(std::make_unique<LinuxNetwork>());
    runtime.addObserver(std::make_unique<LinuxMemory>());
    runtime.setPhases({.launch = [accessibility] { accessibility->start(); }, .end = [fonts] { fonts->release(); }});
}

std::shared_ptr<io::Package> LinuxServices::openBundledPackage() {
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

std::filesystem::path LinuxServices::getUserDataDirectory(std::string_view identifier) {
    if (const char* data = std::getenv("XDG_DATA_HOME"); data != nullptr && *data != '\0') {
        return std::filesystem::path(data) / std::string(identifier);
    }

    const char* home = std::getenv("HOME");
    if (home == nullptr) {
        throw std::runtime_error("The home folder is unknown, so there is no place for user data.");
    }

    return std::filesystem::path(home) / ".local" / "share" / std::string(identifier);
}

// Downloaded content comes back with a download, so it lives among the caches of the user.
std::filesystem::path LinuxServices::getContentStoreDirectory(std::string_view identifier) {
    if (const char* cache = std::getenv("XDG_CACHE_HOME"); cache != nullptr && *cache != '\0') {
        return std::filesystem::path(cache) / std::string(identifier) / "content";
    }

    const char* home = std::getenv("HOME");
    if (home == nullptr) {
        throw std::runtime_error("The home folder is unknown, so there is no place for downloaded content.");
    }

    return std::filesystem::path(home) / ".cache" / std::string(identifier) / "content";
}

HaylenNativeWindow LinuxServices::getNativeWindow() {
    return {.handle = NativeWindow::getHandle(), .display = NativeWindow::getDisplay()};
}

} // namespace haylen::platform
