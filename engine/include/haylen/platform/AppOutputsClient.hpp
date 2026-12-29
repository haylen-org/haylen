// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `b95233eb7cd5acdce238f8c4f2111161f0b2ba79f8b1d317c8e6bbb6ba9ff77c`.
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
#include "haylen/platform/OutputsClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.AppOutputs`, which calls the table of its provider. The outputs that the app and its plugins open on displays other than the one of the window, such as a second screen, a projector or the display of a car. Whoever opens one draws into its render target, or mounts GUIs on it through `haylen.ui.Surfaces`, and the engine shows the target on the display at the end of every frame. The events `outputShown`, `outputResized`, `outputHidden` and `outputClosed` of the engine tell by the number of the output what happens to it.
class AppOutputsClient final {
  public:
    // Whether an output shows.
    enum class State : std::uint32_t {
        Opening,
        Shown,
        Hidden,
    };

    // What an output is now.
    struct Description {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_APP_OUTPUTS_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.AppOutputs.Description";

        std::uint32_t output{};
        AppOutputsClient::State state{};
        std::string_view display{};
        haylen::math::Vec2 size{};
        float pixelDensity{};
        haylen::math::Rect2D workArea{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformAppOutputsDescription toC(const Description& value) noexcept {
            HaylenPlatformAppOutputsDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.output = value.output;
            result.state = static_cast<std::uint32_t>(value.state);
            result.display = haylen::core::ContractValues::toC(value.display);
            result.size = haylen::core::ContractValues::toC(value.size);
            result.pixelDensity = value.pixelDensity;
            result.workArea = haylen::core::ContractValues::toC(value.workArea);
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenPlatformAppOutputsDescription& value) noexcept {
            Description result;
            result.output = value.output;
            result.state = static_cast<AppOutputsClient::State>(value.state);
            result.display = haylen::core::ContractValues::fromC(value.display);
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.pixelDensity = value.pixelDensity;
            result.workArea = haylen::core::ContractValues::fromC(value.workArea);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.AppOutputs";

    AppOutputsClient() = default;
    explicit AppOutputsClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformAppOutputsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::uint32_t open(std::string_view display, const OutputsClient::Options& options, HaylenOwner owner) const {
        const HaylenPlatformOutputsOptions optionsValue = OutputsClient::Options::toC(options);
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, haylen::core::ContractValues::toC(display), &optionsValue, owner, &result, failure.getError());
        failure.check(code, kName, "open");
        return result;
    }

    void listOutputs(HaylenSink outputs) const noexcept {
        table->listOutputs(self, outputs);
    }

    [[nodiscard]] AppOutputsClient::Description describe(std::uint32_t output) const {
        HaylenPlatformAppOutputsDescription result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->describe(self, output, &result, failure.getError());
        failure.check(code, kName, "describe");
        return AppOutputsClient::Description::fromC(result);
    }

    [[nodiscard]] HaylenHandle getTarget(std::uint32_t output, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTarget(self, output, owner, &result, failure.getError());
        failure.check(code, kName, "getTarget");
        return result;
    }

    void close(std::uint32_t output) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->close(self, output, failure.getError());
        failure.check(code, kName, "close");
    }

  private:
    const HaylenPlatformAppOutputsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::AppOutputsClient::State> : EnumTable<haylen::platform::AppOutputsClient::State> {
    static constexpr std::array<Entry, 3> kNames{{{"opening", Value::Opening}, {"shown", Value::Shown}, {"hidden", Value::Hidden}}};
};

} // namespace haylen::core
