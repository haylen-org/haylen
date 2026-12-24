#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/ModelBehaviorTarget3D.hpp"
#include "3d/graphics/ModelCopies3D.hpp"
#include "3d/graphics/ModelVideos3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/graphics/Behavior3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/nodes/BehaviorGraph3D.hpp"
#include "haylen/3d/nodes/BehaviorOperations3D.hpp"
#include "haylen/3d/nodes/BehaviorPlayer3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentEvents.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

// The `behavior3d` component type of 3D nodes, on the root of a copy of a model, which runs one behavior graph of the file of the model. The pools list the behaviors that update in the update phase, and the 3D graphics plugin runs them all after it, since an operation of a script may change the trees. A graph starts in the first update of its node and starts again once hot reload reads the file again.
class BehaviorComponent3D final : public nodes::ComponentType {
  public:
    struct Behavior;

    // A behavior that updates in this frame.
    struct Waiting {
        std::shared_ptr<Behavior> behavior{};
        float deltaSeconds = 0.0F;
    };

    // A compiled graph that the behaviors of one file share while one of them runs it.
    struct Compiled {
        std::weak_ptr<const gltf::GltfDocument3D> objects{};
        std::size_t index = 0;
        std::uint64_t version = 0;
        std::weak_ptr<const nodes3d::BehaviorGraph3D> graph{};
    };

    // What the behaviors of every tree share. The renderer and the operations outlive it, and the copies and what they play are null once the plugin stops, after which no graph runs.
    struct Shared {
        const Renderer3D& renderer;
        const nodes3d::BehaviorOperations3D& operations;
        ModelCopies3D* copies = nullptr;
        ModelMedia3D* media = nullptr;
        ModelInstancer3D::Types types{};
        std::vector<Compiled> compiled{};
        std::vector<Waiting> waiting{};
        std::vector<Waiting> running{};

        // The count of the graphs that started, which seeds the random numbers of each one.
        std::uint64_t startCount = 0;

        // Throws `std::invalid_argument` with the rule that the graph breaks.
        [[nodiscard]] std::shared_ptr<const nodes3d::BehaviorGraph3D> compile(const std::shared_ptr<const gltf::GltfDocument3D>& objects, std::size_t index);
    };

    // One behavior, which is the values of its component. It lives in a shared pointer, so one that its own graph removes ends its update first.
    struct Behavior {
        std::shared_ptr<Shared> shared{};
        nodes3d::Node3D node{};
        std::string graph{};
        bool paused = false;
        bool alive = true;

        // Whether the graph or its listeners run, during which the player stays.
        bool running = false;
        bool restarting = false;

        // The objects of the file and the index of the graph that the player was made for, or that have the problem.
        std::shared_ptr<const gltf::GltfDocument3D> objects{};
        std::optional<std::size_t> index{};
        std::unique_ptr<ModelBehaviorTarget3D> target{};
        std::unique_ptr<nodes3d::BehaviorPlayer3D> player{};
        std::string problem{};
        bool reported = false;
        core::Signal<const Behavior3D::Event&> eventFired;

        static void describe(core::TypeBuilder<Behavior>& type);

        // Makes the target and the player of the graph unless they run it already. A graph that cannot run leaves its problem and no player.
        void prepare();
        void prepareTarget();
        void preparePlayer();

        // Runs the graph and then its listeners.
        void update(float deltaSeconds);
        void deliver();

        // Keeps a problem, which the log tells once for each graph that starts.
        void report(std::string value);

        // Throw `std::logic_error` with the problem of the behavior.
        void requireTarget() const;
        [[nodiscard]] nodes3d::BehaviorPlayer3D& requirePlayer() const;

        // The place of a variable of the graph and a property of the model. Throw as `requirePlayer` does, and `std::invalid_argument` for a name that the graph lacks and for a pointer that names nothing.
        [[nodiscard]] std::size_t getVariable(std::string_view name) const;
        [[nodiscard]] nodes3d::BehaviorTarget3D::Property getProperty(std::string_view pointer) const;
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const BehaviorComponent3D& behaviorType, std::shared_ptr<Shared> state) noexcept : ComponentPool(behaviorType), shared(std::move(state)) {}
        ~Pool() override;

        Pool(const Pool&) = delete;
        Pool& operator=(const Pool&) = delete;

        [[nodiscard]] std::size_t size() const noexcept override {
            return behaviors.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return behaviors[index].get();
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return behaviors[index].get();
        }
        void run(nodes::Phase phase, const Batch& batch) override;
        [[nodiscard]] bool isAnimating(std::span<const std::uint8_t> active) const override;

        [[nodiscard]] const std::shared_ptr<Behavior>& at(std::size_t index) const noexcept {
            return behaviors[index];
        }

      private:
        std::shared_ptr<Shared> shared;
        std::vector<std::shared_ptr<Behavior>> behaviors;
    };

    // Registers the values of a behavior in the types of the engine. The renderer and the operations must outlive the type.
    BehaviorComponent3D(core::TypeRegistry& types, const Renderer3D& drawing, const nodes3d::BehaviorOperations3D& known);

    // The copies of the models with the videos and the sounds that they play, both null once the plugin stops, with the component types that their nodes take.
    void setCopies(ModelCopies3D* value, ModelMedia3D* playing, const ModelInstancer3D::Types& kinds);

    // Finds the behavior of a component of this type, with the errors of `nodes::ComponentStore::locate`.
    [[nodiscard]] static std::shared_ptr<Behavior> find(const nodes::Component& component);

    // Finds the behavior and makes its graph ready to run.
    [[nodiscard]] static std::shared_ptr<Behavior> prepare(const nodes::Component& component);

    // The behavior of the copy of a component of the type that holds a node of the tree, with the index of the node in its file, or none.
    struct Owner {
        std::shared_ptr<Behavior> behavior{};
        std::size_t node = 0;
    };
    [[nodiscard]] static std::optional<Owner> findOwner(const std::shared_ptr<const nodes::ComponentType>& type, const nodes3d::Node3D& node);

    // Tells the behavior that a pointer hovered last that the pointer left it, unless it is `next`, which the pointer is over now, or null for none.
    void moveHover(std::int32_t controller, const std::shared_ptr<Behavior>& next);

    // Runs every behavior that updated since the last run, with its listeners. A failure of one leaves the others running and reaches the caller once they all ran.
    void runGraphs();

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "behavior3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    // A graph names its own events, so the type names none, and a component tells those of its graph.
    core::Connection listen(const nodes::Component& component, std::string_view event, nodes::ComponentEvents::Slot slot, nodes::ComponentEvents::Options options) const override;
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::Update};
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};

    std::shared_ptr<Shared> shared;

    // The behavior that each pointer is over, by the number of the pointer.
    std::vector<std::pair<std::int32_t, std::weak_ptr<Behavior>>> hovered;
};

} // namespace haylen::graphics3d
