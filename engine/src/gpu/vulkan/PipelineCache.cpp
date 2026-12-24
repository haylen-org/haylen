#include "gpu/vulkan/PipelineCache.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <string>
#include <utility>

#include "gpu/vulkan/Context.hpp"
#include "haylen/core/Hex.hpp"
#include "haylen/core/SerialQueue.hpp"

namespace haylen::gpu::vulkan {

PipelineCache::PipelineCache(const Context& owner, const std::optional<PipelineFile::Location>& location) : context(&owner), file(location, describe(owner)) {
    const std::vector<std::byte> bytes = file.read();
    const VkPipelineCacheCreateInfo info{.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO, .pNext = nullptr, .flags = 0, .initialDataSize = bytes.size(), .pInitialData = bytes.empty() ? nullptr : bytes.data()};
    Context::check(context->getFunctions().vkCreatePipelineCache(context->getDevice(), &info, nullptr, &cache), "make its pipeline cache");
}

PipelineCache::~PipelineCache() {
    close();
    context->getFunctions().vkDestroyPipelineCache(context->getDevice(), cache, nullptr);
}

// The driver changes the identifier of its caches whenever it reads the ones of another version no more.
PipelineFile::Driver PipelineCache::describe(const Context& context) {
    const VkPhysicalDeviceProperties& properties = context.getProperties();
    std::string version = std::format("{:08x}-", properties.driverVersion) + core::Hex::encode(properties.pipelineCacheUUID);
    return {.api = Api::Vulkan, .adapter = std::format("{:08x}-{:08x}", properties.vendorID, properties.deviceID), .version = std::move(version)};
}

void PipelineCache::record(VkResult result, const VkPipelineCreationFeedback& feedback) noexcept {
    if (result != VK_SUCCESS) {
        return;
    }

    constexpr VkPipelineCreationFeedbackFlags kRestored = VK_PIPELINE_CREATION_FEEDBACK_VALID_BIT | VK_PIPELINE_CREATION_FEEDBACK_APPLICATION_PIPELINE_CACHE_HIT_BIT;
    tally.record((feedback.flags & kRestored) == kRestored);
}

VkResult PipelineCache::make(VkGraphicsPipelineCreateInfo info, VkPipeline& pipeline) {
    VkPipelineCreationFeedback feedback{};
    std::array<VkPipelineCreationFeedback, 2> stages{};
    const VkPipelineCreationFeedbackCreateInfo described{.sType = VK_STRUCTURE_TYPE_PIPELINE_CREATION_FEEDBACK_CREATE_INFO, .pNext = info.pNext, .pPipelineCreationFeedback = &feedback, .pipelineStageCreationFeedbackCount = info.stageCount, .pPipelineStageCreationFeedbacks = stages.data()};
    if (context->hasPipelineFeedback()) {
        info.pNext = &described;
    }

    const VkResult result = context->getFunctions().vkCreateGraphicsPipelines(context->getDevice(), cache, 1, &info, nullptr, &pipeline);
    record(result, feedback);
    return result;
}

VkResult PipelineCache::make(VkComputePipelineCreateInfo info, VkPipeline& pipeline) {
    VkPipelineCreationFeedback feedback{};
    VkPipelineCreationFeedback stage{};
    const VkPipelineCreationFeedbackCreateInfo described{.sType = VK_STRUCTURE_TYPE_PIPELINE_CREATION_FEEDBACK_CREATE_INFO, .pNext = info.pNext, .pPipelineCreationFeedback = &feedback, .pipelineStageCreationFeedbackCount = 1, .pPipelineStageCreationFeedbacks = &stage};
    if (context->hasPipelineFeedback()) {
        info.pNext = &described;
    }

    const VkResult result = context->getFunctions().vkCreateComputePipelines(context->getDevice(), cache, 1, &info, nullptr, &pipeline);
    record(result, feedback);
    return result;
}

// A pipeline that another thread adds between the two calls makes the cache larger than its room, and the driver then gives a part of it, which the next write completes.
std::vector<std::byte> PipelineCache::getData() const {
    const auto read = context->getFunctions().vkGetPipelineCacheData;
    std::size_t size = 0;
    if (read(context->getDevice(), cache, &size, nullptr) != VK_SUCCESS || size == 0) {
        return {};
    }

    std::vector<std::byte> bytes(size);
    const VkResult result = read(context->getDevice(), cache, &size, bytes.data());
    if (result != VK_SUCCESS && result != VK_INCOMPLETE) {
        return {};
    }

    bytes.resize(size);
    return holdsPipelines(bytes) ? bytes : std::vector<std::byte>{};
}

// Every cache starts with a header that begins with its own size, and a driver that keeps no pipelines, such as lavapipe, hands over that header alone.
bool PipelineCache::holdsPipelines(std::span<const std::byte> bytes) noexcept {
    std::uint32_t header = 0;
    if (bytes.size() < sizeof(header)) {
        return false;
    }

    std::memcpy(&header, bytes.data(), sizeof(header));
    return bytes.size() > header;
}

void PipelineCache::keep(core::SerialQueue& queue) {
    const std::uint64_t compiled = tally.getCounts().compiled;
    if (compiled == kept) {
        return;
    }

    kept = compiled;
    file.write(queue, [this] { return getData(); });
}

void PipelineCache::close() noexcept {
    file.close();
}

} // namespace haylen::gpu::vulkan
