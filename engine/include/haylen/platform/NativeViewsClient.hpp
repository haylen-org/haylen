// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `bab149eeea50ddcb918ab1f8be81752f1d5324fd1c34ba2a74ed16a7e49917e6`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec4.hpp"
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

    // What a view tells the engine.
    enum class EventKind : std::uint32_t {
        Ready,
        Failed,
        PreferredSize,
        Focused,
        Blurred,
        Plugin,
    };

    // What a node asks the platform to show.
    struct Options {
        std::uint64_t id{};
        std::string_view plugin{};
        std::string_view view{};
        std::string_view params{};
        NativeViewsClient::Mode mode{};
        NativeViewsClient::Interaction interaction{};
        bool focusable{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformNativeViewsOptions toC(const Options& value) noexcept {
            HaylenPlatformNativeViewsOptions result{};
            result.header.type = HAYLEN_PLATFORM_NATIVE_VIEWS_OPTIONS_TYPE;
            result.header.next = value.next;
            result.id = value.id;
            result.plugin = core::ContractValues::toC(value.plugin);
            result.view = core::ContractValues::toC(value.view);
            result.params = core::ContractValues::toC(value.params);
            result.mode = static_cast<std::uint32_t>(value.mode);
            result.interaction = static_cast<std::uint32_t>(value.interaction);
            result.focusable = value.focusable;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenPlatformNativeViewsOptions& value) noexcept {
            Options result;
            result.id = value.id;
            result.plugin = core::ContractValues::fromC(value.plugin);
            result.view = core::ContractValues::fromC(value.view);
            result.params = core::ContractValues::fromC(value.params);
            result.mode = static_cast<NativeViewsClient::Mode>(value.mode);
            result.interaction = static_cast<NativeViewsClient::Interaction>(value.interaction);
            result.focusable = value.focusable;
            result.next = value.header.next;
            return result;
        }
    };

    // Where a view lies in one frame, in framebuffer pixels of the window.
    struct Frame {
        math::Rect2D rect{};
        math::Vec4 linear{};
        math::Vec2 translation{};
        math::Rect2D clip{};
        float clipRadius{};
        float opacity{};
        bool visible{};
        std::span<const HaylenRect> touchRegions{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformNativeViewsFrame toC(const Frame& value) noexcept {
            HaylenPlatformNativeViewsFrame result{};
            result.header.type = HAYLEN_PLATFORM_NATIVE_VIEWS_FRAME_TYPE;
            result.header.next = value.next;
            result.rect = core::ContractValues::toC(value.rect);
            result.linear = core::ContractValues::toC(value.linear);
            result.translation = core::ContractValues::toC(value.translation);
            result.clip = core::ContractValues::toC(value.clip);
            result.clipRadius = value.clipRadius;
            result.opacity = value.opacity;
            result.visible = value.visible;
            result.touchRegions = value.touchRegions.data();
            result.touchRegionsCount = value.touchRegions.size();
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenPlatformNativeViewsFrame& value) noexcept {
            Frame result;
            result.rect = core::ContractValues::fromC(value.rect);
            result.linear = core::ContractValues::fromC(value.linear);
            result.translation = core::ContractValues::fromC(value.translation);
            result.clip = core::ContractValues::fromC(value.clip);
            result.clipRadius = value.clipRadius;
            result.opacity = value.opacity;
            result.visible = value.visible;
            result.touchRegions = value.touchRegionsCount == 0 ? std::span<const HaylenRect>() : std::span<const HaylenRect>(value.touchRegions, value.touchRegionsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // What a view tells the engine, with what it carries.
    struct Event {
        NativeViewsClient::EventKind kind{};
        math::Vec2 size{};
        std::string_view name{};
        std::string_view data{};
        std::string_view text{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformNativeViewsEvent toC(const Event& value) noexcept {
            HaylenPlatformNativeViewsEvent result{};
            result.header.type = HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_TYPE;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.size = core::ContractValues::toC(value.size);
            result.name = core::ContractValues::toC(value.name);
            result.data = core::ContractValues::toC(value.data);
            result.text = core::ContractValues::toC(value.text);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenPlatformNativeViewsEvent& value) noexcept {
            Event result;
            result.kind = static_cast<NativeViewsClient::EventKind>(value.kind);
            result.size = core::ContractValues::fromC(value.size);
            result.name = core::ContractValues::fromC(value.name);
            result.data = core::ContractValues::fromC(value.data);
            result.text = core::ContractValues::fromC(value.text);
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

    [[nodiscard]] NativeViewClient create(HaylenCallback events, const NativeViewsClient::Options& options) const {
        if (table == nullptr) {
            throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformNativeViewsOptions optionsValue = NativeViewsClient::Options::toC(options);
        HaylenObject result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, events, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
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

template <> struct EnumNames<haylen::platform::NativeViewsClient::EventKind> : EnumTable<haylen::platform::NativeViewsClient::EventKind> {
    static constexpr std::array<Entry, 6> kNames{{{"ready", Value::Ready}, {"failed", Value::Failed}, {"preferredSize", Value::PreferredSize}, {"focused", Value::Focused}, {"blurred", Value::Blurred}, {"plugin", Value::Plugin}}};
};

} // namespace haylen::core
