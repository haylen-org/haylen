#pragma once

#include <windows.h>

#include <stdexcept>
#include <string>

namespace haylen::gpu::direct3d {

// A call of Direct3D or DXGI that failed, with its result, which tells the device whether the GPU went away.
class CallFailure final : public std::runtime_error {
  public:
    CallFailure(HRESULT failed, const std::string& message) : std::runtime_error(message), result(failed) {}

    [[nodiscard]] HRESULT getResult() const noexcept {
        return result;
    }

  private:
    HRESULT result;
};

} // namespace haylen::gpu::direct3d
