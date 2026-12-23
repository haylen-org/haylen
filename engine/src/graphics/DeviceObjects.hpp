#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/ContentCopy.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::graphics {

// The descriptions of the objects that the graphics device made on the GPU device, by their handles, with everything they point to, so the device that replaces a lost one takes every object again under the handle it had, and nothing that holds a handle changes. An object that names a copy of its content comes back with it, and every other one comes back empty, with zeros where its kind takes its content as it is made.
class DeviceObjects final {
  public:
    explicit DeviceObjects(core::JobSystem& workers) noexcept : jobs(workers) {}

    void keep(gpu::Device::Image image, const gpu::Device::ImageDesc& desc, bool copies);
    void keep(gpu::Device::Image view, const gpu::Device::ViewDesc& desc);
    void keep(gpu::Device::Buffer buffer, const gpu::Device::BufferDesc& desc, bool copies);
    void keep(gpu::Device::Sampler sampler, const gpu::Device::SamplerDesc& desc);
    void keep(gpu::Device::Pipeline pipeline, const gpu::Device::PipelineDesc& desc);
    void keep(gpu::Device::Pipeline pipeline, const gpu::Device::ComputePipelineDesc& desc);
    void keep(gpu::Device::QuerySet queries, const gpu::Device::QuerySetDesc& desc);

    // Notes that the GPU writes an image, and tells the number of its last write, which grows with every write of the device and is 0 for an image that the GPU never wrote.
    void noteWrite(gpu::Device::Image image);
    [[nodiscard]] std::uint64_t getLastWrite(gpu::Device::Image image) const noexcept;

    void forget(gpu::Device::Image image) noexcept;
    void forget(gpu::Device::Buffer buffer) noexcept;
    void forget(gpu::Device::Sampler sampler) noexcept;
    void forget(gpu::Device::Pipeline pipeline) noexcept;
    void forget(gpu::Device::QuerySet queries) noexcept;

    // Makes every object but the pipelines on a device that made none yet, and then the pipelines of the programs that the device has again, by the ids of their handles. A view of an image that its owner made or imported by itself, and a pipeline of such a program, waits for that owner.
    void restoreResources(gpu::Device& gpu) const;
    void restorePipelines(gpu::Device& gpu, const std::unordered_set<std::uint64_t>& programs) const;

  private:
    // The spans and the names of the descriptions point nowhere, since each record holds what they pointed to.
    struct ImageRecord {
        gpu::Device::ImageDesc desc;
        std::string label;
        std::optional<ContentCopy> content;
    };

    struct ViewRecord {
        gpu::Device::ViewDesc desc;
        std::string label;
    };

    struct BufferRecord {
        gpu::Device::BufferDesc desc;
        std::string label;
        std::optional<ContentCopy> content;
    };

    struct SamplerRecord {
        gpu::Device::SamplerDesc desc;
        std::string label;
    };

    struct PipelineRecord {
        gpu::Device::PipelineDesc desc;
        std::vector<gpu::Device::VertexBufferLayout> buffers;
        std::vector<gpu::Device::VertexAttribute> attributes;
        std::vector<gpu::Device::ColorTarget> colors;
        std::string label;
    };

    struct ComputePipelineRecord {
        gpu::Device::ComputePipelineDesc desc;
        std::string label;
    };

    struct QuerySetRecord {
        gpu::Device::QuerySetDesc desc;
        std::string label;
    };

    // Throws `ContractError` of the rule `KeptHandle` for the empty handle, under which nothing could come back.
    template <typename Record> static void add(std::unordered_map<std::uint64_t, Record>& records, std::uint64_t id, Record record);

    static void restore(gpu::Device& gpu, std::uint64_t id, const ImageRecord& record);
    static void restore(gpu::Device& gpu, std::uint64_t id, const BufferRecord& record);

    core::JobSystem& jobs;
    std::unordered_map<std::uint64_t, ImageRecord> images;
    std::unordered_map<std::uint64_t, ViewRecord> views;
    std::unordered_map<std::uint64_t, BufferRecord> buffers;
    std::unordered_map<std::uint64_t, SamplerRecord> samplers;
    std::unordered_map<std::uint64_t, PipelineRecord> pipelines;
    std::unordered_map<std::uint64_t, ComputePipelineRecord> computePipelines;
    std::unordered_map<std::uint64_t, QuerySetRecord> querySets;

    // The number of the last write of each image that the GPU wrote, those that their owner made outside the device among them.
    std::unordered_map<std::uint64_t, std::uint64_t> lastWrites;
    std::uint64_t writes = 0;
};

} // namespace haylen::graphics
