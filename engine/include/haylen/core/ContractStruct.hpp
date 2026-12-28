#pragma once

#include <string>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"

namespace haylen::core {

// Reads the structs that the other side of the plugin contract hands over by a pointer, the arguments of a callback and the items of a sink, whose C type tells nothing of the struct behind them.
class ContractStruct final {
  public:
    // Returns the struct as its form of the C++ layer, such as `EventsClient::Delivery`, which borrows what the C form points to. Throws `ContractError` with `HAYLEN_RESULT_INVALID` for a missing struct and for one of another type, which it never reads past its header.
    template <typename Value> [[nodiscard]] static Value read(const void* value) {
        // The header is the first member of every struct of the contract, so the pointer to the struct is the pointer to its header.
        const auto* header = static_cast<const HaylenStruct*>(value);
        if (header == nullptr || header->type != Value::kType) {
            refuse(Value::kTypeName);
        }

        return Value::fromC(*static_cast<const CForm<Value>*>(value));
    }

  private:
    template <typename Value> using CForm = decltype(Value::toC(std::declval<const Value&>()));

    [[noreturn]] static void refuse(std::string_view expected) {
        throw ContractError(HAYLEN_RESULT_INVALID, "A callback or a sink of the plugin contract takes the struct \"" + std::string(expected) + "\" and received another one. Report it to the author of the plugin that passed it.");
    }
};

} // namespace haylen::core
