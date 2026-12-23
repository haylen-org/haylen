#pragma once

#include <algorithm>
#include <cstdint>
#include <format>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"

namespace haylen::core {

// Reads the structs that plugins chain to the structs of a call through `next`, such as the settings that a plugin adds to the options of a service that it does not own. A provider reads the chained structs it knows, skips the others, and fails a call that chains a struct it does not know whose writer marks it as required.
class ContractChain final {
  public:
    // Returns the first struct of the type in the chain, as its C form, or null.
    template <typename CForm> [[nodiscard]] static const CForm* find(const HaylenStruct* next, std::uint64_t type) noexcept {
        for (const HaylenStruct* current = next; current != nullptr; current = current->next) {
            if (current->type == type) {
                // The header is the first member of every struct of the contract, so the pointer to the header is the pointer to the struct.
                return reinterpret_cast<const CForm*>(current);
            }
        }

        return nullptr;
    }

    // Throws `ContractError` with `HAYLEN_RESULT_UNSUPPORTED` for the first struct of the chain that its writer marks as required and whose type is not among the known ones, naming the call of the service.
    static void requireKnown(const HaylenStruct* next, std::span<const std::uint64_t> known, std::string_view service, std::string_view function) {
        for (const HaylenStruct* current = next; current != nullptr; current = current->next) {
            const bool required = (current->flags & HAYLEN_STRUCT_REQUIRED) != 0;
            if (required && std::ranges::find(known, current->type) == known.end()) {
                throw ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("The call \"{}\" of the service \"{}\" received a struct of the type {:016X} that the plugin which wrote it requires, and the provider of the service does not read it. Update the plugin that provides the service, or chain the struct without \"HAYLEN_STRUCT_REQUIRED\".", function, service, current->type));
            }
        }
    }
};

} // namespace haylen::core
