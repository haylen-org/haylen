// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `434b5167cfca4a010c600506328269279d040cc3eab21e4a78fcd7a399460bd8`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/input/ActionSourceClient.hpp"

namespace haylen::input {

// The client of the service `haylen.input.ActionSources`, which calls the table of its provider. The sources of actions that plugins add, which stand in for the bindings of an action to the controls of some layouts of devices, such as the action set of an XR runtime, whose screens let a person move an action to another button. While a source is there, every action map reads the action from it in place of those bindings, and its other bindings, such as keys, still read. The first source of an action answers while several are there.
class ActionSourcesClient final {
  public:
    // What a source stands in for.
    struct Description {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_ACTION_SOURCES_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.ActionSources.Description";

        std::string_view action{};
        std::span<const HaylenString> layouts{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputActionSourcesDescription toC(const Description& value) noexcept {
            HaylenInputActionSourcesDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.action = haylen::core::ContractValues::toC(value.action);
            result.layouts = value.layouts.data();
            result.layoutsCount = value.layouts.size();
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenInputActionSourcesDescription& value) noexcept {
            Description result;
            result.action = haylen::core::ContractValues::fromC(value.action);
            result.layouts = value.layoutsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.layouts, value.layoutsCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.input.ActionSources";

    ActionSourcesClient() = default;
    explicit ActionSourcesClient(HaylenObject object) noexcept : table(static_cast<const HaylenInputActionSourcesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(const ActionSourcesClient::Description& description, ActionSourceClient source, HaylenOwner owner) const {
        const HaylenInputActionSourcesDescription descriptionValue = ActionSourcesClient::Description::toC(description);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, &descriptionValue, source.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle source) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, source, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenInputActionSourcesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
