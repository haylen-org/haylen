#pragma once

#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

#include "3d/graphics/MeshComponent3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/nodes/ComponentPool.hpp"

namespace haylen::graphics3d {

// The components of a tree that each show one `Sprite3D`, `Text3D` or `GuiPanel3D` at their node: `Settings` holds the values of a component, `Source` what it draws with besides them, such as a texture made in code, and `Drawn` is the class of what they show. After the scenes update, in every frame, it follows the render world of the tree and places what every component shows, which leaves the world while its node is off.
template <typename Settings, typename Source, typename Drawn> class BillboardPool3D : public nodes::ComponentPool {
  public:
    BillboardPool3D(const nodes::ComponentType& componentType, std::shared_ptr<const MeshComponent3D> meshType, nodes3d::NodeTree3D& owner) : ComponentPool(componentType), meshes(std::move(meshType)), tree(owner) {}

    ~BillboardPool3D() override {
        releaseAll();
    }

    [[nodiscard]] std::size_t size() const noexcept final {
        return entries.size();
    }

    void add(const nodes::Node& node) final {
        entries.push_back({.node = nodes3d::Node3D::from(node)});
    }

    // The store runs no phase for a type without components, so a component that leaves takes what it shows out of the world itself.
    void remove(std::size_t index) final {
        release(entries[index]);
        if (index != entries.size() - 1) {
            entries[index] = std::move(entries.back());
        }

        entries.pop_back();
    }

    [[nodiscard]] void* getValues(std::size_t index) noexcept final {
        return &entries[index].settings;
    }
    [[nodiscard]] const void* getValues(std::size_t index) const noexcept final {
        return &entries[index].settings;
    }

    void apply(std::size_t index) final {
        refresh(entries[index]);
    }

    // A clone draws with what its source draws with, such as a texture made in code, and joins the world at the next run.
    void copy(std::size_t index, const nodes::Node& node) final {
        entries.push_back({.node = nodes3d::Node3D::from(node), .settings = entries[index].settings, .source = entries[index].source});
        refresh(entries.back());
    }

    // A tree that changes its world takes what its components show out of the world it left, and all of it joins the new world in the same run.
    void run(nodes::Phase, const Batch& batch) final {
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

    [[nodiscard]] Settings& getSettings(std::size_t index) noexcept {
        return entries[index].settings;
    }
    [[nodiscard]] Source& getSource(std::size_t index) noexcept {
        return entries[index].source;
    }

  protected:
    // One component: its node, its values, what it draws with, and what it shows, or null while it has nothing to show.
    struct Entry {
        nodes3d::Node3D node{};
        Settings settings{};
        Source source{};
        std::shared_ptr<Drawn> drawn{};
        math::Mat4 placed = math::Mat4::identity();
    };

    [[nodiscard]] Entry& getEntry(std::size_t index) noexcept {
        return entries[index];
    }

    // Makes what the component shows follow its values, and leaves it null for nothing to show. Throws for values that do not load or do not go together, and leaves what shows as it was.
    virtual void refresh(Entry& entry) = 0;

    // Takes what a component shows out of the world that holds it.
    void release(Entry& entry) noexcept {
        if (!entry.drawn) {
            return;
        }

        meshes->forgetPart(*entry.drawn);
        if (attached && entry.drawn->isInWorld()) {
            attached->removePart(*entry.drawn);
        }
    }

  private:
    void releaseAll() noexcept {
        for (Entry& entry : entries) {
            release(entry);
        }
    }

    void place(Entry& entry, bool active) {
        if (!entry.drawn) {
            return;
        }

        if (!active) {
            release(entry);
            return;
        }

        if (const math::Mat4 transform = entry.node.getWorldMatrix(); transform != entry.placed) {
            entry.drawn->setTransform(transform);
            entry.placed = transform;
        }

        entry.drawn->setClipGroup(meshes->findClipGroup(entry.node));
        if (!entry.drawn->isInWorld()) {
            attached->addPart(entry.drawn);
            meshes->keepPart(*entry.drawn, entry.node);
        }
    }

    std::shared_ptr<const MeshComponent3D> meshes;
    nodes3d::NodeTree3D& tree;
    std::vector<Entry> entries;
    std::shared_ptr<RenderWorld3D> attached;
};

} // namespace haylen::graphics3d
