#pragma once

#include <d3d12.h>
#include <wrl/client.h>

#include <string_view>

#include "gpu/PipelineKey.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::d3d12 {

class PipelineLibrary;

// The passes of two views of Direct3D 12, which draw every draw once for each view into the layer of its view, through the view instancing of pipelines whose vertex stages read `SV_ViewID` of shader model 6.1.
class ViewInstancing final {
  public:
    ViewInstancing() = delete;

    // Whether the driver runs view instancing at any tier, since each tier only tells how much of the work the views share on the GPU.
    [[nodiscard]] static bool isSupported(ID3D12Device& device);

    // Makes the pipeline of the description through the library for the views of a pass, whose layers follow one another from the layer where the attachments start. Throws `std::runtime_error` when the driver refuses it.
    [[nodiscard]] static Microsoft::WRL::ComPtr<ID3D12PipelineState> makePipeline(PipelineLibrary& library, const PipelineKey& key, const D3D12_GRAPHICS_PIPELINE_STATE_DESC& description, std::string_view label);

  private:
    static_assert(Device::kMultiviewViews <= D3D12_MAX_VIEW_INSTANCE_COUNT);
};

} // namespace haylen::gpu::d3d12
