#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/BehaviorComponent3D.hpp"
#include "3d/graphics/MeshComponent3D.hpp"
#include "3d/graphics/ModelCopies3D.hpp"
#include "3d/graphics/NodePointers3D.hpp"
#include "3d/graphics/PointerTarget3D.hpp"
#include "3d/graphics/WorldPointers3D.hpp"
#include "haylen/3d/graphics/Pointer3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/input/GestureRecognizer.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentEvents.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

// The `pointer3d` component type of 3D nodes, whose nodes hear the pointers that meet what they and the nodes below them show. The pool of a tree keeps the `NodePointers3D` of the tree in the render world of its world.
class PointerComponent3D final : public nodes::ComponentType, public std::enable_shared_from_this<PointerComponent3D> {
  public:
    // One component and the pointers of its tree.
    struct Found {
        std::shared_ptr<PointerTarget3D> target{};
        std::shared_ptr<NodePointers3D> pointers{};
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const PointerComponent3D& pointerType, std::shared_ptr<NodePointers3D::Shared> services, nodes3d::NodeTree3D& owner);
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

        [[nodiscard]] Found at(std::size_t index) const {
            return {.target = targets[index], .pointers = pointers};
        }

      private:
        std::shared_ptr<NodePointers3D::Shared> shared;
        nodes3d::NodeTree3D& tree;
        std::shared_ptr<NodePointers3D> pointers;
        std::vector<std::shared_ptr<PointerTarget3D>> targets;
        std::shared_ptr<RenderWorld3D> attached;
    };

    // Registers the values of the type in the types of the engine. The type finds the render world of a tree and the node of an instance through the type of meshes.
    PointerComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType);

    // What the pointers of the nodes reach besides the meshes: the behavior graphs and the copies of models, which are null once the plugin stops, and the pointers of the screen, null without the UI.
    void connect(std::shared_ptr<BehaviorComponent3D> graphs, ModelCopies3D* models, std::shared_ptr<WorldPointers3D> screen);

    // Lets go of the parts of the 3D graphics as the plugin stops, after which no node hears a pointer.
    void stop() noexcept;

    // Starts a frame after the seconds, with the settings of the gestures, the double click interval of the system and the pixels in a point of the screen, tells the long presses and ends the pointers of what went off. A failure of a listener reaches the caller once the pointers of every tree ran.
    void beginFrame(double seconds, const input::GestureRecognizer::Settings& gestures, float doubleClickInterval, float pixelsPerPoint);

    // Finds a component of this type. Throws as `nodes::ComponentStore::locate` does.
    [[nodiscard]] static Found find(const nodes::Component& component);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "pointer3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::span<const std::string> getEvents() const noexcept override {
        return nodes::ComponentEvents::getNames<Pointer3D::Kind>();
    }
    core::Connection listen(const nodes::Component& component, std::string_view event, nodes::ComponentEvents::Slot slot, nodes::ComponentEvents::Options options) const override;
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    // The fields of an event by their names, where the indexes count from 0 and the hit is there only while the ray meets what the component holds.
    [[nodiscard]] static core::Variant describe(const Pointer3D::Event& event);

    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::AfterTransforms};
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};

    std::shared_ptr<NodePointers3D::Shared> shared;

    // The trees that a frame updates, since a listener may add a tree.
    std::vector<std::shared_ptr<NodePointers3D>> updating;
};

} // namespace haylen::graphics3d
