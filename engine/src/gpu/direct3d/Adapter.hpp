#pragma once

#include <d3dcommon.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/DeviceRequestList.hpp"
#include "haylen/gpu/DeviceOptions.hpp"

namespace haylen::gpu::direct3d {

// The DXGI factory and the GPUs that the devices of Direct3D 11 and 12 start on.
class Adapter final {
  public:
    // Makes the factory, with the debug layer of DXGI when `validation` is on and Windows has its Graphics Tools.
    [[nodiscard]] static Microsoft::WRL::ComPtr<IDXGIFactory6> createFactory(bool validation);

    // The GPUs to try in turn: the hardware ones from the most powerful, or from the one that uses the least power, then the software rasterizer of Windows, WARP.
    [[nodiscard]] static std::vector<Microsoft::WRL::ComPtr<IDXGIAdapter1>> list(IDXGIFactory6& factory, bool lowPower);

    // The GPUs that the options and the requests of a device ask for in the order to try them: the GPU that the requests name alone, WARP alone when the options ask for software, and every GPU otherwise. Throws `std::runtime_error` when the GPU of the requests is not on the machine.
    [[nodiscard]] static std::vector<Microsoft::WRL::ComPtr<IDXGIAdapter1>> choose(IDXGIFactory6& factory, const DeviceOptions& options, DeviceRequestList& requests);

    // The oldest feature level that a device takes: the oldest of the device, or the newer one that the required requests take.
    [[nodiscard]] static D3D_FEATURE_LEVEL getOldestLevel(const DeviceRequestList& requests, D3D_FEATURE_LEVEL oldest) noexcept;

    // Refuses every request that takes a newer feature level than the one that the device of the API reached.
    static void checkLevel(DeviceRequestList& requests, D3D_FEATURE_LEVEL reached, std::string_view api);

    // WARP alone, which runs where no GPU does and draws the same pixels on every machine. Throws `std::runtime_error` when Windows lacks it.
    [[nodiscard]] static Microsoft::WRL::ComPtr<IDXGIAdapter1> getSoftware(IDXGIFactory6& factory);

    [[nodiscard]] static std::string getName(IDXGIAdapter1& adapter);

    // The LUID of the adapter, its `LowPart` in the low 32 bits and its `HighPart` in the high 32 bits, as `gpu::NativeHandles::adapter` holds it.
    [[nodiscard]] static std::uint64_t getLuid(IDXGIAdapter1& adapter);

    // Whether the display shows frames as soon as they are presented without waiting for its refresh, which a swapchain without vertical sync uses.
    [[nodiscard]] static bool canTear(IDXGIFactory6& factory) noexcept;
};

} // namespace haylen::gpu::direct3d
