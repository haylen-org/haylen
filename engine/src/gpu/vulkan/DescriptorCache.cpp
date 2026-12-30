#include "gpu/vulkan/DescriptorCache.hpp"

#include <algorithm>
#include <array>

#include "gpu/vulkan/Context.hpp"

namespace haylen::gpu::vulkan {

DescriptorCache::~DescriptorCache() {
    for (VkDescriptorPool pool : pools) {
        context.getFunctions().vkDestroyDescriptorPool(context.getDevice(), pool, nullptr);
    }
}

VkDescriptorSet DescriptorCache::findResourceSet(const ResourceKey& key, std::uint64_t serial) {
    const Set* found = resourceSets.find(key, serial);
    return found != nullptr ? found->set : VK_NULL_HANDLE;
}

VkDescriptorSet DescriptorCache::addResourceSet(VkDescriptorSetLayout layout, const ResourceKey& key, std::span<VkWriteDescriptorSet> writes, std::uint64_t serial) {
    Retired::Queue::Hold room = releaseQueue.hold();
    const auto [pool, set] = allocate(layout);
    for (VkWriteDescriptorSet& write : writes) {
        write.dstSet = set;
    }

    context.getFunctions().vkUpdateDescriptorSets(context.getDevice(), static_cast<std::uint32_t>(writes.size()), writes.data(), 0, nullptr);
    try {
        resourceSets.add(key, {.pool = pool, .set = set}, serial);
        room.keep();
        return set;
    } catch (...) {
        context.getFunctions().vkFreeDescriptorSets(context.getDevice(), pool, 1, &set);
        throw;
    }
}

VkDescriptorSet DescriptorCache::getUniformSet(VkDescriptorSetLayout layout, std::span<const UniformBlock> blocks, std::span<const VkBuffer> buffers) {
    UniformKey key{.layout = Context::toHandle(layout)};
    for (std::size_t index = 0; index < blocks.size(); ++index) {
        key.buffers[index] = Context::toHandle(buffers[index]);
        key.ranges[index] = blocks[index].size;
    }

    if (const auto found = uniformSets.find(key); found != uniformSets.end()) {
        return found->second.set;
    }

    Retired::Queue::Hold room = releaseQueue.hold();
    const auto [pool, set] = allocate(layout);
    std::array<VkDescriptorBufferInfo, Device::kMaxBlocks> infos{};
    std::array<VkWriteDescriptorSet, Device::kMaxBlocks> writes{};
    for (std::size_t index = 0; index < blocks.size(); ++index) {
        infos[index] = {.buffer = buffers[index], .offset = 0, .range = blocks[index].size};
        writes[index] = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .pNext = nullptr, .dstSet = set, .dstBinding = blocks[index].binding, .dstArrayElement = 0, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .pImageInfo = nullptr, .pBufferInfo = &infos[index], .pTexelBufferView = nullptr};
    }

    context.getFunctions().vkUpdateDescriptorSets(context.getDevice(), static_cast<std::uint32_t>(blocks.size()), writes.data(), 0, nullptr);
    try {
        uniformSets.emplace(key, Set{.pool = pool, .set = set});
        room.keep();
        return set;
    } catch (...) {
        context.getFunctions().vkFreeDescriptorSets(context.getDevice(), pool, 1, &set);
        throw;
    }
}

void DescriptorCache::forgetStorageBuffer(std::uint64_t id) noexcept {
    resourceSets.forget(ResourceSets<Set>::Kind::Buffer, id);
}

void DescriptorCache::forgetImage(std::uint64_t id) noexcept {
    resourceSets.forget(ResourceSets<Set>::Kind::Image, id);
}

void DescriptorCache::forgetSampler(std::uint64_t id) noexcept {
    resourceSets.forget(ResourceSets<Set>::Kind::Sampler, id);
}

void DescriptorCache::collect(std::uint64_t serial) {
    resourceSets.collect([this, serial](const Set& set) { releaseQueue.retire(Retired::DescriptorSet{.pool = set.pool, .set = set.set}, serial); });
}

void DescriptorCache::forgetUniformBuffer(VkBuffer buffer, std::uint64_t serial) noexcept {
    const std::uint64_t handle = Context::toHandle(buffer);
    for (auto entry = uniformSets.begin(); entry != uniformSets.end();) {
        if (std::ranges::find(entry->first.buffers, handle) == entry->first.buffers.end()) {
            ++entry;
            continue;
        }

        releaseQueue.retire(Retired::DescriptorSet{.pool = entry->second.pool, .set = entry->second.set}, serial);
        entry = uniformSets.erase(entry);
    }
}

void DescriptorCache::trim(std::uint64_t completed) {
    if (resourceSets.size() <= kMaxResourceSets) {
        return;
    }

    // clang-format off
    resourceSets.releaseUnused([completed](std::uint64_t used) { return used <= completed; }, [this](const Set& set) {
        context.getFunctions().vkFreeDescriptorSets(context.getDevice(), set.pool, 1, &set.set);
        releaseQueue.forgo();
    });
    // clang-format on
}

// Freed sets go back to their pools, so every pool is tried before a new one is made.
std::pair<VkDescriptorPool, VkDescriptorSet> DescriptorCache::allocate(VkDescriptorSetLayout layout) {
    VkDescriptorSetAllocateInfo info{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .pNext = nullptr, .descriptorPool = VK_NULL_HANDLE, .descriptorSetCount = 1, .pSetLayouts = &layout};
    VkDescriptorSet set = VK_NULL_HANDLE;
    for (auto pool = pools.rbegin(); pool != pools.rend(); ++pool) {
        info.descriptorPool = *pool;
        const VkResult result = context.getFunctions().vkAllocateDescriptorSets(context.getDevice(), &info, &set);
        if (result == VK_SUCCESS) {
            return {*pool, set};
        }

        if (result != VK_ERROR_OUT_OF_POOL_MEMORY && result != VK_ERROR_FRAGMENTED_POOL) {
            Context::check(result, "allocate a descriptor set");
        }
    }

    pools.push_back(makePool());
    info.descriptorPool = pools.back();
    Context::check(context.getFunctions().vkAllocateDescriptorSets(context.getDevice(), &info, &set), "allocate a descriptor set");
    return {pools.back(), set};
}

VkDescriptorPool DescriptorCache::makePool() const {
    const std::array<VkDescriptorPoolSize, 6> sizes{{
        {.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .descriptorCount = kSetsPerPool * 2},
        {.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = kSetsPerPool * 2},
        {.type = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .descriptorCount = kSetsPerPool * 4},
        {.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = kSetsPerPool},
        {.type = VK_DESCRIPTOR_TYPE_SAMPLER, .descriptorCount = kSetsPerPool * 4},
        {.type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .descriptorCount = kSetsPerPool},
    }};
    const VkDescriptorPoolCreateInfo info{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .pNext = nullptr, .flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT, .maxSets = kSetsPerPool, .poolSizeCount = static_cast<std::uint32_t>(sizes.size()), .pPoolSizes = sizes.data()};
    VkDescriptorPool pool = VK_NULL_HANDLE;
    Context::check(context.getFunctions().vkCreateDescriptorPool(context.getDevice(), &info, nullptr, &pool), "make a descriptor pool");
    return pool;
}

} // namespace haylen::gpu::vulkan
