#include "3d/nodes/ListenerComponent3D.hpp"

#include <utility>

#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Listener.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::nodes3d {

ListenerComponent3D::ListenerComponent3D(core::TypeRegistry& types, audio::Audio& sound) : ComponentType(types.add<Settings>()), audio(sound) {}

void ListenerComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    type.name("ListenerComponent3D");
    type.defaults();
    type.field<&Settings::doppler>("doppler", {.flags = {.serialize = true, .inspect = true}});
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> ListenerComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<NodeTree3D&>(tree), audio);
}

ListenerComponent3D::Pool::Pool(const ListenerComponent3D& listenerType, NodeTree3D& owner, audio::Audio& sound) : ComponentPool(listenerType), tree(owner), audio(sound) {}

void ListenerComponent3D::Pool::add(const nodes::Node& node) {
    entries.push_back({.node = Node3D::from(node)});
}

void ListenerComponent3D::Pool::remove(std::size_t index) {
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
}

void ListenerComponent3D::Pool::apply(std::size_t) {}

// A copy measures its velocity from its own motion.
void ListenerComponent3D::Pool::copy(std::size_t index, const nodes::Node& node) {
    entries.push_back({.settings = entries[index].settings, .node = Node3D::from(node)});
}

// A listener that comes back on measures no velocity from where it was before.
void ListenerComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    tree.update();
    bool placed = false;
    for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
        Entry& entry = entries[index];
        if (batch.active[index] == 0) {
            entry.previous.reset();
            continue;
        }

        const math::Vec3 position = entry.node.getWorldPosition();
        math::Vec3 velocity{};
        if (entry.settings.doppler && entry.previous && batch.deltaSeconds > 0.0F) {
            velocity = (position - *entry.previous) / batch.deltaSeconds;
        }

        entry.previous = position;
        if (placed) {
            continue;
        }

        const math::Quat rotation = entry.node.getWorldRotation();
        audio.getMixer().setListener({.position = position, .forward = rotation.rotate(math::Vec3::forward()), .up = rotation.rotate(math::Vec3::up()), .velocity = velocity});
        placed = true;
    }
}

} // namespace haylen::nodes3d
