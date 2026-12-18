// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `b794a98dcacea96ec4c2f896c435d20689c0b8a117892c5a7a148e05e3068895`.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/GpuSurface.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.Outputs`, which calls the table of its provider. The outputs of the app on the displays that do not show its window, such as a monitor, a TV or a projector, each a surface that the GPU device of the app draws into. The runtime posts `outputChanged` to `haylen.platform.EventQueue` for an output whenever its report changes: once it shows with its surface, when the surface resizes, goes away or comes back, and once it ends. The runtime of a platform provides it where the platform shows an app on other displays.
class OutputsClient final {
  public:
    // Why an output ended.
    enum class Ending : std::uint32_t {
        App,
        Person,
        Disconnected,
        Unsupported,
    };

    // How an output opens.
    struct Options {
        bool fullscreen{};
        math::Vec2 size{};
        std::string_view title{};
        math::Color clearColor{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformOutputsOptions toC(const Options& value) noexcept {
            HaylenPlatformOutputsOptions result{};
            result.header.type = HAYLEN_PLATFORM_OUTPUTS_OPTIONS_TYPE;
            result.header.next = value.next;
            result.fullscreen = value.fullscreen;
            result.size = core::ContractValues::toC(value.size);
            result.title = core::ContractValues::toC(value.title);
            result.clearColor = core::ContractValues::toC(value.clearColor);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenPlatformOutputsOptions& value) noexcept {
            Options result;
            result.fullscreen = value.fullscreen;
            result.size = core::ContractValues::fromC(value.size);
            result.title = core::ContractValues::fromC(value.title);
            result.clearColor = core::ContractValues::fromC(value.clearColor);
            result.next = value.header.next;
            return result;
        }
    };

    // What the platform reports of an output, which stays valid until the next call.
    struct Report {
        bool ended{};
        OutputsClient::Ending ending{};
        std::string_view reason{};
        bool shown{};
        GpuSurface surface{};
        float scale{};
        bool placed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformOutputsReport toC(const Report& value) noexcept {
            HaylenPlatformOutputsReport result{};
            result.header.type = HAYLEN_PLATFORM_OUTPUTS_REPORT_TYPE;
            result.header.next = value.next;
            result.ended = value.ended;
            result.ending = static_cast<std::uint32_t>(value.ending);
            result.reason = core::ContractValues::toC(value.reason);
            result.shown = value.shown;
            result.surface = GpuSurface::toC(value.surface);
            result.scale = value.scale;
            result.placed = value.placed;
            return result;
        }
        [[nodiscard]] static Report fromC(const HaylenPlatformOutputsReport& value) noexcept {
            Report result;
            result.ended = value.ended;
            result.ending = static_cast<OutputsClient::Ending>(value.ending);
            result.reason = core::ContractValues::fromC(value.reason);
            result.shown = value.shown;
            result.surface = GpuSurface::fromC(value.surface);
            result.scale = value.scale;
            result.placed = value.placed;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.Outputs";
    static constexpr std::string_view kAbsent = "This platform shows the app on the display of its window alone.";

    OutputsClient() = default;
    explicit OutputsClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformOutputsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::string_view open(std::uint32_t number, std::string_view display, const OutputsClient::Options& options) const {
        if (table == nullptr) {
            throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformOutputsOptions optionsValue = OutputsClient::Options::toC(options);
        HaylenString result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, number, core::ContractValues::toC(display), &optionsValue, &result, failure.getError());
        failure.check(code, kName, "open");
        return core::ContractValues::fromC(result);
    }

    void close(std::uint32_t number) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->close(self, number);
    }

    [[nodiscard]] OutputsClient::Report getReport(std::uint32_t number) const noexcept {
        if (table == nullptr) {
            return {};
        }
        HaylenPlatformOutputsReport result{};
        table->getReport(self, number, &result);
        return OutputsClient::Report::fromC(result);
    }

    [[nodiscard]] GpuSurface prepareSurface(std::uint32_t number, const GpuSurface& native) const {
        if (table == nullptr) {
            throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformGpuSurface nativeValue = GpuSurface::toC(native);
        HaylenPlatformGpuSurface result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->prepareSurface(self, number, &nativeValue, &result, failure.getError());
        failure.check(code, kName, "prepareSurface");
        return GpuSurface::fromC(result);
    }

    void releaseSurface(std::uint32_t number) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->releaseSurface(self, number);
    }

    void setExternalDisplays(bool value) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->setExternalDisplays(self, value);
    }

  private:
    const HaylenPlatformOutputsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::OutputsClient::Ending> {
    using Value = haylen::platform::OutputsClient::Ending;

    static constexpr std::array<std::pair<std::string_view, Value>, 4> kNames{{{"app", Value::App}, {"person", Value::Person}, {"disconnected", Value::Disconnected}, {"unsupported", Value::Unsupported}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
