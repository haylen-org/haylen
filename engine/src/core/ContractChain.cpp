#include "haylen/core/ContractChain.hpp"

#include <algorithm>
#include <format>

#include "haylen/core/ContractError.hpp"

namespace haylen::core {

void ContractChain::requireKnown(const HaylenStruct* next, std::span<const std::uint64_t> known, std::string_view service, std::string_view function) {
    for (const HaylenStruct* current = next; current != nullptr; current = current->next) {
        const bool required = (current->flags & HAYLEN_STRUCT_REQUIRED) != 0;
        if (required && std::ranges::find(known, current->type) == known.end()) {
            throw ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("The call \"{}\" of the service \"{}\" received a struct of the type {:016X} that the plugin which wrote it requires, and the provider of the service does not read it. Update the plugin that provides the service, or chain the struct without \"HAYLEN_STRUCT_REQUIRED\".", function, service, current->type));
        }
    }
}

} // namespace haylen::core
