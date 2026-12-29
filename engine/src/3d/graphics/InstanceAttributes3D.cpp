#include "3d/graphics/InstanceAttributes3D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"

namespace haylen::graphics3d {

std::size_t InstanceAttributes3D::update(graphics::Device& device, graphics::FrameComposer& composer, const RenderWorld3D& world) {
    moved = false;
    if (version == world.getAttributesVersion()) {
        return 0;
    }

    const RenderWorld3D::Instances instances = world.getInstances();
    laid.clear();
    laidRanges.assign(world.size(), {});
    for (const std::uint32_t place : world.getAttributed()) {
        lay(instances, place);
    }

    const auto width = static_cast<std::size_t>(Mesh3D::kDeformationWidth);
    const std::size_t rows = (laid.size() + width - 1) / width;
    const int maxRows = device.getGpu().getCapabilities().maxTextureSize;
    if (rows > static_cast<std::size_t>(maxRows)) {
        throw std::runtime_error(std::format("The mesh instances and the copies of a 3D world hold {} attributes and places in light maps, past the {} that the images of this device hold. Draw fewer of them in one world, or give each of them fewer attributes.", laid.size(), width * static_cast<std::size_t>(maxRows)));
    }

    version = world.getAttributesVersion();

    // Only the rows from the first to the last that differ from those of the image travel to the GPU, and a new image takes every row.
    laid.resize(rows * width);
    const bool grows = static_cast<int>(rows) > imageRows;
    const std::size_t shared = std::min(laid.size(), texels.size());
    std::size_t first = 0;
    std::size_t end = laid.size();
    if (!grows) {
        while (first < shared && laid[first] == texels[first]) {
            ++first;
        }

        while (end > first && end <= shared && laid[end - 1] == texels[end - 1]) {
            --end;
        }
    }

    moved = laidRanges != ranges;
    std::swap(ranges, laidRanges);
    std::swap(texels, laid);
    prepareImage(device, static_cast<int>(rows), maxRows);
    if (first >= end) {
        return 0;
    }

    const std::size_t firstRow = first / width;
    const std::size_t endRow = (end + width - 1) / width;
    const std::span<const math::Vec4> written = std::span<const math::Vec4>(texels).subspan(firstRow * width, (endRow - firstRow) * width);
    composer.addImageWrite({.image = image.get(), .region = {0, static_cast<int>(firstRow), Mesh3D::kDeformationWidth, static_cast<int>(endRow - firstRow)}, .pixels = std::as_bytes(written)});
    return written.size_bytes();
}

// The attributes and the places of the copies of a batch take the place of those of its instance, which every copy shares while the copies hold neither.
void InstanceAttributes3D::lay(const RenderWorld3D::Instances& instances, std::uint32_t place) {
    const Copies3D& copies = instances.batches[place].copies;
    const std::span<const math::Vec4> shared = instances.attributes[place];
    const math::Vec4 whole = instances.lightMapPlaces[place];
    const bool own = !copies.attributes.empty() || !copies.lightMapPlaces.empty();
    const std::size_t count = copies.attributes.empty() ? shared.size() : copies.getAttributeCount();
    const bool placed = whole != Copies3D::kWholeLightMap || !copies.lightMapPlaces.empty();
    const std::size_t step = count + (placed ? 1 : 0);
    laidRanges[place] = {.first = static_cast<int>(laid.size()), .count = static_cast<int>(count), .step = own ? static_cast<int>(step) : 0, .placed = placed};

    const std::size_t records = own ? copies.transforms.size() : 1;
    for (std::size_t copy = 0; copy < records; ++copy) {
        const std::span<const math::Vec4> values = copies.attributes.empty() ? shared : std::span<const math::Vec4>(copies.attributes).subspan(copy * count, count);
        laid.insert(laid.end(), values.begin(), values.end());
        if (placed) {
            laid.push_back(copies.lightMapPlaces.empty() ? whole : copies.lightMapPlaces[copy]);
        }
    }
}

// The image grows to twice its rows while the attributes outgrow it, up to the rows of the images of the device.
void InstanceAttributes3D::prepareImage(graphics::Device& device, int rows, int maxRows) {
    if (rows <= imageRows) {
        return;
    }

    imageRows = std::max(rows, std::min(imageRows * 2, maxRows));
    image = device.makeImage({.width = Mesh3D::kDeformationWidth, .height = imageRows, .format = gpu::Device::PixelFormat::Rgba32Float, .kind = gpu::Device::ImageKind::Dynamic, .label = "haylen-attributes3d"});
}

} // namespace haylen::graphics3d
