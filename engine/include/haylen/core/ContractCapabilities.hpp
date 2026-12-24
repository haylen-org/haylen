#pragma once

#include <format>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/ContractError.hpp"

namespace haylen::core {

// Compares the functions that an object of a plugin gives with the capabilities that its backend names, which the generated clients do through `findMismatch` as the object arrives.
class ContractCapabilities final {
  public:
    ContractCapabilities() = delete;

    // A function of a capability and whether the table of the object gives it.
    struct Function {
        std::string_view name;
        bool given = false;
    };

    // A function that the object lacks for a capability that the backend names, or gives for one that it does not name.
    struct Mismatch {
        std::string_view capability;
        std::string_view function;
        bool named = false;
    };

    [[nodiscard]] static std::optional<Mismatch> find(std::string_view capability, bool named, std::initializer_list<Function> functions) noexcept {
        for (const Function& function : functions) {
            if (function.given != named) {
                return Mismatch{.capability = capability, .function = function.name, .named = named};
            }
        }

        return std::nullopt;
    }

    // Throws `ContractError` with `HAYLEN_RESULT_UNSUPPORTED` for a call that needs a capability which the backend does not name, with what the backend lacks as the end of the sentence.
    static void require(bool named, std::string_view backend, std::string_view lacks) {
        if (!named) {
            throw ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("The {} {}.", backend, lacks));
        }
    }

    // Says what to change in a backend, whose object `part` is named by what it is, such as "simulation".
    [[nodiscard]] static std::string describe(std::string_view backend, std::string_view part, const Mismatch& mismatch) {
        if (mismatch.named) {
            return std::format("The {} names the capability \"{}\", and its {} lacks the function \"{}\". Write the function, or leave the capability unnamed.", backend, mismatch.capability, part, mismatch.function);
        }

        return std::format("The {} gives the function \"{}\" in its {} without naming the capability \"{}\". Name the capability, or leave the function out.", backend, mismatch.function, part, mismatch.capability);
    }
};

} // namespace haylen::core
