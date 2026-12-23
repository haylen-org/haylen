#include "haylen/3d/graphics/ViewCells3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace haylen::graphics3d {

ViewCells3D::ViewCells3D(graphics::RenderTarget target) : image(std::move(target)) {
    if (!image.isValid()) {
        throw std::invalid_argument("The cells of a 3D view need a render target to draw into.");
    }
}

std::uint32_t ViewCells3D::add(const math::Rect2D& area) {
    const math::Vec2 size = image.getSize();
    const bool whole = std::floor(area.x) == area.x && std::floor(area.y) == area.y && std::floor(area.width) == area.width && std::floor(area.height) == area.height;
    if (!whole || area.isEmpty() || area.x < 0.0F || area.y < 0.0F || area.getRight() > size.x || area.getBottom() > size.y) {
        throw std::invalid_argument("A cell of a 3D view must cover whole pixels inside its image.");
    }

    const auto free = std::ranges::find(cells, false, &Cell::used);
    const auto cell = static_cast<std::uint32_t>(free - cells.begin());
    if (free == cells.end()) {
        cells.emplace_back();
    }

    cells[cell] = {.area = area, .used = true, .changed = true};
    return cell;
}

void ViewCells3D::remove(std::uint32_t cell) {
    static_cast<void>(at(cell));
    cells[cell] = {};
}

const math::Rect2D& ViewCells3D::getArea(std::uint32_t cell) const {
    return at(cell).area;
}

void ViewCells3D::clearInstances() noexcept {
    std::ranges::fill(cellOfSlot, kNone);
}

void ViewCells3D::addInstance(std::uint32_t slot, std::uint32_t cell) {
    static_cast<void>(at(cell));
    if (slot >= cellOfSlot.size()) {
        cellOfSlot.resize(std::size_t{slot} + 1, kNone);
    }

    cellOfSlot[slot] = cell;
}

void ViewCells3D::invalidate(std::uint32_t cell) {
    static_cast<void>(at(cell));
    cells[cell].changed = true;
}

void ViewCells3D::invalidate() noexcept {
    for (Cell& cell : cells) {
        cell.changed = cell.used;
    }
}

bool ViewCells3D::isDrawn(std::uint32_t cell) const {
    return at(cell).drawn;
}

void ViewCells3D::note(std::uint32_t cell, std::uint64_t digest, bool moves) {
    static_cast<void>(at(cell));
    Cell& noted = cells[cell];
    noted.changed = noted.changed || moves || noted.digest != digest;
    noted.digest = digest;
}

std::span<const std::uint32_t> ViewCells3D::collectChanged() {
    changed.clear();
    for (std::uint32_t cell = 0; cell < cells.size(); ++cell) {
        if (cells[cell].changed) {
            changed.push_back(cell);
        }
    }

    return changed;
}

math::Rect2D ViewCells3D::getChangedArea() const noexcept {
    math::Rect2D area;
    for (const std::uint32_t cell : changed) {
        area = area.isEmpty() ? cells[cell].area : area.merged(cells[cell].area);
    }

    return area;
}

void ViewCells3D::finishDrawing() noexcept {
    for (const std::uint32_t cell : changed) {
        cells[cell].changed = false;
        cells[cell].drawn = true;
    }
}

void ViewCells3D::forgetImage() noexcept {
    empty = true;
    for (Cell& cell : cells) {
        cell.changed = cell.used;
        cell.drawn = false;
    }
}

const ViewCells3D::Cell& ViewCells3D::at(std::uint32_t cell) const {
    if (!contains(cell)) {
        throw std::out_of_range("The image of a 3D view has no such cell.");
    }

    return cells[cell];
}

} // namespace haylen::graphics3d
