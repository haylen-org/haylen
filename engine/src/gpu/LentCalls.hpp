#pragma once

#include <string_view>
#include <utility>

#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu {

// Runs the calls of a plugin on a device of the engine. A call that breaks a rule of the device is a mistake of the plugin, so it fails with the sentence of the rule for its author, as `stale` for an object that is gone and as `invalid` for every other rule, while every other failure of the device keeps its own sentence.
class LentCalls final {
  public:
    template <typename Call> static decltype(auto) run(Call&& call) {
        try {
            return std::forward<Call>(call)();
        } catch (const ContractError& error) {
            refuse(error);
        }
    }

  private:
    // The one table of the sentences, whose switch has no default, so the build fails for a rule without its sentence.
    [[nodiscard]] static std::string_view describe(ContractError::Rule rule) noexcept;
    [[noreturn]] static void refuse(const ContractError& error);
};

} // namespace haylen::gpu
