#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "2d/graphics/NodePointers2D.hpp"
#include "2d/graphics/PointerTarget2D.hpp"
#include "haylen/2d/graphics/Pointer2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/ViewedPool2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/input/GestureRecognizer.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentEvents.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/PointerView.hpp"
#include "haylen/nodes/ScreenPointers.hpp"
#include "haylen/ui/input/PointerEvent.hpp"

namespace haylen::graphics2d {

// The `pointer2d` component type of 2D nodes, whose nodes hear the pointers that meet what they and the nodes below them draw, or a shape of their own.
class PointerComponent2D final : public nodes::ComponentType, public std::enable_shared_from_this<PointerComponent2D> {
  public:
    // One component and the pointers of its tree.
    struct Found {
        std::shared_ptr<PointerTarget2D> target{};
        std::shared_ptr<NodePointers2D> pointers{};
    };

    class Pool final : public ViewedPool2D {
      public:
        Pool(const PointerComponent2D& pointerType, std::shared_ptr<NodePointers2D::Shared> services, nodes2d::NodeTree2D& tree);
        ~Pool() override;

        Pool(const Pool&) = delete;
        Pool& operator=(const Pool&) = delete;

        [[nodiscard]] std::size_t size() const noexcept override {
            return targets.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return targets[index].get();
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return targets[index].get();
        }
        void apply(std::size_t index) override;
        void run(nodes::Phase phase, const Batch& batch) override;
        [[nodiscard]] bool isAnimating(std::span<const std::uint8_t> active) const override;
        void see(const Renderer2D::ScreenPlacement& placement) override;

        [[nodiscard]] Found at(std::size_t index) const {
            return {.target = targets[index], .pointers = pointers};
        }
        [[nodiscard]] const std::shared_ptr<NodePointers2D>& getPointers() const noexcept {
            return pointers;
        }

      private:
        // A canvas of the last frame that drew the tree.
        class ScreenView final : public nodes::PointerView {
          public:
            ScreenView(const std::shared_ptr<NodePointers2D>& shown, const Renderer2D::ScreenPlacement& where) : pointers(shown), placement(where) {}

            void show(const Renderer2D::ScreenPlacement& where) noexcept {
                placement = where;
            }

            [[nodiscard]] std::shared_ptr<nodes::PointerWorld> getWorld() const override {
                return pointers.lock();
            }
            [[nodiscard]] int getOrder() const noexcept override {
                return placement.order;
            }
            [[nodiscard]] bool covers(math::Vec2 point) const override {
                return placement.covers(point);
            }
            [[nodiscard]] Aim getAim(math::Vec2 point) const override;
            bool cast(const ui::PointerEvent& event, math::Vec2 point) override;
            [[nodiscard]] Sight look(math::Vec2 point) const override;

          private:
            [[nodiscard]] math::Vec2 toWorld(math::Vec2 point) const {
                return placement.draws.getInverse().apply(point);
            }
            [[nodiscard]] NodePointers2D::Sorting getSorting() const noexcept {
                return {.mode = placement.sort, .layerOffset = placement.layerOffset};
            }

            std::weak_ptr<NodePointers2D> pointers;
            Renderer2D::ScreenPlacement placement;
        };

        std::shared_ptr<NodePointers2D::Shared> shared;
        std::shared_ptr<NodePointers2D> pointers;
        std::vector<std::shared_ptr<PointerTarget2D>> targets;

        // The canvases of the last frames, whose slots serve again once no pointer casts through them.
        std::vector<std::shared_ptr<ScreenView>> views;
    };

    // Registers the values of the type in the types of the engine.
    explicit PointerComponent2D(core::TypeRegistry& types);

    // Starts a frame after the seconds, with the pointers of the screen, null in an app without them, the settings of the gestures, the double click interval of the system and the pixels in a point of the screen, tells the long presses and ends the pointers of what went off. A failure of a listener reaches the caller once the pointers of every tree ran.
    void beginFrame(nodes::ScreenPointers* screen, double seconds, const input::GestureRecognizer::Settings& gestures, float doubleClickInterval, float pixelsPerPoint);

    // Lets go of the pointers of the screen as the plugin stops, after which no node hears a pointer.
    void stop() noexcept;

    // Finds a component of this type. Throws as `nodes::ComponentStore::locate` does.
    [[nodiscard]] static Found find(const nodes::Component& component);

    // Hands the nodes of a tree a pointer that the app aims, as `Graphics2DPlugin::point` does.
    bool point(nodes2d::NodeTree2D& tree, const ui::PointerEvent& event, math::Vec2 point) const;

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "pointer2d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::span<const std::string> getEvents() const noexcept override {
        return nodes::ComponentEvents::getNames<Pointer2D::Kind>();
    }
    core::Connection listen(const nodes::Component& component, std::string_view event, nodes::ComponentEvents::Slot slot, nodes::ComponentEvents::Options options) const override;
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::AfterTransforms};
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::TwoD};

    std::shared_ptr<NodePointers2D::Shared> shared;
};

} // namespace haylen::graphics2d
