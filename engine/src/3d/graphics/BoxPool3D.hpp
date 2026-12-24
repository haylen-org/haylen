#pragma once

#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "3d/graphics/MeshComponent3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics3d {

// The components of one tree that fill a box around their nodes with light or fog, for `ReflectionProbeComponent3D`, `LightProbeGridComponent3D` and `FogVolumeComponent3D`. A kind names the settings of its component, whose `value` holds the options, the options themselves, the handle in the render world, the functions of the world that add, change and remove one, with the one that refreshes it where the world captures it, and `scale`, which scales what the box holds besides its size.
template <typename Kind> class BoxPool3D final : public nodes::ComponentPool {
  public:
    using Settings = typename Kind::Settings;
    using Value = typename Kind::Value;
    using Instance = typename Kind::Instance;

    BoxPool3D(const nodes::ComponentType& componentType, std::shared_ptr<const MeshComponent3D> meshType, nodes3d::NodeTree3D& owner) : ComponentPool(componentType), meshes(std::move(meshType)), tree(owner) {}

    ~BoxPool3D() override {
        releaseAll();
    }
    BoxPool3D(const BoxPool3D&) = delete;
    BoxPool3D& operator=(const BoxPool3D&) = delete;

    // The options of a component, and the options that it takes from now on, whose position and rotation come from the node. Options that fail their checks leave those that the component had. A refresh captures the world again. Each throws as `nodes::ComponentStore::locate` does.
    [[nodiscard]] static Value get(const nodes::Component& component) {
        const auto [pool, index] = locate(component);
        return pool.entries[index].settings.value;
    }
    static void set(const nodes::Component& component, const Value& value) {
        static_cast<void>(Value::check(value));
        const auto [pool, index] = locate(component);
        pool.entries[index].settings.value = value;
        pool.apply(index);
    }

    // A component that has not joined a world yet captures it once it does.
    static void refresh(const nodes::Component& component) {
        const auto [pool, index] = locate(component);
        const Entry& entry = pool.entries[index];
        if (entry.instance && pool.attached) {
            ((*pool.attached).*Kind::kRefresh)(*entry.instance);
        }
    }

    [[nodiscard]] std::size_t size() const noexcept override {
        return entries.size();
    }

    void add(const nodes::Node& node) override {
        entries.push_back({.node = nodes3d::Node3D::from(node)});
    }

    // The store runs no phase for a type without components, so a component that leaves takes its box out of the world itself.
    void remove(std::size_t index) override {
        release(entries[index]);
        if (index != entries.size() - 1) {
            entries[index] = std::move(entries.back());
        }

        entries.pop_back();
    }

    [[nodiscard]] void* getValues(std::size_t index) noexcept override {
        return &entries[index].settings;
    }
    [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
        return &entries[index].settings;
    }

    // A component that has not joined a world yet takes the checks of the world now, so its values fail where they are written.
    void apply(std::size_t index) override {
        Entry& entry = entries[index];
        static_cast<void>(Value::check(entry.settings.value));
        if (entry.instance && attached && entry.node.isValid()) {
            place(entry, entry.node.isWorldEnabled());
        }
    }

    // A clone holds what no property of the component names too, such as an environment or baked light, and joins the world at the next run.
    void copy(std::size_t index, const nodes::Node& node) override {
        Settings settings = entries[index].settings;
        add(node);
        entries.back().settings = std::move(settings);
    }

    // Places the box of every component at its node, hidden for a node that is off. A tree that changes its world takes them out of the world it left, and they join the new one in the same run.
    void run(nodes::Phase, const Batch& batch) override {
        const std::shared_ptr<RenderWorld3D> world = meshes->find(tree);
        if (world != attached) {
            releaseAll();
            attached = world;
        }

        if (!world) {
            return;
        }

        for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
            place(entries[index], batch.active[index] != 0);
        }
    }

  private:
    // One component: its node, its values and its handle in the render world of its tree.
    struct Entry {
        nodes3d::Node3D node{};
        Settings settings{};
        std::optional<Instance> instance{};
    };

    // The pool of a component and its place in it.
    [[nodiscard]] static std::pair<BoxPool3D&, std::size_t> locate(const nodes::Component& component) {
        const nodes::Node& node = component.getNode();
        const nodes::ComponentStore::Place found = node.getTree().getComponents().locate(node, *component.getType());
        return {static_cast<BoxPool3D&>(found.pool), found.index};
    }

    // The options at the world transform of the node, whose scale multiplies the size of the box. A node whose scale is 0 along an axis has no box, so it does not show.
    [[nodiscard]] static Value placeAt(const Value& value, const nodes3d::Node3D& node) {
        const math::Vec3 scale = node.getWorldScale();
        const math::Vec3 size{value.size.x * std::abs(scale.x), value.size.y * std::abs(scale.y), value.size.z * std::abs(scale.z)};
        Value placed = value;
        placed.position = node.getWorldPosition();
        placed.rotation = node.getWorldRotation();
        Kind::scale(placed, scale);
        if (size.x > 0.0F && size.y > 0.0F && size.z > 0.0F) {
            placed.size = size;
        } else {
            placed.visible = false;
        }

        return placed;
    }

    void place(Entry& entry, bool active) {
        Value placed = placeAt(entry.settings.value, entry.node);
        placed.visible = placed.visible && active;
        if (entry.instance) {
            ((*attached).*Kind::kSet)(*entry.instance, placed);
            return;
        }

        entry.instance = ((*attached).*Kind::kAdd)(placed);
    }

    void releaseAll() {
        for (Entry& entry : entries) {
            release(entry);
        }
    }

    void release(Entry& entry) {
        if (entry.instance && attached) {
            ((*attached).*Kind::kRemove)(*entry.instance);
        }

        entry.instance.reset();
    }

    std::shared_ptr<const MeshComponent3D> meshes;
    nodes3d::NodeTree3D& tree;
    std::vector<Entry> entries;
    std::shared_ptr<RenderWorld3D> attached;
};

} // namespace haylen::graphics3d
