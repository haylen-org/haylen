// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `19729dca6867f56a220069ce1961385d8b56f806bfaa2a75a5ff8287b974e062`.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/NativeOverlayClient.hpp"
#include "haylen/platform/NativeViewClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.NativeViews`, which calls the table of its provider. The native views that a GUI shows inside its `nativeView` nodes, each one a view of a plugin that the platform places where the node lies, under or over the rest of the GUI, and that follows the node in its layout, scroll, clip, opacity and transform through the frames that the engine sends it once per frame on the frame thread. The platform makes each view through the factory that the plugin added for its name, and a view that the platform cannot show in the mode of its node fails with the reason.
class NativeViewsClient final {
  public:
    // How the platform shows a view among the content of the GUI.
    enum class Mode : std::uint32_t {
        Layered,
        Texture,
        Stream,
    };

    // Who takes the pointer over a view.
    enum class Interaction : std::uint32_t {
        Cooperative,
        NativeFirst,
        None,
    };

    // How the platform stacks the native views of the window with the content of the GUI.
    enum class Stacking : std::uint32_t {
        Overlays,
        Above,
        Cutouts,
    };

    // What a view tells the engine.
    enum class EventKind : std::uint32_t {
        Ready,
        Failed,
        PreferredSize,
        Focused,
        Blurred,
        FocusNext,
        FocusPrevious,
        Plugin,
    };

    // What a node asks the platform to show.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_NATIVE_VIEWS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.NativeViews.Options";

        std::uint64_t id{};
        std::string_view plugin{};
        std::string_view view{};
        std::string_view params{};
        NativeViewsClient::Mode mode{};
        NativeViewsClient::Interaction interaction{};
        bool focusable{};
        std::uint32_t output{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformNativeViewsOptions toC(const Options& value) noexcept {
            HaylenPlatformNativeViewsOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = value.id;
            result.plugin = haylen::core::ContractValues::toC(value.plugin);
            result.view = haylen::core::ContractValues::toC(value.view);
            result.params = haylen::core::ContractValues::toC(value.params);
            result.mode = static_cast<std::uint32_t>(value.mode);
            result.interaction = static_cast<std::uint32_t>(value.interaction);
            result.focusable = value.focusable;
            result.output = value.output;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenPlatformNativeViewsOptions& value) noexcept {
            Options result;
            result.id = value.id;
            result.plugin = haylen::core::ContractValues::fromC(value.plugin);
            result.view = haylen::core::ContractValues::fromC(value.view);
            result.params = haylen::core::ContractValues::fromC(value.params);
            result.mode = static_cast<NativeViewsClient::Mode>(value.mode);
            result.interaction = static_cast<NativeViewsClient::Interaction>(value.interaction);
            result.focusable = value.focusable;
            result.output = value.output;
            result.next = value.header.next;
            return result;
        }
    };

    // What a view tells the engine, with what it carries.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.NativeViews.Event";

        NativeViewsClient::EventKind kind{};
        haylen::math::Vec2 size{};
        std::string_view name{};
        std::string_view data{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformNativeViewsEvent toC(const Event& value) noexcept {
            HaylenPlatformNativeViewsEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.size = haylen::core::ContractValues::toC(value.size);
            result.name = haylen::core::ContractValues::toC(value.name);
            result.data = haylen::core::ContractValues::toC(value.data);
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenPlatformNativeViewsEvent& value) noexcept {
            Event result;
            result.kind = static_cast<NativeViewsClient::EventKind>(value.kind);
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.NativeViews";
    static constexpr std::string_view kAbsent = "This platform shows no native views inside a GUI, so every `nativeView` node shows its placeholder.";

    NativeViewsClient() = default;
    explicit NativeViewsClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformNativeViewsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] NativeViewsClient::Stacking getStacking() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return static_cast<NativeViewsClient::Stacking>(table->getStacking(self));
    }

    [[nodiscard]] NativeOverlayClient openOverlay(std::uint32_t output) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->openOverlay(self, output, &result, failure.getError());
        failure.check(code, kName, "openOverlay");
        failure.requireWhole<NativeOverlayClient>(result, kName, "openOverlay");
        return NativeOverlayClient(result);
    }

    [[nodiscard]] NativeViewClient create(HaylenCallback events, const NativeViewsClient::Options& options) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(events);
        });
        // clang-format on
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformNativeViewsOptions optionsValue = NativeViewsClient::Options::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->create(self, events, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        failure.requireWhole<NativeViewClient>(result, kName, "create");
        return NativeViewClient(result);
    }

  private:
    const HaylenPlatformNativeViewsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::NativeViewsClient::Mode> : EnumTable<haylen::platform::NativeViewsClient::Mode> {
    static constexpr std::array<Entry, 3> kNames{{{"layered", Value::Layered}, {"texture", Value::Texture}, {"stream", Value::Stream}}};
};

template <> struct EnumNames<haylen::platform::NativeViewsClient::Interaction> : EnumTable<haylen::platform::NativeViewsClient::Interaction> {
    static constexpr std::array<Entry, 3> kNames{{{"cooperative", Value::Cooperative}, {"nativeFirst", Value::NativeFirst}, {"none", Value::None}}};
};

template <> struct EnumNames<haylen::platform::NativeViewsClient::Stacking> : EnumTable<haylen::platform::NativeViewsClient::Stacking> {
    static constexpr std::array<Entry, 3> kNames{{{"overlays", Value::Overlays}, {"above", Value::Above}, {"cutouts", Value::Cutouts}}};
};

template <> struct EnumNames<haylen::platform::NativeViewsClient::EventKind> : EnumTable<haylen::platform::NativeViewsClient::EventKind> {
    static constexpr std::array<Entry, 8> kNames{{{"ready", Value::Ready}, {"failed", Value::Failed}, {"preferredSize", Value::PreferredSize}, {"focused", Value::Focused}, {"blurred", Value::Blurred}, {"focusNext", Value::FocusNext}, {"focusPrevious", Value::FocusPrevious}, {"plugin", Value::Plugin}}};
};

} // namespace haylen::core
