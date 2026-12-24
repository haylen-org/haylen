#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/MeshComponent3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Visibility3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentEvents.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

// The `visibility3d` component type of 3D nodes, which tells when the box of a node comes on the screen and leaves it. The pool of a tree joins the render world of the tree as a part, so it tests its boxes against each camera that the views of a frame really drew with.
class VisibilityComponent3D final : public nodes::ComponentType {
  public:
    // The box in the space of the node, and whether the views into render targets count beside those on the screen.
    struct Settings {
        math::Vec3 center{};
        math::Vec3 size{1.0F, 1.0F, 1.0F};
        bool renderTargets = false;

        // Whether the last frame that drew saw the box, which the component tells and nobody sets.
        bool onScreen = false;

        [[nodiscard]] bool isOnScreen() const noexcept {
            return onScreen;
        }

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // One component, which lives in a shared pointer, so one that its own listener removes ends its event first.
    struct Watch {
        nodes3d::Node3D node{};
        Settings settings{};

        // Whether its node was on when its tree ran last, and whether a view of the frame that draws now saw it.
        bool active = false;
        bool seen = false;

        // Whether the component is gone, whose listeners then hear nothing more.
        bool removed = false;

        core::Signal<> entered{};
        core::Signal<> exited{};
    };

    // The components of one tree as the part of its render world that hears of its views.
    class Sight final : public RenderWorld3D::Part {
      public:
        void prepare(RenderWorld3D& world) override;
        void see(const RenderWorld3D::View& view) override;
        void leave(RenderWorld3D& world) noexcept override;

        std::vector<std::shared_ptr<Watch>> watches;

        // The frame that the tree ran in last. A tree that rests, such as one of a scene that another one covers, keeps what it saw.
        std::uint64_t frame = 0;
    };

    // What the pools share with the type, which outlives the plugin with them.
    struct Shared {
        std::shared_ptr<const MeshComponent3D> meshes{};
        std::vector<std::weak_ptr<Sight>> trees{};
        std::uint64_t frame = 1;
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const VisibilityComponent3D& visibilityType, std::shared_ptr<Shared> services, nodes3d::NodeTree3D& owner);
        ~Pool() override;

        Pool(const Pool&) = delete;
        Pool& operator=(const Pool&) = delete;

        [[nodiscard]] std::size_t size() const noexcept override {
            return sight->watches.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return &sight->watches[index]->settings;
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return &sight->watches[index]->settings;
        }

        // Throws `std::invalid_argument` for a center that is not finite and a size below 0.
        void apply(std::size_t index) override;
        void run(nodes::Phase phase, const Batch& batch) override;

        [[nodiscard]] const std::shared_ptr<Watch>& at(std::size_t index) const noexcept {
            return sight->watches[index];
        }

      private:
        std::shared_ptr<Shared> shared;
        nodes3d::NodeTree3D& tree;
        std::shared_ptr<Sight> sight;
        std::shared_ptr<RenderWorld3D> attached;
    };

    // Registers the values of the type in the types of the engine. The type finds the render world of a tree through the type of meshes.
    VisibilityComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType);

    // Lets go of the meshes as the plugin stops, after which no component sees a view.
    void stop() noexcept;

    // Compares what the views of the frame saw with what those of the frame before did, once every view of the frame drew.
    void endViews();

    // Whether a component waits to tell its listeners, for which an app that redraws on change plays another frame.
    [[nodiscard]] bool hasNews() const noexcept {
        return !news.empty();
    }

    // Starts a frame and tells the listeners what changed in the last one. A failure of a listener reaches the caller once every listener heard.
    void beginFrame();

    // Finds a component of this type. Throws as `nodes::ComponentStore::locate` does.
    [[nodiscard]] static std::shared_ptr<Watch> find(const nodes::Component& component);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "visibility3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::span<const std::string> getEvents() const noexcept override {
        return nodes::ComponentEvents::getNames<Visibility3D::Event>();
    }
    core::Connection listen(const nodes::Component& component, std::string_view event, nodes::ComponentEvents::Slot slot, nodes::ComponentEvents::Options options) const override;
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::AfterTransforms};
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};

    // One component that came on the screen or left it.
    struct Notice {
        std::shared_ptr<Watch> watch{};
        bool entered = false;
    };

    std::shared_ptr<Shared> shared;

    // The notices of the frame that drew last and those that the listeners hear now, whose storage the next frame reuses.
    std::vector<Notice> news;
    std::vector<Notice> telling;
};

} // namespace haylen::graphics3d
