// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `fb1123669aa17a9c34d80b86f556852d6681fe991fbef6bd7c9331f694b9bc6a`.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.NativeHandles`, which calls the table of its provider. The window and the views of the app as the system of each platform knows them, with the thread that each one belongs to, so the engine part of a plugin reaches the native window, such as to open a child dialog, a tray icon or a menu of the Dock. A handle belongs to the main thread of the system unless its field says otherwise, and a part that runs on another thread reaches it through `haylen.platform.MainThread`.
class NativeHandlesClient final {
  public:
    // The window system that the handles belong to.
    enum class System : std::uint32_t {
        None,
        AppKit,
        UiKit,
        Android,
        Win32,
        X11,
        Wayland,
        Web,
    };

    // The handles of the window of the app. A field that the window system does not have is 0 or empty.
    struct Handles {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_NATIVE_HANDLES_HANDLES_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.NativeHandles.Handles";

        NativeHandlesClient::System system{};
        std::uint64_t window{};
        std::uint64_t view{};
        std::uint64_t viewController{};
        std::uint64_t scene{};
        std::uint64_t activity{};
        std::uint64_t javaVm{};
        std::uint64_t display{};
        std::string_view canvas{};
        bool frameOnMain{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformNativeHandlesHandles toC(const Handles& value) noexcept {
            HaylenPlatformNativeHandlesHandles result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.system = static_cast<std::uint32_t>(value.system);
            result.window = value.window;
            result.view = value.view;
            result.viewController = value.viewController;
            result.scene = value.scene;
            result.activity = value.activity;
            result.javaVm = value.javaVm;
            result.display = value.display;
            result.canvas = haylen::core::ContractValues::toC(value.canvas);
            result.frameOnMain = value.frameOnMain;
            return result;
        }
        [[nodiscard]] static Handles fromC(const HaylenPlatformNativeHandlesHandles& value) noexcept {
            Handles result;
            result.system = static_cast<NativeHandlesClient::System>(value.system);
            result.window = value.window;
            result.view = value.view;
            result.viewController = value.viewController;
            result.scene = value.scene;
            result.activity = value.activity;
            result.javaVm = value.javaVm;
            result.display = value.display;
            result.canvas = haylen::core::ContractValues::fromC(value.canvas);
            result.frameOnMain = value.frameOnMain;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.NativeHandles";
    static constexpr std::string_view kAbsent = "This platform shows no window of the system.";

    NativeHandlesClient() = default;
    explicit NativeHandlesClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformNativeHandlesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] NativeHandlesClient::Handles get() const noexcept {
        if (table == nullptr) {
            return {};
        }
        HaylenPlatformNativeHandlesHandles result{};
        table->get(self, &result);
        return NativeHandlesClient::Handles::fromC(result);
    }

  private:
    const HaylenPlatformNativeHandlesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::NativeHandlesClient::System> : EnumTable<haylen::platform::NativeHandlesClient::System> {
    static constexpr std::array<Entry, 8> kNames{{{"none", Value::None}, {"appKit", Value::AppKit}, {"uiKit", Value::UiKit}, {"android", Value::Android}, {"win32", Value::Win32}, {"x11", Value::X11}, {"wayland", Value::Wayland}, {"web", Value::Web}}};
};

} // namespace haylen::core
