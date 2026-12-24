#pragma once

#include <algorithm>
#include <concepts>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/gpu/ContractError.hpp"
#include "haylen/graphics/UnsupportedError.hpp"

namespace haylen::graphics {

// The calls of the services of the contract into the graphics device, whose refusals answer with the result that tells a plugin whether another device would take the same call.
class DeviceCalls final {
  public:
    // Runs the body and returns what it returns. What the device lacks throws `core::ContractError` with `HAYLEN_RESULT_UNSUPPORTED`, and arguments that no device takes with `HAYLEN_RESULT_INVALID`, each with the sentence of the device.
    template <std::invocable Body> static decltype(auto) run(Body&& body) {
        try {
            return std::forward<Body>(body)();
        } catch (const gpu::ContractError&) {
            throw;
        } catch (const UnsupportedError& refusal) {
            throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, refusal.what());
        } catch (const std::logic_error& refusal) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, refusal.what());
        }
    }

    // A count or a size of the contract as the device counts it. A number beyond every device stays beyond every device.
    [[nodiscard]] static constexpr int toInt(std::uint32_t value) noexcept {
        return static_cast<int>(std::min<std::uint32_t>(value, std::numeric_limits<int>::max()));
    }
};

} // namespace haylen::graphics
