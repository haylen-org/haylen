#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <utility>
#include <vector>

#include <volk.h>

#include "gpu/ResourceSets.hpp"
#include "gpu/vulkan/Retired.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::vulkan {

class Context;

// The descriptor sets of a device, which outlive the frames that use them. A set of storage buffers, textures and samplers is made once for each layout and each choice of buffers, images and samplers, so a frame that binds what the frame before it bound writes no descriptor, and it goes at the end of the frame that destroys one of its buffers, images or samplers or, past a bound, when no frame used it for a while. A set of uniform blocks points each block at its buffer, a chunk of the uniform arena or a uniform buffer of the bindings, with the size of the block, since programs of one layout may hold blocks of other sizes, and each draw passes the offsets of its blocks as dynamic offsets. It goes once one of its buffers goes.
class DescriptorCache final {
  private:
    struct Set {
        VkDescriptorPool pool = VK_NULL_HANDLE;
        VkDescriptorSet set = VK_NULL_HANDLE;
    };

  public:
    // The layout, the resources and the mip levels that a set of storage buffers, textures and samplers holds.
    using ResourceKey = ResourceSets<Set>::Key;

    // How many sets of textures and samplers stay once frames no longer use them.
    static constexpr std::size_t kMaxResourceSets = 4096;

    struct UniformBlock {
        std::uint32_t binding = 0;
        std::uint32_t size = 0;

        friend bool operator==(const UniformBlock&, const UniformBlock&) = default;
    };

    DescriptorCache(const Context& owner, Retired::Queue& releases) noexcept : context(owner), releaseQueue(releases) {}
    ~DescriptorCache();
    DescriptorCache(const DescriptorCache&) = delete;
    DescriptorCache& operator=(const DescriptorCache&) = delete;

    // The set of the key that the frame of the serial uses, or null when the cache has none.
    [[nodiscard]] VkDescriptorSet findResourceSet(const ResourceKey& key, std::uint64_t serial);

    // Makes the set of the key, whose layout it follows, with the writes, whose destination set it fills in.
    [[nodiscard]] VkDescriptorSet addResourceSet(VkDescriptorSetLayout layout, const ResourceKey& key, std::span<VkWriteDescriptorSet> writes, std::uint64_t serial);

    // The set that points each block at the buffer of the same index.
    [[nodiscard]] VkDescriptorSet getUniformSet(VkDescriptorSetLayout layout, std::span<const UniformBlock> blocks, std::span<const VkBuffer> buffers);

    // Mark a storage buffer, an image or a sampler that is destroyed, whose sets go with the next `collect`.
    void forgetStorageBuffer(std::uint64_t id) noexcept;
    void forgetImage(std::uint64_t id) noexcept;
    void forgetSampler(std::uint64_t id) noexcept;

    // Lets go of the sets that hold what was destroyed, once the frames up to the serial finished.
    void collect(std::uint64_t serial);

    // Lets go of the sets of uniform blocks that point at a buffer that goes, once the frames up to the serial finished, and at once for the lookups, so a buffer that takes its handle later never finds them.
    void forgetUniformBuffer(VkBuffer buffer, std::uint64_t serial) noexcept;

    // Frees the sets that no unfinished frame uses while the cache holds more than its bound.
    void trim(std::uint64_t completed);

    // The sets that the cache holds and the sets that its pools hold room for.
    [[nodiscard]] int getSetCount() const noexcept {
        return static_cast<int>(resourceSets.size() + uniformSets.size());
    }

    [[nodiscard]] int getSetCapacity() const noexcept {
        return static_cast<int>(pools.size() * kSetsPerPool);
    }

  private:
    static constexpr std::uint32_t kSetsPerPool = 256;

    struct UniformKey {
        std::uint64_t layout = 0;
        std::array<std::uint64_t, Device::kMaxBlocks> buffers{};
        std::array<VkDeviceSize, Device::kMaxBlocks> ranges{};

        friend auto operator<=>(const UniformKey&, const UniformKey&) = default;
    };

    [[nodiscard]] std::pair<VkDescriptorPool, VkDescriptorSet> allocate(VkDescriptorSetLayout layout);
    [[nodiscard]] VkDescriptorPool makePool() const;

    const Context& context;
    Retired::Queue& releaseQueue;
    std::vector<VkDescriptorPool> pools;
    ResourceSets<Set> resourceSets;
    std::map<UniformKey, Set> uniformSets;
};

} // namespace haylen::gpu::vulkan
