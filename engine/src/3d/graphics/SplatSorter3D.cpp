#include "3d/graphics/SplatSorter3D.hpp"

#include <algorithm>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"

namespace haylen::graphics3d {

SplatSorter3D::SplatSorter3D(graphics::Device& graphics, const graphics::Shader& shader) : device(graphics), keys(graphics, shader, "splatsort3d_keys"), count(graphics, shader, "splatsort3d_count"), reduce(graphics, shader, "splatsort3d_reduce"), scan(graphics, shader, "splatsort3d_scan"), scatter(graphics, shader, "splatsort3d_scatter"), write(graphics, shader, "splatsort3d_write"), finish(graphics, shader, "splatsort3d_finish") {}

bool SplatSorter3D::sorts(const gpu::Device::Capabilities& capabilities, std::size_t splats) noexcept {
    const bool runs = capabilities.compute && capabilities.maxComputeStorageBuffers >= 3 && capabilities.maxStorageImages >= 1 && capabilities.maxWorkgroupInvocations >= 128;
    return runs && capabilities.getFormat(gpu::Device::PixelFormat::R32Float).storage && capabilities.maxStorageBufferSize >= splats * 2 * sizeof(std::uint32_t);
}

// The numbers of the passes follow from the count of the splats alone, so an order writes them once: a block for the digits of each pass, whose scan starts each group of the table from the sum before it, and one for the scan of those sums.
SplatSorter3D::Order SplatSorter3D::makeOrder(std::size_t splats) const {
    const auto blocks = static_cast<std::int32_t>(divide(splats, kBlock));
    const auto numbers = static_cast<std::int32_t>(getTableNumbers(splats));
    const auto sums = static_cast<std::int32_t>(divide(getTableNumbers(splats), kBlock));
    std::vector<std::byte> bytes((kPasses + 1) * gpu::Device::kUniformBufferAlignment);
    for (std::size_t pass = 0; pass <= kPasses; ++pass) {
        PassBlock block{.counts = {static_cast<std::int32_t>(splats), blocks, static_cast<std::int32_t>(pass * kDigitBits), numbers}, .scan = {0, numbers, numbers, 0}};
        if (pass == kPasses) {
            block.scan = {numbers, numbers + sums, -1, 0};
        }

        std::ranges::copy(std::as_bytes(std::span(&block, 1)), bytes.begin() + static_cast<std::ptrdiff_t>(pass * gpu::Device::kUniformBufferAlignment));
    }

    Order made;
    made.passes = device.createBuffer(bytes, {.usage = {.uniform = true}, .label = "haylen-splatsort3d-passes"});
    made.sight = device.createBuffer(sizeof(SplatKeys3D::Block), {.usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-splatsort3d-sight"});
    if (device.getGpu().getCapabilities().indirectBuffers) {
        made.arguments = device.createBuffer(5 * sizeof(std::uint32_t), {.usage = {.storage = true, .indirect = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-splatsort3d-arguments"});
    }

    return made;
}

graphics::Texture SplatSorter3D::makeImage(std::size_t splats) const {
    const int rows = static_cast<int>(divide(splats, Splats3D::kImageSize));
    return device.createStorageTexture({.width = Splats3D::kImageSize, .height = rows, .format = gpu::Device::PixelFormat::R32Float}, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false, .colorSpace = graphics::Texture::ColorSpace::Linear});
}

// The keys go through rows of workgroups, since a device runs fewer workgroups along one axis than a large cloud takes.
void SplatSorter3D::sort(graphics::FrameComposer& composer, const Splats3D& cloud, const Order& order, const SplatKeys3D& measured, const graphics::Texture& image) {
    const std::size_t splats = cloud.size();
    grow(splats);
    device.writeBuffer(order.sight, 0, std::as_bytes(std::span(&measured.getBlock(), 1)));

    Resources resources{.cloud = &cloud, .order = &order, .source = pairs[1], .target = pairs[0], .image = image};
    const auto keyGroups = static_cast<int>(divide(splats, 128));
    dispatch(composer, keys, resources, 0, {std::min(keyGroups, kKeyGroups), static_cast<int>(divide(static_cast<std::size_t>(keyGroups), kKeyGroups)), 1});

    const auto blocks = static_cast<int>(divide(splats, kBlock));
    const auto sums = static_cast<int>(divide(getTableNumbers(splats), kBlock));
    for (std::size_t pass = 0; pass < kPasses; ++pass) {
        std::swap(resources.source, resources.target);
        dispatch(composer, count, resources, pass, {blocks, 1, 1});
        dispatch(composer, reduce, resources, pass, {sums, 1, 1});
        dispatch(composer, scan, resources, kPasses, {1, 1, 1});
        dispatch(composer, scan, resources, pass, {sums, 1, 1});
        dispatch(composer, scatter, resources, pass, {blocks, 1, 1});
    }

    std::swap(resources.source, resources.target);
    dispatch(composer, write, resources, 0, {Splats3D::kImageSize / 16, static_cast<int>(divide(static_cast<std::size_t>(image.getHeight()), 8)), 1});
    if (order.arguments.isValid()) {
        dispatch(composer, finish, resources, 0, {1, 1, 1});
    }
}

// Each binding takes its resource by its name, since the compiler leaves out of a program the bindings that its stage never reads.
void SplatSorter3D::dispatch(graphics::FrameComposer& composer, const graphics::ComputeProgram& program, const Resources& resources, std::size_t pass, std::array<int, 3> groups) const {
    graphics::ComputeProgram::Dispatch made;
    made.groups = groups;
    const std::vector<graphics::ComputeProgram::Binding>& bindings = program.getBindings(device);
    for (std::size_t place = 0; place < bindings.size(); ++place) {
        const std::string& name = bindings[place].name;
        graphics::ComputeProgram::Resource& resource = made.resources[place];
        if (name == "splatsort3d_pass") {
            resource.buffer = resources.order->passes;
            resource.offset = pass * gpu::Device::kUniformBufferAlignment;
        } else if (name == "splatsort3d_sight") {
            resource.buffer = resources.order->sight;
        } else if (name == "splatsort3d_source") {
            resource.buffer = resources.source;
        } else if (name == "splatsort3d_target") {
            resource.buffer = resources.target;
        } else if (name == "splatsort3d_table") {
            resource.buffer = table;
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
    if (splats <= room) {
        return;
    }

    room = splats;
    for (std::size_t index = 0; index < pairs.size(); ++index) {
        pairs[index] = device.createBuffer(splats * 2 * sizeof(std::uint32_t), {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-splatsort3d-pairs"});
    }

    const std::size_t numbers = getTableNumbers(splats);
    table = device.createBuffer((numbers + divide(numbers, kBlock)) * sizeof(std::uint32_t), {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-splatsort3d-table"});
}

std::size_t SplatSorter3D::getTableNumbers(std::size_t splats) noexcept {
    return divide(splats, kBlock) * kDigits;
}

std::size_t SplatSorter3D::divide(std::size_t value, std::size_t size) noexcept {
    return (value + size - 1) / size;
}

} // namespace haylen::graphics3d
