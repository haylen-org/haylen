#include "runtime/windows/Services.hpp"

#include <windows.h>

#include <knownfolders.h>
#include <shlobj.h>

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
#include "runtime/openxr/Runtime.hpp"
#include "runtime/sdl/Clipboard.hpp"
#include "runtime/sdl/Runtime.hpp"
#include "runtime/sdl/WindowService.hpp"
#include "runtime/sdl/windows/Messages.hpp"
#include "runtime/sdl/windows/SessionEnd.hpp"
#include "runtime/windows/Accessibility.hpp"
#include "runtime/windows/AccessibilitySettings.hpp"
#include "runtime/windows/AudioRoute.hpp"
#include "runtime/windows/Battery.hpp"
#include "runtime/windows/ChildWindows.hpp"
#include "runtime/windows/Desktop.hpp"
#include "runtime/windows/Fonts.hpp"
#include "runtime/windows/Formatter.hpp"
#include "runtime/windows/Languages.hpp"
#include "runtime/windows/Links.hpp"
#include "runtime/windows/MediaFoundation.hpp"
#include "runtime/windows/Memory.hpp"
#include "runtime/windows/Messages.hpp"
#include "runtime/windows/Network.hpp"
#include "runtime/windows/PowerSaving.hpp"
#include "runtime/windows/System.hpp"
#include "runtime/windows/Theme.hpp"
#include "runtime/windows/TimeZone.hpp"
#include "runtime/windows/VideoDecoder.hpp"

