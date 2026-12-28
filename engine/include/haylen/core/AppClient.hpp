// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `22af2e14532e4785506e3c4fa0c60bc2b300055b4ed3df5e3c3e97dca08fbcb6`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::core {

// The client of the service `haylen.core.App`, which calls the table of its provider. The app that the engine plays, which plugins and language runtimes quit, restart, pause and slow down, and from which they launch other apps.
class AppClient final {
  public:
    // The colors of the panel that shows while the person holds the gesture that leaves a launched app.
    struct ReturnOverlay {
        static constexpr std::uint64_t kType = HAYLEN_CORE_APP_RETURN_OVERLAY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.App.ReturnOverlay";

        bool restyled{};
        math::Color panel{0.0F, 0.0F, 0.0F, 0.0F};
        math::Color border{0.0F, 0.0F, 0.0F, 0.0F};
        math::Color text{0.0F, 0.0F, 0.0F, 0.0F};
        math::Color track{0.0F, 0.0F, 0.0F, 0.0F};
        math::Color progress{0.0F, 0.0F, 0.0F, 0.0F};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreAppReturnOverlay toC(const ReturnOverlay& value) noexcept {
            HaylenCoreAppReturnOverlay result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.restyled = value.restyled;
            result.panel = core::ContractValues::toC(value.panel);
            result.border = core::ContractValues::toC(value.border);
            result.text = core::ContractValues::toC(value.text);
            result.track = core::ContractValues::toC(value.track);
            result.progress = core::ContractValues::toC(value.progress);
            return result;
        }
        [[nodiscard]] static ReturnOverlay fromC(const HaylenCoreAppReturnOverlay& value) noexcept {
            ReturnOverlay result;
            result.restyled = value.restyled;
            result.panel = core::ContractValues::fromC(value.panel);
            result.border = core::ContractValues::fromC(value.border);
            result.text = core::ContractValues::fromC(value.text);
            result.track = core::ContractValues::fromC(value.track);
            result.progress = core::ContractValues::fromC(value.progress);
            result.next = value.header.next;
            return result;
        }
    };

    // The gestures whose hold leaves a launched app, which that app turns on or off in `input.returnHold` of its `haylen.json`.
    struct ReturnHold {
        static constexpr std::uint64_t kType = HAYLEN_CORE_APP_RETURN_HOLD_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.App.ReturnHold";

        bool chosen{};
        bool escape{};
        bool playPause{};
        bool gamepad{};
        bool fingers{};
        bool back{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreAppReturnHold toC(const ReturnHold& value) noexcept {
            HaylenCoreAppReturnHold result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.chosen = value.chosen;
            result.escape = value.escape;
            result.playPause = value.playPause;
            result.gamepad = value.gamepad;
            result.fingers = value.fingers;
            result.back = value.back;
            return result;
        }
        [[nodiscard]] static ReturnHold fromC(const HaylenCoreAppReturnHold& value) noexcept {
            ReturnHold result;
            result.chosen = value.chosen;
            result.escape = value.escape;
            result.playPause = value.playPause;
            result.gamepad = value.gamepad;
            result.fingers = value.fingers;
            result.back = value.back;
            result.next = value.header.next;
            return result;
        }
    };

    // An app that runs in place of this one.
    struct Launch {
        static constexpr std::uint64_t kType = HAYLEN_CORE_APP_LAUNCH_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.App.Launch";

        std::string_view path{};
        std::string_view address{};
        std::string_view developmentServer{};
        bool withholdNativeAccess{};
        AppClient::ReturnOverlay returnOverlay{};
        AppClient::ReturnHold returnHold{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreAppLaunch toC(const Launch& value) noexcept {
            HaylenCoreAppLaunch result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.path = core::ContractValues::toC(value.path);
            result.address = core::ContractValues::toC(value.address);
            result.developmentServer = core::ContractValues::toC(value.developmentServer);
            result.withholdNativeAccess = value.withholdNativeAccess;
            result.returnOverlay = AppClient::ReturnOverlay::toC(value.returnOverlay);
            result.returnHold = AppClient::ReturnHold::toC(value.returnHold);
            return result;
        }
        [[nodiscard]] static Launch fromC(const HaylenCoreAppLaunch& value) noexcept {
            Launch result;
            result.path = core::ContractValues::fromC(value.path);
            result.address = core::ContractValues::fromC(value.address);
            result.developmentServer = core::ContractValues::fromC(value.developmentServer);
            result.withholdNativeAccess = value.withholdNativeAccess;
            result.returnOverlay = AppClient::ReturnOverlay::fromC(value.returnOverlay);
            result.returnHold = AppClient::ReturnHold::fromC(value.returnHold);
            result.next = value.header.next;
            return result;
        }
    };

    // An argument that the launch of the process gave the app.
    struct Argument {
        static constexpr std::uint64_t kType = HAYLEN_CORE_APP_ARGUMENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.App.Argument";

        std::string_view text{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreAppArgument toC(const Argument& value) noexcept {
            HaylenCoreAppArgument result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.text = core::ContractValues::toC(value.text);
            return result;
        }
        [[nodiscard]] static Argument fromC(const HaylenCoreAppArgument& value) noexcept {
            Argument result;
            result.text = core::ContractValues::fromC(value.text);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.core.App";

    AppClient() = default;
    explicit AppClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreAppTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void quit(std::uint32_t status) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->quit(self, status, failure.getError());
        failure.check(code, kName, "quit");
    }

    [[nodiscard]] bool canQuit() const noexcept {
        return table->canQuit(self);
    }

    void restart() const noexcept {
        table->restart(self);
    }

    void setPaused(bool paused) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPaused(self, paused, failure.getError());
        failure.check(code, kName, "setPaused");
    }

    [[nodiscard]] bool isPaused() const noexcept {
        return table->isPaused(self);
    }

    void setTimeScale(double scale) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTimeScale(self, scale, failure.getError());
        failure.check(code, kName, "setTimeScale");
    }

    [[nodiscard]] double getTimeScale() const noexcept {
        return table->getTimeScale(self);
    }

    void launch(const AppClient::Launch& launch) const {
        const HaylenCoreAppLaunch launchValue = AppClient::Launch::toC(launch);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->launch(self, &launchValue, failure.getError());
        failure.check(code, kName, "launch");
    }

    [[nodiscard]] bool isLaunched() const noexcept {
        return table->isLaunched(self);
    }

    [[nodiscard]] bool hasNativeAccess() const noexcept {
        return table->hasNativeAccess(self);
    }

    void listArguments(HaylenSink arguments) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->listArguments(self, arguments, failure.getError());
        failure.check(code, kName, "listArguments");
    }

  private:
    const HaylenCoreAppTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
