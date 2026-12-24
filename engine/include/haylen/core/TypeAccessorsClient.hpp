// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `f030c5b9ff4c8f8c6a9418d92ac99a89c574b3d23ec966810119799be2e6c8bd`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {

// The client of the interface `haylen.core.TypeAccessors`, which calls the table of its provider. The accessors of the objects of a type that a plugin registers through `Types.add`, which the engine calls with the object in `target`, such as the inspector that lists a property or a tween that animates it. A property and a method are named by their place in the definition of the type.
class TypeAccessorsClient final {
  public:
    static constexpr std::string_view kName = "haylen.core.TypeAccessors";

    TypeAccessorsClient() = default;
    explicit TypeAccessorsClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreTypeAccessorsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->read == nullptr) {
            return "the function \"read\"";
        }
        if (table->write == nullptr) {
            return "the function \"write\"";
        }
        if (table->invoke == nullptr) {
            return "the function \"invoke\"";
        }
        if (table->isValid == nullptr) {
            return "the function \"isValid\"";
        }
        return {};
    }

    [[nodiscard]] core::Variant read(HaylenInstance target, std::uint32_t property) const {
        HaylenVariant result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->read(self, target, property, &result, failure.getError());
        failure.check(code, kName, "read");
        return core::ContractValues::fromCallVariant(result);
    }

    void write(HaylenInstance target, std::uint32_t property, const core::Variant& value) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->write(self, target, property, core::ContractValues::toCallVariant(value), failure.getError());
        failure.check(code, kName, "write");
    }

    [[nodiscard]] core::Variant invoke(HaylenInstance target, std::uint32_t method, std::span<const HaylenVariant> arguments) const {
        HaylenVariant result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->invoke(self, target, method, arguments.data(), arguments.size(), &result, failure.getError());
        failure.check(code, kName, "invoke");
        return core::ContractValues::fromCallVariant(result);
    }

    [[nodiscard]] bool isValid(HaylenInstance target) const noexcept {
        return table->isValid(self, target);
    }

  private:
    const HaylenCoreTypeAccessorsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
