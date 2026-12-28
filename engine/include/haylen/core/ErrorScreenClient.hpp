// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `4c0a32c94d662c077449db79852d5adab926c0a73d8a0ba53ca46fc42fb79457`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::core {

// The client of the interface `haylen.core.ErrorScreen`, which calls the table of its provider. A screen that a plugin implements, which shows the error that stopped the app with its message, its place in the code, its stack and the actions of the person, such as a screen in the art of a studio or one that sends the report to a server of the app.
class ErrorScreenClient final {
  public:
    // The error that stopped the app.
    struct Error {
        static constexpr std::uint64_t kType = HAYLEN_CORE_ERROR_SCREEN_ERROR_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.ErrorScreen.Error";

        std::string_view message{};
        std::string_view file{};
        std::int32_t line{};
        std::string_view stack{};
        std::string_view report{};
        std::string_view phase{};
        bool resumable{};
        bool canGoBack{};
        bool canClose{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreErrorScreenError toC(const Error& value) noexcept {
            HaylenCoreErrorScreenError result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.message = core::ContractValues::toC(value.message);
            result.file = core::ContractValues::toC(value.file);
            result.line = value.line;
            result.stack = core::ContractValues::toC(value.stack);
            result.report = core::ContractValues::toC(value.report);
            result.phase = core::ContractValues::toC(value.phase);
            result.resumable = value.resumable;
            result.canGoBack = value.canGoBack;
            result.canClose = value.canClose;
            return result;
        }
        [[nodiscard]] static Error fromC(const HaylenCoreErrorScreenError& value) noexcept {
            Error result;
            result.message = core::ContractValues::fromC(value.message);
            result.file = core::ContractValues::fromC(value.file);
            result.line = value.line;
            result.stack = core::ContractValues::fromC(value.stack);
            result.report = core::ContractValues::fromC(value.report);
            result.phase = core::ContractValues::fromC(value.phase);
            result.resumable = value.resumable;
            result.canGoBack = value.canGoBack;
            result.canClose = value.canClose;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.core.ErrorScreen";

    ErrorScreenClient() = default;
    explicit ErrorScreenClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreErrorScreenTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->show == nullptr) {
            return "the function \"show\"";
        }
        if (table->render == nullptr) {
            return "the function \"render\"";
        }
        if (table->hide == nullptr) {
            return "the function \"hide\"";
        }
        return {};
    }

    void show(const ErrorScreenClient::Error& stopped) const {
        const HaylenCoreErrorScreenError stoppedValue = ErrorScreenClient::Error::toC(stopped);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->show(self, &stoppedValue, failure.getError());
        failure.check(code, kName, "show");
    }

    void update() const {
        if (table->update == nullptr) {
            return;
        }
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, failure.getError());
        failure.check(code, kName, "update");
    }

    void render() const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->render(self, failure.getError());
        failure.check(code, kName, "render");
    }

    void hide() const noexcept {
        table->hide(self);
    }

  private:
    const HaylenCoreErrorScreenTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
