#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "2d/graphics/ComponentDrawings2D.hpp"
#include "haylen/2d/graphics/DrawablePool2D.hpp"
#include "haylen/2d/nodes/WorldState2D.hpp"
#include "haylen/nodes/ComponentPool.hpp"

namespace haylen::graphics2d {

// The pool of a component type that a plugin adds through the contract to the group `drawable2d`, whose components show the draw lists that the plugin gives them with `haylen.graphics2d.Drawables2D`. The pool of the contract inside it holds the values of the components and runs their phases, and the lists replay in the order of the tree without a call of the plugin.
class DrawingPool2D final : public DrawablePool2D {
  public:
    // Takes the pool of the values and the drawings that the plugins give their components.
    DrawingPool2D(std::unique_ptr<nodes::ComponentPool> held, std::shared_ptr<ComponentDrawings2D> given) noexcept : DrawablePool2D(held->getType()), values(std::move(held)), drawings(std::move(given)) {}
    ~DrawingPool2D() override;

    DrawingPool2D(const DrawingPool2D&) = delete;
    DrawingPool2D& operator=(const DrawingPool2D&) = delete;
    DrawingPool2D(DrawingPool2D&&) = delete;
    DrawingPool2D& operator=(DrawingPool2D&&) = delete;

    [[nodiscard]] std::size_t size() const noexcept override {
        return values->size();
    }
    void add(const nodes::Node& node) override;
    void leave(std::size_t index) override {
        values->leave(index);
    }
    void remove(std::size_t index) override;
    [[nodiscard]] void* getValues(std::size_t index) noexcept override {
        return values->getValues(index);
    }
    [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
        return std::as_const(*values).getValues(index);
    }
    void apply(std::size_t index) override {
        values->apply(index);
    }
    void limit(std::size_t index, std::span<const core::TypeDescriptor::Property* const> written) override {
        values->limit(index, written);
    }
    void copy(std::size_t index, const nodes::Node& node) override;
    void gatherQuestions(nodes::Phase phase, const Batch& batch) override {
        values->gatherQuestions(phase, batch);
    }
    void run(nodes::Phase phase, const Batch& batch) override {
        values->run(phase, batch);
    }
    [[nodiscard]] bool isAnimating(std::span<const std::uint8_t> active) const override {
        return values->isAnimating(active);
    }
    [[nodiscard]] std::optional<Bounds> getBounds(std::size_t index, const nodes2d::WorldState2D& world) const override;
    [[nodiscard]] Standing getStanding(std::size_t index, const nodes2d::WorldState2D& world) const override;
    void draw(Renderer2D& renderer, std::size_t index, const nodes2d::WorldState2D& world) override;

  private:
    // Takes the drawing of the component that joined the pool last.
    void join();

    std::unique_ptr<nodes::ComponentPool> values;
    std::shared_ptr<ComponentDrawings2D> drawings;

    // The drawing of each component of the pool, in its order.
    std::vector<std::shared_ptr<ComponentDrawings2D::Entry>> entries;
};

} // namespace haylen::graphics2d
