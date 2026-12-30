#pragma once

#include <windows.h>

#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/FailureSource.hpp"

namespace haylen::gpu::direct3d {

// A call of Direct3D or DXGI that failed, with its result, which tells the device whether the GPU went away and the caller whether the memory ran out.
class CallFailure final : public std::runtime_error, public core::FailureSource {
  public:
    CallFailure(HRESULT failed, const std::string& message) : std::runtime_error(message), result(failed) {}

    [[nodiscard]] HRESULT getResult() const noexcept {
        return result;
    }

    [[nodiscard]] core::Failure getFailure() const override {
        const std::string_view code = result == E_OUTOFMEMORY ? core::ContractError::getResultName(HAYLEN_RESULT_OUT_OF_MEMORY) : core::Failure::kFailed;
        return {.code = std::string(code), .message = what()};
    }

  private:
    HRESULT result;
};

} // namespace haylen::gpu::direct3d
