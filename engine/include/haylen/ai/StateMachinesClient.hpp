// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `efcb23267fae8bd93361427c73bc1e44405a41f0ef8f8235ed1fbfc151a4baec`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/ai/MachineStateClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::ai {

// The client of the service `haylen.ai.StateMachines`, which calls the table of its provider. The state machines that plugins make and drive by their handles, which run one named state at a time.
class StateMachinesClient final {
  public:
    // How a machine starts.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_AI_STATE_MACHINES_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ai.StateMachines.Options";

        std::string_view initial{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAiStateMachinesOptions toC(const Options& value) noexcept {
            HaylenAiStateMachinesOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.initial = haylen::core::ContractValues::toC(value.initial);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenAiStateMachinesOptions& value) noexcept {
            Options result;
            result.initial = haylen::core::ContractValues::fromC(value.initial);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ai.StateMachines";

    StateMachinesClient() = default;
    explicit StateMachinesClient(HaylenObject object) noexcept : table(static_cast<const HaylenAiStateMachinesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const StateMachinesClient::Options& options) const {
        const HaylenAiStateMachinesOptions optionsValue = StateMachinesClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void release(HaylenHandle machine) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, machine, failure.getError());
        failure.check(code, kName, "release");
    }

    void addState(HaylenHandle machine, std::string_view name, MachineStateClient state) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addState(self, machine, haylen::core::ContractValues::toC(name), state.getObject(), failure.getError());
        failure.check(code, kName, "addState");
    }

    void change(HaylenHandle machine, std::string_view name) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->change(self, machine, haylen::core::ContractValues::toC(name), failure.getError());
        failure.check(code, kName, "change");
    }

    void update(HaylenHandle machine, float deltaSeconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, machine, deltaSeconds, failure.getError());
        failure.check(code, kName, "update");
    }

    [[nodiscard]] std::string_view getCurrent(HaylenHandle machine) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getCurrent(self, machine, &result, failure.getError());
        failure.check(code, kName, "getCurrent");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] std::string_view getPrevious(HaylenHandle machine) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getPrevious(self, machine, &result, failure.getError());
        failure.check(code, kName, "getPrevious");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] double getElapsed(HaylenHandle machine) const {
        double result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getElapsed(self, machine, &result, failure.getError());
        failure.check(code, kName, "getElapsed");
        return result;
    }

  private:
    const HaylenAiStateMachinesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ai
