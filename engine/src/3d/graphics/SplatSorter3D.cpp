#include "3d/graphics/SplatSorter3D.hpp"

#include <algorithm>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuAlgorithms.hpp"

namespace haylen::graphics3d {

SplatSorter3D::SplatSorter3D(graphics::Device& graphics, const graphics::Shader& shader) : device(graphics), keys(graphics, shader, "splatsort3d_keys"), write(graphics, shader, "splatsort3d_write"), finish(graphics, shader, "splatsort3d_finish") {}

bool SplatSorter3D::sorts(const gpu::Device::Capabilities& capabilities, std::size_t splats) {
    const bool writes = capabilities.maxStorageImages >= 1 && capabilities.getFormat(gpu::Device::PixelFormat::R32Float).storage;
    return !graphics::GpuAlgorithms::getRefusal(capabilities) && writes && capabilities.maxStorageBufferSize >= splats * sizeof(std::uint32_t);
}

// Every program is asked, so all of them compile side by side.
bool SplatSorter3D::isReady(graphics::FrameComposer& composer) const {
    const bool arranges = !device.getGpu().getCapabilities().indirectBuffers || finish.isReady(device);
    const std::array<bool, 3> ready{keys.isReady(device), write.isReady(device), composer.getAlgorithms().isReady()};
    return arranges && ready[0] && ready[1] && ready[2];
}

SplatSorter3D::Order SplatSorter3D::makeOrder(std::size_t splats) const {
    const std::array<std::int32_t, 4> counts{static_cast<std::int32_t>(splats)};
    Order made;
    made.counts = device.createBuffer(std::as_bytes(std::span(counts)), {.usage = {.uniform = true}, .label = "haylen-splatsort3d-counts"});
    made.sight = device.createBuffer(sizeof(SplatKeys3D::Block), {.usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-splatsort3d-sight", .announcesLoss = false});
    if (device.getGpu().getCapabilities().indirectBuffers) {
        made.arguments = device.createBuffer(5 * sizeof(std::uint32_t), {.usage = {.storage = true, .indirect = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-splatsort3d-arguments", .announcesLoss = false});
    }

    return made;
}

graphics::Texture SplatSorter3D::makeImage(std::size_t splats) const {
    return device.createStorageTexture({.width = Splats3D::kImageSize, .height = divide(splats, Splats3D::kImageSize), .format = gpu::Device::PixelFormat::R32Float}, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false, .colorSpace = graphics::Texture::ColorSpace::Linear, .announcesLoss = false});
}

// The keys go through rows of workgroups, since a device runs fewer workgroups along one axis than a large cloud takes.
void SplatSorter3D::sort(graphics::FrameComposer& composer, const Splats3D& cloud, const Order& order, const SplatKeys3D& measured, const graphics::Texture& image) {
    const std::size_t splats = cloud.size();
    grow(splats);
    device.writeBuffer(order.sight, 0, std::as_bytes(std::span(&measured.getBlock(), 1)));

    const Resources resources{.cloud = &cloud, .order = &order, .image = image};
    const int keyGroups = divide(splats, 128);
    dispatch(composer, keys, resources, {std::min(keyGroups, kKeyGroups), divide(static_cast<std::size_t>(keyGroups), kKeyGroups), 1});
    composer.getAlgorithms().sort(sortedKeys, {.values = sortedSplats, .count = splats, .bits = kKeyBits});
    dispatch(composer, write, resources, {Splats3D::kImageSize / 16, divide(static_cast<std::size_t>(image.getHeight()), 8), 1});
    if (order.arguments.isValid()) {
        dispatch(composer, finish, resources, {1, 1, 1});
    }
}

// Each binding takes its resource by its name, since the compiler leaves out of a program the bindings that its stage never reads.
void SplatSorter3D::dispatch(graphics::FrameComposer& composer, const graphics::ComputeProgram& program, const Resources& resources, std::array<int, 3> groups) const {
    graphics::ComputeProgram::Dispatch made;
    made.groups = groups;
    const std::vector<graphics::ComputeProgram::Binding>& bindings = program.getBindings(device);
    for (std::size_t place = 0; place < bindings.size(); ++place) {
        const std::string& name = bindings[place].name;
        graphics::ComputeProgram::Resource& resource = made.resources[place];
        if (name == "splatsort3d_pass") {
            resource.buffer = resources.order->counts;
        } else if (name == "splatsort3d_sight") {
            resource.buffer = resources.order->sight;
        } else if (name == "splatsort3d_order") {
            resource.buffer = sortedKeys;
        } else if (name == "splatsort3d_splats") {
            resource.buffer = sortedSplats;
        } else if (name == "splatsort3d_arguments") {
            resource.buffer = resources.order->arguments;
        } else if (name == "sort_centers") {
            resource.texture = resources.cloud->getImages().centers;
        } else if (name == "sort_order") {
            resource.texture = resources.image;
        }
    }

    composer.dispatch(program, made);
}

void SplatSorter3D::grow(std::size_t splats) {
    const std::size_t size = splats * sizeof(std::uint32_t);
    if (sortedKeys.isValid() && sortedKeys.getSize() >= size) {
        return;
    }

    for (graphics::Buffer* buffer : {&sortedKeys, &sortedSplats}) {
        *buffer = device.createBuffer(size, {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-splatsort3d-order", .announcesLoss = false});
    }
}

int SplatSorter3D::divide(std::size_t value, std::size_t size) noexcept {
    return static_cast<int>((value + size - 1) / size);
}

} // namespace haylen::graphics3d
