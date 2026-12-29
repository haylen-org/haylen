// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `bfeadf51a4a9dd38fdd0f82ac26699a1e0a4fda98f22364ad27d1309999ba382`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.Displays`, which calls the table of its provider. The displays that plugins add to the displays of the engine, such as the car display of CarPlay or of Android Auto. A display of a plugin is listed and published like a display of the system, the app opens an output on it, and its input reaches the input of the engine with the id of the display. A display stays across the engines of the process until its plugin removes it or its owner ends.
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
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_DISPLAYS_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Displays.Description";

        std::string_view id{};
        std::string_view plugin{};
        std::string_view name{};
        haylen::math::Rect2D bounds{};
        haylen::math::Rect2D workArea{};
        float pixelDensity{};
        float refreshRate{};
        float headroom{};
        DisplaysClient::Appearance appearance{};
        DisplaysClient::SurfaceKind surfaceKind{};
        std::uint64_t surface{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformDisplaysDescription toC(const Description& value) noexcept {
            HaylenPlatformDisplaysDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = haylen::core::ContractValues::toC(value.id);
            result.plugin = haylen::core::ContractValues::toC(value.plugin);
            result.name = haylen::core::ContractValues::toC(value.name);
            result.bounds = haylen::core::ContractValues::toC(value.bounds);
            result.workArea = haylen::core::ContractValues::toC(value.workArea);
            result.pixelDensity = value.pixelDensity;
            result.refreshRate = value.refreshRate;
            result.headroom = value.headroom;
            result.appearance = static_cast<std::uint32_t>(value.appearance);
            result.surfaceKind = static_cast<std::uint32_t>(value.surfaceKind);
            result.surface = value.surface;
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenPlatformDisplaysDescription& value) noexcept {
            Description result;
            result.id = haylen::core::ContractValues::fromC(value.id);
            result.plugin = haylen::core::ContractValues::fromC(value.plugin);
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.bounds = haylen::core::ContractValues::fromC(value.bounds);
            result.workArea = haylen::core::ContractValues::fromC(value.workArea);
            result.pixelDensity = value.pixelDensity;
            result.refreshRate = value.refreshRate;
            result.headroom = value.headroom;
            result.appearance = static_cast<DisplaysClient::Appearance>(value.appearance);
            result.surfaceKind = static_cast<DisplaysClient::SurfaceKind>(value.surfaceKind);
            result.surface = value.surface;
            result.next = value.header.next;
            return result;
        }
    };

    // An input that a display received, which reaches the input of the engine with the id of the display.
    struct Input {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_DISPLAYS_INPUT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Displays.Input";

        DisplaysClient::InputKind kind{};
        haylen::math::Vec2 position{};
        haylen::math::Vec2 scroll{};
        bool precise{};
        DisplaysClient::ScrollPhase phase{};
        std::string_view key{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformDisplaysInput toC(const Input& value) noexcept {
            HaylenPlatformDisplaysInput result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.position = haylen::core::ContractValues::toC(value.position);
            result.scroll = haylen::core::ContractValues::toC(value.scroll);
            result.precise = value.precise;
            result.phase = static_cast<std::uint32_t>(value.phase);
            result.key = haylen::core::ContractValues::toC(value.key);
            return result;
        }
        [[nodiscard]] static Input fromC(const HaylenPlatformDisplaysInput& value) noexcept {
            Input result;
            result.kind = static_cast<DisplaysClient::InputKind>(value.kind);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.scroll = haylen::core::ContractValues::fromC(value.scroll);
            result.precise = value.precise;
            result.phase = static_cast<DisplaysClient::ScrollPhase>(value.phase);
            result.key = haylen::core::ContractValues::fromC(value.key);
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

    HaylenHandle add(const DisplaysClient::Description& description, HaylenOwner owner) const {
        const HaylenPlatformDisplaysDescription descriptionValue = DisplaysClient::Description::toC(description);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, &descriptionValue, owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void update(HaylenHandle display, const DisplaysClient::Description& description) const {
        const HaylenPlatformDisplaysDescription descriptionValue = DisplaysClient::Description::toC(description);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, display, &descriptionValue, failure.getError());
        failure.check(code, kName, "update");
    }

    void setPresence(HaylenHandle display, DisplaysClient::Presence presence) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPresence(self, display, static_cast<std::uint32_t>(presence), failure.getError());
        failure.check(code, kName, "setPresence");
    }

    void postInput(HaylenHandle display, const DisplaysClient::Input& input) const {
        const HaylenPlatformDisplaysInput inputValue = DisplaysClient::Input::toC(input);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->postInput(self, display, &inputValue, failure.getError());
        failure.check(code, kName, "postInput");
    }

    void remove(HaylenHandle display) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, display, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenPlatformDisplaysTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::DisplaysClient::Appearance> : EnumTable<haylen::platform::DisplaysClient::Appearance> {
    static constexpr std::array<Entry, 3> kNames{{{"unspecified", Value::Unspecified}, {"light", Value::Light}, {"dark", Value::Dark}}};
};

template <> struct EnumNames<haylen::platform::DisplaysClient::SurfaceKind> : EnumTable<haylen::platform::DisplaysClient::SurfaceKind> {
    static constexpr std::array<Entry, 2> kNames{{{"metalLayer", Value::MetalLayer}, {"androidWindow", Value::AndroidWindow}}};
};

template <> struct EnumNames<haylen::platform::DisplaysClient::Presence> : EnumTable<haylen::platform::DisplaysClient::Presence> {
    static constexpr std::array<Entry, 2> kNames{{{"foreground", Value::Foreground}, {"background", Value::Background}}};
};

template <> struct EnumNames<haylen::platform::DisplaysClient::InputKind> : EnumTable<haylen::platform::DisplaysClient::InputKind> {
    static constexpr std::array<Entry, 3> kNames{{{"scroll", Value::Scroll}, {"keyDown", Value::KeyDown}, {"keyUp", Value::KeyUp}}};
};

template <> struct EnumNames<haylen::platform::DisplaysClient::ScrollPhase> : EnumTable<haylen::platform::DisplaysClient::ScrollPhase> {
    static constexpr std::array<Entry, 5> kNames{{{"none", Value::None}, {"began", Value::Began}, {"changed", Value::Changed}, {"ended", Value::Ended}, {"momentum", Value::Momentum}}};
};

} // namespace haylen::core
