#include "3d/graphics/PointPool3D.hpp"

#include <algorithm>
#include <utility>

#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

static_assert(PointPool3D::kTextureBytes == std::size_t{1024} * 1008 * PointImage3D::kTexelBytes);

void PointPool3D::resize(graphics::Device& device, std::size_t count) {
    while (images.size() > count) {
        for (std::size_t page = pages.size() - kTexturePages; page < pages.size(); ++page) {
            clearPage(page);
        }

        pages.resize(pages.size() - kTexturePages);
        images.pop_back();
        device.releasePages(kTextureBytes);
    }

    while (images.size() < count) {
        images.push_back(std::make_shared<PointImage3D>(device, kWidth, kHeight));
        device.follow(images.back());
        device.holdPages(kTextureBytes);
        pages.resize(pages.size() + kTexturePages);
    }
}

std::uint64_t PointPool3D::Page::getLastUse() const noexcept {
    return size == 0 ? 0 : std::ranges::max(uses);
}

void PointPool3D::clearPage(std::size_t page) noexcept {
    for (std::size_t slot = 0; slot < kPageBlocks; ++slot) {
        if (pages[page].places[slot] != nullptr) {
            release(static_cast<std::uint32_t>(page * kPageBlocks + slot));
        }
    }
}

// Free blocks among the nodes of the same size come first, then an empty page, and then whatever no plan used for the longest time: one node of the same size, or a whole page of another one.
std::optional<std::uint32_t> PointPool3D::findRoom(std::size_t size, std::uint64_t plan) {
    std::optional<std::uint32_t> found;
    std::uint64_t oldest = plan;
    for (std::size_t index = 0; index < pages.size(); ++index) {
        const Page& page = pages[index];
        const auto first = static_cast<std::uint32_t>(index * kPageBlocks);
        if (page.size != size) {
            if (const std::uint64_t use = page.getLastUse(); use < oldest) {
                oldest = use;
                found = first;
            }

            continue;
        }

        for (std::size_t slot = 0; slot < kPageBlocks; slot += size) {
            const auto block = first + static_cast<std::uint32_t>(slot);
            if (page.places[slot] == nullptr) {
                return block;
            }

            if (page.uses[slot] < oldest) {
                oldest = page.uses[slot];
                found = block;
            }
        }
    }

    return found;
}

bool PointPool3D::take(std::size_t points, std::uint64_t plan, std::uint32_t& place) {
    const std::size_t size = countBlocks(points);
    const std::optional<std::uint32_t> block = findRoom(size, plan);
    if (!block) {
        return false;
    }

    const std::size_t index = *block / kPageBlocks;
    if (pages[index].size != size) {
        clearPage(index);
    } else if (pages[index].places[*block % kPageBlocks] != nullptr) {
        release(*block);
    }

    pages[index].size = size;
    pages[index].places[*block % kPageBlocks] = &place;
    place = *block;
    use(place, plan);
    return true;
}

void PointPool3D::use(std::uint32_t block, std::uint64_t plan) noexcept {
    pages[block / kPageBlocks].uses[block % kPageBlocks] = plan;
}

void PointPool3D::release(std::uint32_t block) noexcept {
    Page& page = pages[block / kPageBlocks];
    *std::exchange(page.places[block % kPageBlocks], nullptr) = kNone;
    page.uses[block % kPageBlocks] = 0;
    ++departures;
    if (std::ranges::all_of(page.places, [](const std::uint32_t* place) { return place == nullptr; })) {
        page.size = 0;
    }
}

PointPool3D::Texel PointPool3D::getTexel(std::uint32_t block, std::size_t point) noexcept {
    const std::size_t place = block % kTextureBlocks + point / kBlockPoints;
    const auto column = static_cast<int>(place % kSideBlocks);
    const auto row = static_cast<int>(place / kSideBlocks);
    const auto inside = static_cast<int>(point % kBlockPoints);
    return {.x = column * kBlockColumns + inside % kBlockColumns, .y = row * kBlockRows + inside / kBlockColumns * kPointRows};
}

// The bytes of a point go down three rows, so each row of points becomes three rows of texels.
void PointPool3D::write(std::uint32_t block, std::span<const std::uint8_t> points) {
    PointImage3D& image = *images[getTextureIndex(block)];
    const std::size_t count = points.size() / PointPacker3D::kPointBytes;
    std::array<std::uint8_t, std::size_t{kBlockColumns} * PointImage3D::kTexelBytes> texels{};
    for (std::size_t first = 0; first < count; first += kBlockColumns) {
        const std::size_t across = std::min(count - first, std::size_t{kBlockColumns});
        const Texel start = getTexel(block, first);
        for (int row = 0; row < kPointRows; ++row) {
            for (std::size_t point = 0; point < across; ++point) {
                const std::size_t source = (first + point) * PointPacker3D::kPointBytes + static_cast<std::size_t>(row) * PointImage3D::kTexelBytes;
                std::ranges::copy(points.subspan(source, PointImage3D::kTexelBytes), texels.begin() + static_cast<std::ptrdiff_t>(point * PointImage3D::kTexelBytes));
            }

            image.put(start.x, start.y + row, std::span(texels).first(across * PointImage3D::kTexelBytes));
        }
    }
}

PointPacker3D::Packed PointPool3D::readPoint(std::uint32_t block, std::size_t point) const noexcept {
    const PointImage3D& image = *images[getTextureIndex(block)];
    const Texel start = getTexel(block, point);
    PointPacker3D::Packed packed{};
    for (int row = 0; row < kPointRows; ++row) {
        std::ranges::copy(image.read(start.x, start.y + row), packed.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(row) * PointImage3D::kTexelBytes));
    }

    return packed;
}

void PointPool3D::send(graphics::Device& device) {
    for (const std::shared_ptr<PointImage3D>& image : images) {
        image->send(device);
    }
}

} // namespace haylen::graphics3d
