#include "graphics/ContractVectorPicture.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::graphics {

ContractVectorPicture::~ContractVectorPicture() {
    client.release();
}

math::Vec2 ContractVectorPicture::getSize() const noexcept {
    return client.getSize();
}

Image ContractVectorPicture::rasterize(float scale) const {
    const auto [width, height] = VectorImage::getRasterSize(getSize(), scale);
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4U);
    const varn::dataview::DataView view = varn::dataview::DataView::wrap(pixels.data(), pixels.size(), {});
    client.rasterize(scale, width, height, view.handle());

    Image image(width, height, std::move(pixels));
    image.bleed();
    return image;
}

std::vector<VectorImage::Area> ContractVectorPicture::getAreas(float tolerance) const {
    std::vector<VectorImage::Area> areas;
    client.listAreas(tolerance, HaylenSink{.write = &ContractVectorPicture::collect, .user = &areas});
    return areas;
}

// The outlines of one color form one area, in the order in which their colors first come.
void ContractVectorPicture::collect(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const VectorPictureClient::Outline outline = core::ContractStruct::read<VectorPictureClient::Outline>(item);
        if (outline.points.size() < 3 || !std::ranges::all_of(outline.points, [](const HaylenVec2& point) { return std::isfinite(point.x) && std::isfinite(point.y); })) {
            throw std::invalid_argument("An outline of a vector image of a plugin needs three finite points or more.");
        }

        auto& areas = *static_cast<std::vector<VectorImage::Area>*>(user);
        const auto found = std::ranges::find(areas, outline.color, &VectorImage::Area::color);
        VectorImage::Area& area = found != areas.end() ? *found : areas.emplace_back(VectorImage::Area{.color = outline.color, .outlines = {}});
        std::vector<math::Vec2>& added = area.outlines.emplace_back();
        added.reserve(outline.points.size());
        for (const HaylenVec2& point : outline.points) {
            added.push_back(core::ContractValues::fromC(point));
        }
    });
    // clang-format on
}

} // namespace haylen::graphics
