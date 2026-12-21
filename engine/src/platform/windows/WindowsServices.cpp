#include "platform/windows/WindowsServices.hpp"

#include <windows.h>

#include <knownfolders.h>
#include <shlobj.h>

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
#include "platform/VideoDecodersService.hpp"
#include "platform/sdl/Clipboard.hpp"
#include "platform/sdl/Runtime.hpp"
#include "platform/sdl/WindowService.hpp"
#include "platform/windows/WindowsAccessibility.hpp"
#include "platform/windows/WindowsAccessibilitySettings.hpp"
#include "platform/windows/WindowsBattery.hpp"
#include "platform/windows/WindowsDesktop.hpp"
#include "platform/windows/WindowsFonts.hpp"
#include "platform/windows/WindowsLanguages.hpp"
#include "platform/windows/WindowsLinks.hpp"
#include "platform/windows/WindowsMemory.hpp"
#include "platform/windows/WindowsMessages.hpp"
#include "platform/windows/WindowsNetwork.hpp"
#include "platform/windows/WindowsPowerSaving.hpp"
#include "platform/windows/WindowsSystem.hpp"
#include "platform/windows/WindowsTheme.hpp"
#include "platform/windows/WindowsTimeZone.hpp"
#include "platform/windows/WindowsVideoDecoder.hpp"

namespace haylen::platform {

void WindowsServices::provide(RuntimePlugin& runtime) {
    CrashReportsService::install(runtime);
    // clang-format off
    const auto system = std::make_shared<SystemService>("windows", &WindowsSystem::getInfo, [] { return true; }, [] { return true; });
    // clang-format on
    const auto userData = std::make_shared<UserDataService>(&WindowsServices::getUserDataDirectory, nullptr, nullptr);
    const auto displays = std::make_shared<SystemDisplaysService>(&WindowsDesktop::getDisplays, &WindowsDesktop::getWindowDisplayId, &WindowsDesktop::getFrame);
    const auto window = std::make_shared<sdl::WindowService>(sdl::WindowService::Parts{.applyStyle = &WindowsDesktop::setStyle});
    runtime.addCapability(window);
    const auto accessibility = std::make_shared<WindowsAccessibility>();
    const auto windowsDesktop = std::make_shared<WindowsDesktop>(accessibility);
    // clang-format off
    const auto desktop = std::make_shared<DesktopService>(DesktopService::Functions{
        .style = [window](const WindowStyle& value) { window->setStyle(value); },
        .background = &WindowsServices::setWindowBackground,
        .frame = &WindowsDesktop::setFrame,
        .passthrough = [windowsDesktop](Window::Passthrough mode, std::span<const math::Polygon2D::Outline> regions) { windowsDesktop->setPassthrough(mode, regions); },
        .drag = &WindowsDesktop::startDrag,
        .watch = [windowsDesktop] { windowsDesktop->watch(); },
        .update = [windowsDesktop] { windowsDesktop->update(); },
        .nativeWindow = &WindowsServices::getNativeWindow});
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
    runtime.provide(port::Provision::of(desktop));
    runtime.provide(port::Provision::of(userData));
    runtime.provide(port::Provision::of(displays));
    runtime.provide(port::Provision::of(std::make_shared<VideoDecodersService>(&WindowsServices::openVideo)));
    // clang-format off
    runtime.provide(port::Provision::of(std::make_shared<AccessibilityService>(
        [accessibility] { return accessibility->isWanted(); },
        [accessibility](const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) { accessibility->update(elements, changes); },
        [accessibility](std::string_view text, bool interrupt) { accessibility->announce(text, interrupt); },
        AccessibilityService::LiveRegions::Platform)));
    // clang-format on
    runtime.provide(port::Provision::of(std::make_shared<SystemFontsService>(&WindowsFonts::find, &SystemFontReader::read)));
    runtime.provide(port::Provision::of(std::make_shared<WindowsLinks>()));

    const auto messages = std::make_shared<WindowsMessages>();
    runtime.addObserver(std::make_unique<WindowsLanguages>(messages));
    runtime.addObserver(std::make_unique<WindowsTimeZone>(messages));
    runtime.addObserver(std::make_unique<WindowsBattery>(messages));
    runtime.addObserver(std::make_unique<WindowsPowerSaving>(messages));
    runtime.addObserver(std::make_unique<WindowsTheme>(messages));
    runtime.addObserver(std::make_unique<WindowsAccessibilitySettings>(messages));
    runtime.addObserver(std::make_unique<WindowsNetwork>());
    runtime.addObserver(std::make_unique<WindowsMemory>());
}

std::shared_ptr<io::Package> WindowsServices::openBundledPackage() {
    std::wstring executable(MAX_PATH, L'\0');
    for (;;) {
        const DWORD length = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
        if (length < executable.size()) {
            executable.resize(length);
            break;
        }

        executable.resize(executable.size() * 2);
    }

    const std::filesystem::path directory = std::filesystem::path(executable).parent_path();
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

std::filesystem::path WindowsServices::getUserDataDirectory(std::string_view identifier) {
    PWSTR folder = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &folder))) {
        CoTaskMemFree(folder);
        throw std::runtime_error("The application data folder could not be found.");
    }

    std::filesystem::path path(folder);
    CoTaskMemFree(folder);
    return path / std::string(identifier);
}

// Downloaded content is large and comes back with a download, so it stays on the machine instead of roaming with the profile.
std::filesystem::path WindowsServices::getContentStoreDirectory(std::string_view identifier) {
    PWSTR folder = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &folder))) {
        CoTaskMemFree(folder);
        throw std::runtime_error("The local application data folder could not be found.");
    }

    std::filesystem::path path(folder);
    CoTaskMemFree(folder);
    return path / std::string(identifier) / "Content";
}

// Windows shows the frames that the app drew, so the window needs no color of its own.
void WindowsServices::setWindowBackground(const math::Color&) {}

std::unique_ptr<NativeVideoDecoder> WindowsServices::openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path) {
    return std::make_unique<WindowsVideoDecoder>(std::move(file), path);
}

HaylenNativeWindow WindowsServices::getNativeWindow() {
    return {.handle = NativeWindow::getHandle(), .display = nullptr};
}

} // namespace haylen::platform
