#pragma once

#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu {

// Runs the calls of a plugin that reach the objects of the graphics API of a device.
class NativeCalls final {
  public:
    // Answers the rules of the device that the plugin broke with the results of the contract, `stale` for an image or a buffer that is gone and `invalid` for a scope out of its place, while every other failure of the device keeps its own sentence.
    template <typename Call> static decltype(auto) run(Call&& call) {
        try {
            return std::forward<Call>(call)();
        } catch (const ContractError& error) {
            if (error.getRule() == ContractError::Rule::MissingObject) {
                throw core::ContractError(HAYLEN_RESULT_STALE, std::string(kStale));
            }

            if (error.getRule() == ContractError::Rule::NativeScope) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, std::string(kInvalid));
            }

            throw;
        }
    }

  private:
    static constexpr std::string_view kStale = "The image or the buffer that the native call names is gone. Name an image or a buffer that the engine handed the plugin and that still exists.";
    static constexpr std::string_view kInvalid = "The native scope breaks the rules of the GPU device. A scope begins between passes or inside a pass, outside a bundle, a compute pass and another scope, names each image or buffer once and none inside a pass, and ends once with each of its uses.";
};

} // namespace haylen::gpu
