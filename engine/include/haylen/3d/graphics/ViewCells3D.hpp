#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

// The cells of an image that `Renderer3D::renderCells` draws, each one an area of the image that shows some instances of a world and nothing else, such as the models of a page of a `ModelAtlas3D`. A cell keeps its picture until what it shows changes, and an instance without a cell shows nowhere in the image.
class ViewCells3D final {
  public:
    static constexpr std::uint32_t kNone = 0xFFFFFFFFU;

    // Throws `std::invalid_argument` for an image that is not valid.
    explicit ViewCells3D(graphics::RenderTarget target);

    [[nodiscard]] const graphics::RenderTarget& getImage() const noexcept {
        return image;
    }

    // Adds a cell that covers whole pixels of the image and returns its number, which a removed cell leaves for a later one. Its first drawing takes the place of whatever the area held. Throws `std::invalid_argument` for an area that is empty, lies past the image or holds parts of pixels.
    std::uint32_t add(const math::Rect2D& area);
    void remove(std::uint32_t cell);
    [[nodiscard]] bool contains(std::uint32_t cell) const noexcept {
        return cell < cells.size() && cells[cell].used;
    }

    // The count of the numbers that cells took so far.
    [[nodiscard]] std::size_t getCapacity() const noexcept {
        return cells.size();
    }
    [[nodiscard]] const math::Rect2D& getArea(std::uint32_t cell) const;

    // Says which instances show in which cells, by the slots of their handles, from an image without any. Every cell takes what it shows again before each drawing.
    void clearInstances() noexcept;
    void addInstance(std::uint32_t slot, std::uint32_t cell);
    [[nodiscard]] std::uint32_t findCell(std::uint32_t slot) const noexcept {
        return slot < cellOfSlot.size() ? cellOfSlot[slot] : kNone;
    }

    // Makes the cell, or every cell, draw again, such as after a change of the camera, and whether the image holds a picture of the cell.
    void invalidate(std::uint32_t cell);
    void invalidate() noexcept;
    [[nodiscard]] bool isDrawn(std::uint32_t cell) const;

    // Tells what the cell shows now, as a number that changes with it, and whether it may change in every frame, which makes the cell draw again when it differs from what the image shows.
    void note(std::uint32_t cell, std::uint64_t digest, bool moves);

    // The cells that draw next, in the order of their numbers, and the smallest area around them.
    [[nodiscard]] bool hasChanged(std::uint32_t cell) const noexcept {
        return cells[cell].changed;
    }
    [[nodiscard]] std::span<const std::uint32_t> collectChanged();
    [[nodiscard]] std::span<const std::uint32_t> getChanged() const noexcept {
        return changed;
    }
    [[nodiscard]] math::Rect2D getChangedArea() const noexcept;

    // Whether the image holds nothing yet, so its first pass clears it, and what the renderer tells once the image took the changed cells.
    [[nodiscard]] bool isEmpty() const noexcept {
        return empty;
    }
    void finishClear() noexcept {
        empty = false;
    }
    void finishDrawing() noexcept;

    // Tells that the image lost what it held, as after another GPU device took the place of a lost one.
    void forgetImage() noexcept;

  private:
    struct Cell {
        math::Rect2D area{};
        std::uint64_t digest = 0;
        bool used = false;
        bool changed = false;
        bool drawn = false;
    };

    [[nodiscard]] const Cell& at(std::uint32_t cell) const;

    graphics::RenderTarget image;
    std::vector<Cell> cells;
    std::vector<std::uint32_t> cellOfSlot;
    std::vector<std::uint32_t> changed;
    bool empty = true;
};

} // namespace haylen::graphics3d
