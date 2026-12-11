// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `20264cb4bd7b6b44fbf038de384c3125ab968346e0d912893f906318c7593339`.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.Displays`, which calls the table of its provider. The displays that plugins add to the displays of the engine, such as the car display of CarPlay or of Android Auto. A display of a plugin is listed and published like a display of the system, the app opens an output on it, and its input reaches the input of the engine with the id of the display. The displays of a plugin last for the whole process until the plugin removes them.
class DisplaysClient final {
  public:
    // Whether a display shows light or dark colors.
    enum class Appearance : std::uint32_t {
        Unspecified,
        Light,
        Dark,
    };

    // What the native handle of the surface of a display is.
    enum class SurfaceKind : std::uint32_t {
        MetalLayer,
        AndroidWindow,
    };

    // Whether a display shows the app now.
    enum class Presence : std::uint32_t {
        Foreground,
        Background,
    };

    // The kind of an input that a display received.
    enum class InputKind : std::uint32_t {
        Scroll,
        KeyDown,
        KeyUp,
    };

    // The phase of the gesture that a precise scroll belongs to.
    enum class ScrollPhase : std::uint32_t {
        None,
        Began,
        Changed,
        Ended,
        Momentum,
    };

    // What a display tells, with the surface that the engine draws its output into.
    struct Description {
        std::string_view id{};
        std::string_view plugin{};
        std::string_view name{};
        math::Rect bounds{};
        math::Rect workArea{};
        float scale{};
        float refreshRate{};
        DisplaysClient::Appearance appearance{};
        DisplaysClient::SurfaceKind surfaceKind{};
        std::uint64_t surface{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformDisplaysDescription toC(const Description& value) noexcept {
            HaylenPlatformDisplaysDescription result{};
            result.header.type = HAYLEN_PLATFORM_DISPLAYS_DESCRIPTION_TYPE;
            result.header.next = value.next;
            result.id = core::ContractValues::toC(value.id);
            result.plugin = core::ContractValues::toC(value.plugin);
            result.name = core::ContractValues::toC(value.name);
            result.bounds = core::ContractValues::toC(value.bounds);
            result.workArea = core::ContractValues::toC(value.workArea);
            result.scale = value.scale;
            result.refreshRate = value.refreshRate;
            result.appearance = static_cast<std::uint32_t>(value.appearance);
            result.surfaceKind = static_cast<std::uint32_t>(value.surfaceKind);
            result.surface = value.surface;
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenPlatformDisplaysDescription& value) noexcept {
            Description result;
            result.id = core::ContractValues::fromC(value.id);
            result.plugin = core::ContractValues::fromC(value.plugin);
            result.name = core::ContractValues::fromC(value.name);
            result.bounds = core::ContractValues::fromC(value.bounds);
            result.workArea = core::ContractValues::fromC(value.workArea);
            result.scale = value.scale;
            result.refreshRate = value.refreshRate;
            result.appearance = static_cast<DisplaysClient::Appearance>(value.appearance);
            result.surfaceKind = static_cast<DisplaysClient::SurfaceKind>(value.surfaceKind);
            result.surface = value.surface;
            result.next = value.header.next;
            return result;
        }
    };

    // An input that a display received, which reaches the input of the engine with the id of the display.
    struct Input {
        DisplaysClient::InputKind kind{};
        math::Vec2 position{};
        math::Vec2 scroll{};
        bool precise{};
        DisplaysClient::ScrollPhase phase{};
        std::string_view key{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformDisplaysInput toC(const Input& value) noexcept {
            HaylenPlatformDisplaysInput result{};
            result.header.type = HAYLEN_PLATFORM_DISPLAYS_INPUT_TYPE;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.position = core::ContractValues::toC(value.position);
            result.scroll = core::ContractValues::toC(value.scroll);
            result.precise = value.precise;
            result.phase = static_cast<std::uint32_t>(value.phase);
            result.key = core::ContractValues::toC(value.key);
            return result;
        }
        [[nodiscard]] static Input fromC(const HaylenPlatformDisplaysInput& value) noexcept {
            Input result;
            result.kind = static_cast<DisplaysClient::InputKind>(value.kind);
            result.position = core::ContractValues::fromC(value.position);
            result.scroll = core::ContractValues::fromC(value.scroll);
            result.precise = value.precise;
            result.phase = static_cast<DisplaysClient::ScrollPhase>(value.phase);
            result.key = core::ContractValues::fromC(value.key);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.Displays";

    DisplaysClient() = default;
    explicit DisplaysClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformDisplaysTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void add(const DisplaysClient::Description& description) const {
        const HaylenPlatformDisplaysDescription descriptionValue = DisplaysClient::Description::toC(description);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, &descriptionValue, failure.getError());
        failure.check(code, kName, "add");
    }

    void update(const DisplaysClient::Description& description) const {
        const HaylenPlatformDisplaysDescription descriptionValue = DisplaysClient::Description::toC(description);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, &descriptionValue, failure.getError());
        failure.check(code, kName, "update");
    }

    void setPresence(std::string_view id, DisplaysClient::Presence presence) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPresence(self, core::ContractValues::toC(id), static_cast<std::uint32_t>(presence), failure.getError());
        failure.check(code, kName, "setPresence");
    }

    void postInput(std::string_view id, const DisplaysClient::Input& input) const {
        const HaylenPlatformDisplaysInput inputValue = DisplaysClient::Input::toC(input);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->postInput(self, core::ContractValues::toC(id), &inputValue, failure.getError());
        failure.check(code, kName, "postInput");
    }

    void remove(std::string_view id) const noexcept {
        table->remove(self, core::ContractValues::toC(id));
    }

  private:
    const HaylenPlatformDisplaysTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::DisplaysClient::Appearance> {
    using Value = haylen::platform::DisplaysClient::Appearance;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"unspecified", Value::Unspecified}, {"light", Value::Light}, {"dark", Value::Dark}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::platform::DisplaysClient::SurfaceKind> {
    using Value = haylen::platform::DisplaysClient::SurfaceKind;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"metalLayer", Value::MetalLayer}, {"androidWindow", Value::AndroidWindow}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::platform::DisplaysClient::Presence> {
    using Value = haylen::platform::DisplaysClient::Presence;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"foreground", Value::Foreground}, {"background", Value::Background}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::platform::DisplaysClient::InputKind> {
    using Value = haylen::platform::DisplaysClient::InputKind;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"scroll", Value::Scroll}, {"keyDown", Value::KeyDown}, {"keyUp", Value::KeyUp}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::platform::DisplaysClient::ScrollPhase> {
    using Value = haylen::platform::DisplaysClient::ScrollPhase;

    static constexpr std::array<std::pair<std::string_view, Value>, 5> kNames{{{"none", Value::None}, {"began", Value::Began}, {"changed", Value::Changed}, {"ended", Value::Ended}, {"momentum", Value::Momentum}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
