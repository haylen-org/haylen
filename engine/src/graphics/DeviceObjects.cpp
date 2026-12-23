#include "graphics/DeviceObjects.hpp"

#include <algorithm>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <utility>

#include "gpu/ImageInfo.hpp"

namespace haylen::graphics {

template <typename Record> void DeviceObjects::add(std::unordered_map<std::uint64_t, Record>& records, std::uint64_t id, Record record) {
    if (id == 0) {
        throw std::logic_error("The graphics device made an object without a handle. Report this to whoever made the device.");
    }

    records.insert_or_assign(id, std::move(record));
}

void DeviceObjects::keep(gpu::Device::Image image, const gpu::Device::ImageDesc& desc, bool copies) {
    ImageRecord record{.desc = desc, .label = std::string(desc.label), .content = {}, .lastWrite = 0};
    if (copies && !desc.levels.empty()) {
        record.content.emplace(desc.levels, jobs);
    }

    record.desc.levels = {};
    record.desc.label = {};
    add(images, image.id, std::move(record));
}

void DeviceObjects::keep(gpu::Device::Image view, const gpu::Device::ViewDesc& desc) {
    ViewRecord record{.desc = desc, .label = std::string(desc.label)};
    record.desc.label = {};
    add(views, view.id, std::move(record));
}

// Only a buffer that never changes keeps a copy, since the bytes that another one was made with are not what it holds later.
void DeviceObjects::keep(gpu::Device::Buffer buffer, const gpu::Device::BufferDesc& desc, bool copies) {
    BufferRecord record{.desc = desc, .label = std::string(desc.label), .content = {}};
    if (copies && desc.update == gpu::Device::BufferUpdate::Immutable) {
        record.content.emplace(std::span(&desc.data, 1), jobs);
    }

    record.desc.size = std::max(desc.size, desc.data.size());
    record.desc.data = {};
    record.desc.label = {};
    add(buffers, buffer.id, std::move(record));
}

void DeviceObjects::keep(gpu::Device::Sampler sampler, const gpu::Device::SamplerDesc& desc) {
    SamplerRecord record{.desc = desc, .label = std::string(desc.label)};
    record.desc.label = {};
    add(samplers, sampler.id, std::move(record));
}

void DeviceObjects::keep(gpu::Device::Pipeline pipeline, const gpu::Device::PipelineDesc& desc) {
    PipelineRecord record{
        .desc = desc,
        .buffers = {desc.buffers.begin(), desc.buffers.end()},
        .attributes = {desc.attributes.begin(), desc.attributes.end()},
        .colors = {desc.colors.begin(), desc.colors.end()},
        .label = std::string(desc.label),
    };
    record.desc.buffers = {};
    record.desc.attributes = {};
    record.desc.colors = {};
    record.desc.label = {};
    add(pipelines, pipeline.id, std::move(record));
}

void DeviceObjects::keep(gpu::Device::Pipeline pipeline, const gpu::Device::ComputePipelineDesc& desc) {
    ComputePipelineRecord record{.desc = desc, .label = std::string(desc.label)};
    record.desc.label = {};
    add(computePipelines, pipeline.id, std::move(record));
}

void DeviceObjects::keep(gpu::Device::QuerySet queries, const gpu::Device::QuerySetDesc& desc) {
    QuerySetRecord record{.desc = desc, .label = std::string(desc.label)};
    record.desc.label = {};
    add(querySets, queries.id, std::move(record));
}

void DeviceObjects::noteWrite(gpu::Device::Image image) noexcept {
    const auto found = images.find(image.id);
    if (found != images.end()) {
        found->second.lastWrite = ++writes;
    }
}

std::uint64_t DeviceObjects::getLastWrite(gpu::Device::Image image) const noexcept {
    const auto found = images.find(image.id);
    return found != images.end() ? found->second.lastWrite : 0;
}

void DeviceObjects::forget(gpu::Device::Image image) noexcept {
    if (images.erase(image.id) == 0) {
        views.erase(image.id);
    }
}

void DeviceObjects::forget(gpu::Device::Buffer buffer) noexcept {
    buffers.erase(buffer.id);
}

void DeviceObjects::forget(gpu::Device::Sampler sampler) noexcept {
    samplers.erase(sampler.id);
}

void DeviceObjects::forget(gpu::Device::Pipeline pipeline) noexcept {
    if (pipelines.erase(pipeline.id) == 0) {
        computePipelines.erase(pipeline.id);
    }
}

void DeviceObjects::forget(gpu::Device::QuerySet queries) noexcept {
    querySets.erase(queries.id);
}

// The views come after the images that they show.
void DeviceObjects::restoreResources(gpu::Device& gpu) const {
    for (const auto& [id, record] : samplers) {
        gpu::Device::SamplerDesc desc = record.desc;
        desc.label = record.label;
        desc.kept = {id};
        static_cast<void>(gpu.makeSampler(desc));
    }

    for (const auto& [id, record] : images) {
        restore(gpu, id, record);
    }

    for (const auto& [id, record] : views) {
        if (!images.contains(record.desc.image.id)) {
            continue;
        }

        gpu::Device::ViewDesc desc = record.desc;
        desc.label = record.label;
        desc.kept = {id};
        static_cast<void>(gpu.makeView(desc));
    }

    for (const auto& [id, record] : buffers) {
        restore(gpu, id, record);
    }

    for (const auto& [id, record] : querySets) {
        gpu::Device::QuerySetDesc desc = record.desc;
        desc.label = record.label;
        desc.kept = {id};
        static_cast<void>(gpu.makeQuerySet(desc));
    }
}

void DeviceObjects::restore(gpu::Device& gpu, std::uint64_t id, const ImageRecord& record) {
    gpu::Device::ImageDesc desc = record.desc;
    desc.label = record.label;
    desc.kept = {id};
    if (desc.kind != gpu::Device::ImageKind::Texture) {
        static_cast<void>(gpu.makeImage(desc));
        return;
    }

    std::vector<std::size_t> sizes;
    std::size_t total = 0;
    for (int level = 0; level < desc.mipLevels; ++level) {
        sizes.push_back(gpu::ImageInfo::getLevelBytes(desc, level));
        total += sizes.back();
    }

    const std::vector<std::byte> bytes = record.content ? record.content->read() : std::vector<std::byte>(total);
    std::vector<std::span<const std::byte>> levels;
    std::span<const std::byte> rest(bytes);
    for (const std::size_t size : sizes) {
        levels.push_back(rest.first(size));
        rest = rest.subspan(size);
    }

    desc.levels = levels;
    static_cast<void>(gpu.makeImage(desc));
}

void DeviceObjects::restore(gpu::Device& gpu, std::uint64_t id, const BufferRecord& record) {
    gpu::Device::BufferDesc desc = record.desc;
    desc.label = record.label;
    desc.kept = {id};
    std::vector<std::byte> bytes;
    if (record.content) {
        bytes = record.content->read();
    } else if (desc.update != gpu::Device::BufferUpdate::Stream) {
        bytes.resize(desc.size);
    }

    desc.data = bytes;
    static_cast<void>(gpu.makeBuffer(desc));
}

void DeviceObjects::restorePipelines(gpu::Device& gpu, const std::unordered_set<std::uint64_t>& programs) const {
    for (const auto& [id, record] : pipelines) {
        if (!programs.contains(record.desc.program.id)) {
            continue;
        }

        gpu::Device::PipelineDesc desc = record.desc;
        desc.buffers = record.buffers;
        desc.attributes = record.attributes;
        desc.colors = record.colors;
        desc.label = record.label;
        desc.kept = {id};
        static_cast<void>(gpu.makePipeline(desc));
    }

    for (const auto& [id, record] : computePipelines) {
        if (!programs.contains(record.desc.program.id)) {
            continue;
        }

        gpu::Device::ComputePipelineDesc desc = record.desc;
        desc.label = record.label;
        desc.kept = {id};
        static_cast<void>(gpu.makeComputePipeline(desc));
    }
}

} // namespace haylen::graphics
