#pragma once

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The check of the description of a sampler against the contract and the capabilities of a device, which every device runs before it makes a sampler: anisotropy within the device, with linear filters in every direction as WebGPU needs, levels of detail in order with a bias within the device, and border colors only on a device that reads them.
class SamplerRules final {
  public:
    // What a device keeps of the description of a sampler to check the slots that the sampler is bound to.
    struct Description {
        bool comparison = false;
        bool filters = false;
    };

    SamplerRules() = delete;

    // Throws `ContractError` of the rule `Sampler` for a description that breaks the contract or reaches past the capabilities, and returns what a device keeps of it.
    [[nodiscard]] static Description check(const Device::SamplerDesc& desc, const Device::Capabilities& capabilities);

    // Throws `ContractError` of the rule `Bindings` for a sampler bound to a slot of another type: a comparison sampler to a slot that does not compare or the reverse, and a sampler that filters to a slot that does not filter.
    static void checkBound(const Description& sampler, Device::SamplerType slot);

  private:
    [[nodiscard]] static bool readsBorder(const Device::SamplerDesc& desc) noexcept;
};

} // namespace haylen::gpu
