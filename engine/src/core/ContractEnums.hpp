#pragma once

#include <cstdint>
#include <format>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumNames.hpp"

namespace haylen::core {

// Converts the values of the enums of the contract, which a plugin of any language may hand over as any number, into the enums of the engine that share their names.
class ContractEnums final {
  public:
    // Returns a value that the contract names as it is, and throws `ContractError` with `HAYLEN_RESULT_UNSUPPORTED` for any other number, with a sentence that names what the value picks, such as `blend`.
    template <typename Value> [[nodiscard]] static Value check(Value value, std::string_view what) {
        if (!EnumNames<Value>::indexOf(value)) {
            throw ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("The {} {} is none that the engine has.", what, static_cast<std::uint32_t>(value)));
        }

        return value;
    }

    // Returns the value of the enum of the engine whose name the value of the contract has, and throws as `check` does for a number that the contract does not name.
    template <typename Target, typename Value> [[nodiscard]] static Target convert(Value value, std::string_view what) {
        return EnumNames<Target>::fromName(EnumNames<Value>::name(check(value, what))).value();
    }
};

} // namespace haylen::core
