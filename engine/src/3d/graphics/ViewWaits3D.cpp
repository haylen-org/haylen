#include "3d/graphics/ViewWaits3D.hpp"

#include "haylen/graphics/PipelineWaits.hpp"

namespace haylen::graphics3d {

void ViewWaits3D::begin(const graphics::PipelineWaits& pipelines) noexcept {
    before = pipelines.getCount();
}

void ViewWaits3D::add(Part part) noexcept {
    parts |= static_cast<std::uint8_t>(1U << static_cast<unsigned int>(part));
}

void ViewWaits3D::takeDraws(const graphics::PipelineWaits& pipelines) noexcept {
    if (pipelines.getCount() > before) {
        add(Part::Draws);
    }
}

void ViewWaits3D::follow(const ViewWaits3D& other) noexcept {
    parts |= other.parts;
}

bool ViewWaits3D::has(Part part) const noexcept {
    return ((parts >> static_cast<unsigned int>(part)) & 1U) != 0;
}

bool ViewWaits3D::isEmpty() const noexcept {
    return parts == 0;
}

bool ViewWaits3D::isBlank() const noexcept {
    return has(Part::Draws) || has(Part::Shadows);
}

} // namespace haylen::graphics3d
