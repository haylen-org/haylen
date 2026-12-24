// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `f5fc60ae2fbef8523f1d05d0235743ee0090d48f8306656a976995909fcbfe32`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::core {

// The client of the service `haylen.core.App`, which calls the table of its provider. The app that the engine plays, which plugins and language runtimes quit, restart, pause and slow down.
class AppClient final {
  public:
    // An argument that the launch of the process gave the app.
    struct Argument {
        std::string_view text{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreAppArgument toC(const Argument& value) noexcept {
            HaylenCoreAppArgument result{};
            result.header.type = HAYLEN_CORE_APP_ARGUMENT_TYPE;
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