namespace haylen::platform::windows {

void Services::provide(RuntimePlugin& runtime) {
    CrashReportsService::install(runtime);
    // clang-format off
    const auto system = std::make_shared<SystemService>("windows", &System::getInfo, [] { return true; }, [] { return true; }, [] { return false; });
    // clang-format on
    const auto userData = std::make_shared<UserDataService>(UserDataService::Functions{.directory = &Services::getUserDataDirectory, .cacheDirectory = &Services::getCacheFolder});
    const auto window = std::make_shared<sdl::WindowService>(sdl::WindowService::Parts{.applyStyle = &Desktop::setStyle});
    runtime.addCapability(window);
    const auto accessibility = std::make_shared<Accessibility>();
    runtime.addCapability(accessibility);
    const auto windowsDesktop = std::make_shared<Desktop>(accessibility);
    const auto displays = std::make_shared<SystemDisplaysService>(&Desktop::getDisplays, &Desktop::getWindowDisplayId, [windowsDesktop] { return windowsDesktop->getFrame(); });
    // clang-format off
    const auto desktop = std::make_shared<DesktopService>(DesktopService::Functions{
        .style = [window](const WindowStyle& value) { window->setStyle(value); },
        .background = &Services::setWindowBackground,
        .frame = [windowsDesktop](const math::Rect2D& value) { windowsDesktop->setFrame(value); },
        .passthrough = [windowsDesktop](Window::Passthrough mode, std::span<const math::Polygon2D::Outline> regions) { windowsDesktop->setPassthrough(mode, regions); },
        .drag = &Desktop::startDrag,
        .watch = [windowsDesktop] { windowsDesktop->watch(); },
        .update = [windowsDesktop] { windowsDesktop->update(); }});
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
    runtime.provide(port::Provision::of(std::make_shared<NativeHandlesService>(&sdl::Runtime::getNativeHandles)));
    // clang-format off
    const auto mainThread = std::make_shared<MainThreadService>(MainThreadService::Functions{
        .lifetimes = []() -> core::LifetimesService& { return Process::getCurrent().getKernel().getLifetimes(); },
        .dispatch = &sdl::Runtime::postToMain,
        .post = &sdl::Runtime::postToMain,
        .frameOnMain = true});
    // clang-format on
    runtime.provide(port::Provision::of(mainThread));
    runtime.provide(port::Provision::of(std::make_shared<sdl::windows::Messages>(runtime.getLifetimes())));
    runtime.provide(port::Provision::of(userData));
    runtime.provide(port::Provision::of(std::make_shared<SharedContainerService>(&Services::getAppGroupFolder)));
    runtime.provide(port::Provision::of(displays));
    const auto mediaFoundation = std::make_shared<MediaFoundation>();
    // clang-format off
    runtime.provide(port::Provision::of(std::make_shared<SystemVideoDecodersService>([mediaFoundation](std::shared_ptr<io::PackageReader> file, std::string_view path) {
        return std::make_unique<VideoDecoder>(mediaFoundation, std::move(file), path);
    })));
    // clang-format on
    // clang-format off
    runtime.provide(port::Provision::of(std::make_shared<AccessibilityService>(
        [accessibility] { return accessibility->isWanted(); },
        [accessibility](const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) { accessibility->update(elements, changes); },
        [accessibility](std::string_view text, bool interrupt) { accessibility->announce(text, interrupt); },
        AccessibilityService::LiveRegions::Platform,
        AccessibilityService::OutputTrees{
            .wanted = [accessibility](std::uint32_t output) { return accessibility->isOutputWanted(output); },
            .show = [accessibility](std::uint32_t output, const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) { accessibility->updateOutput(output, elements, changes); }})));
    // clang-format on
    runtime.provide(port::Provision::of(std::make_shared<SystemFontsService>(&Fonts::find, &SystemFontReader::read)));
    runtime.provide(port::Provision::of(std::make_shared<Links>()));
    runtime.provide(port::Provision::of(std::make_shared<Formatter>()));
    runtime.provide(port::Provision::of(std::make_shared<AudioRoute>()));
    openxr::Runtime::provide(runtime, {});

    const auto makers = std::make_shared<NativeViewMakersService>(runtime.getLifetimes());
    const auto children = std::make_shared<ChildWindows>();
    // clang-format off
    const auto pluginViews = std::make_shared<PluginViews>(makers, PluginViews::Children{
        .getMissing = [] { return std::string_view(); },
        .getParent = [children](std::uint32_t output) { return children->getParent(output); },
        .adopt = [accessibility](std::uint64_t view, std::uint64_t window, std::string_view) { accessibility->addHostedWindow(view, reinterpret_cast<HWND>(window)); },
        .place = [children](std::uint64_t window, std::uint32_t output, const NativeViewClient::Frame& frame, NativeViewsClient::Interaction interaction) { children->place(window, output, frame, interaction); },
        .forget = [children, accessibility](std::uint64_t view, std::uint64_t window) {
            accessibility->removeHostedWindow(view);
            children->forget(window);
        },
        .blur = [children](std::uint32_t output) { children->blur(output); },
        .commit = [children] { children->commit(); },
        .canOverlay = [window] { return window->getApi() == gpu::Api::Direct3D11 || window->getApi() == gpu::Api::Direct3D12; },
        .openOverlay = [children](std::uint32_t output) { return children->openOverlay(output); }});
    // clang-format on
    runtime.addCapability(children);
    runtime.addCapability(pluginViews);
    runtime.provide(port::Provision::of(makers));
    runtime.provide(port::Provision::of(pluginViews));

    const auto messages = std::make_shared<Messages>();
    runtime.addObserver(std::make_unique<Languages>(messages));
    runtime.addObserver(std::make_unique<TimeZone>(messages));
    runtime.addObserver(std::make_unique<Battery>(messages));
    runtime.addObserver(std::make_unique<PowerSaving>(messages));
    runtime.addObserver(std::make_unique<Theme>(messages));
    runtime.addObserver(std::make_unique<AccessibilitySettings>(messages));
    runtime.addObserver(std::make_unique<Network>());
    runtime.addObserver(std::make_unique<Memory>());
    runtime.addCapability(std::make_shared<sdl::windows::SessionEnd>(messages));
}

std::shared_ptr<io::Package> Services::openBundledPackage() {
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
        std::shared_ptr<io::Package> files = io::Package::openFolder(directory / "app");
        if (std::filesystem::is_directory(directory / "packs")) {
            files = std::make_shared<io::CompositePackage>("app", std::vector<std::shared_ptr<const io::Package>>{files, io::Package::openFolder(directory / "packs")});
        }

        return content::BundledPackage::open(std::move(files), bootstrap, [](std::string_view identifier) { return std::make_unique<content::FolderStoreFiles>(getContentStoreDirectory(identifier)); });
    }

    return io::Package::open(directory / "app.zip");
}

std::filesystem::path Services::getUserDataDirectory(std::string_view identifier) {
    PWSTR folder = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &folder))) {
        CoTaskMemFree(folder);
        throw std::runtime_error("The application data folder could not be found.");
    }

    std::filesystem::path path(folder);
    CoTaskMemFree(folder);
    return path / std::string(identifier);
}

// The folder of the data that stays on the machine instead of roaming with the profile.
std::filesystem::path Services::getLocalData() {
    PWSTR folder = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &folder))) {
        CoTaskMemFree(folder);
        throw std::runtime_error("The local application data folder could not be found.");
    }

    std::filesystem::path path(folder);
    CoTaskMemFree(folder);
    return path;
}

std::filesystem::path Services::getCacheFolder(std::string_view identifier) {
    return getLocalData() / std::string(identifier) / "Cache";
}

// Every app of the user that names a group finds its folder there.
std::filesystem::path Services::getAppGroupFolder(std::string_view group) {
    return getLocalData() / "AppGroups" / std::string(group);
}

// Downloaded content is large and comes back with a download, so it stays on the machine too.
std::filesystem::path Services::getContentStoreDirectory(std::string_view identifier) {
    return getLocalData() / std::string(identifier) / "Content";
}

// Windows shows the frames that the app drew, so the window needs no color of its own.
void Services::setWindowBackground(const math::Color&) {}

} // namespace haylen::platform::windows
