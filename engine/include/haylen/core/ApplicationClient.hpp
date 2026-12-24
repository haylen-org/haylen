// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `6040dcf3a6619fed24fe8588df557f04f74f5a9a31222d37aee4907be434c63b`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::core {

// The client of the interface `haylen.core.Application`, which calls the table of its provider. The application of the apps of one kind that a language runtime runs, which hears when the engine of such an app starts, with the entry of the app and the kernel of its engine, and when it stops. The runtime runs the code of the app in between through the services of the engine, such as the hooks of the stages of the frame. In development it reloads the changed sources of the app and takes the messages of the debugger client of `haylen app run --debugger-port`, which it answers through `haylen.platform.DebugChannel`.
class ApplicationClient final {
  public:
    // What the reload of a changed source did.
    enum class Change : std::uint32_t {
        InPlace,
        NextLoad,
        Restart,
    };

    // What the entry that starts an app holds.
    enum class Form : std::uint32_t {
        Source,
        Compiled,
    };

    static constexpr std::string_view kName = "haylen.core.Application";

    ApplicationClient() = default;
    explicit ApplicationClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreApplicationTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->start == nullptr) {
            return "the function \"start\"";
        }
        if (table->stop == nullptr) {
            return "the function \"stop\"";
        }
        return {};
    }

    void start(std::span<const std::byte> entry, ApplicationClient::Form form, const HaylenKernel* engine) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->start(self, core::ContractValues::toC(entry), static_cast<std::uint32_t>(form), engine, failure.getError());
        failure.check(code, kName, "start");
    }

    [[nodiscard]] ApplicationClient::Change reload(std::string_view path, std::span<const std::byte> source) const {
        if (table->reload == nullptr) {
            return ApplicationClient::Change::Restart;
        }
        uint32_t result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->reload(self, core::ContractValues::toC(path), core::ContractValues::toC(source), &result, failure.getError());
        failure.check(code, kName, "reload");
        return static_cast<ApplicationClient::Change>(result);
    }

    void receiveDebugMessage(std::string_view message) const {
        if (table->receiveDebugMessage == nullptr) {
            throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The runtime of the app has no debugger.");
        }
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->receiveDebugMessage(self, core::ContractValues::toC(message), failure.getError());
        failure.check(code, kName, "receiveDebugMessage");
    }

    void disconnectDebugger() const noexcept {
        if (table->disconnectDebugger == nullptr) {
            return;
        }
        table->disconnectDebugger(self);
    }

    [[nodiscard]] bool isHalted() const noexcept {
        if (table->isHalted == nullptr) {
            return false;
        }
        return table->isHalted(self);
    }

    void stop() const noexcept {
        table->stop(self);
    }

  private:
    const HaylenCoreApplicationTable* table = nullptr;
    void* self = nullptr;
};

template <> struct EnumNames<haylen::core::ApplicationClient::Change> : EnumTable<haylen::core::ApplicationClient::Change> {
    static constexpr std::array<Entry, 3> kNames{{{"inPlace", Value::InPlace}, {"nextLoad", Value::NextLoad}, {"restart", Value::Restart}}};
};

template <> struct EnumNames<haylen::core::ApplicationClient::Form> : EnumTable<haylen::core::ApplicationClient::Form> {
    static constexpr std::array<Entry, 2> kNames{{{"source", Value::Source}, {"compiled", Value::Compiled}}};
};

} // namespace haylen::core
