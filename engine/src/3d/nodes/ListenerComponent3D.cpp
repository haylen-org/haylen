#include "3d/nodes/ListenerComponent3D.hpp"

#include <utility>

#include "haylen/3d/nodes/OriginShift3D.hpp"
#include "haylen/audio/SpatializerClient.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::nodes3d {

ListenerComponent3D::ListenerComponent3D(core::TypeRegistry& types, audio::MixerClient sound) : ComponentType(types.add<Settings>()), mixer(sound) {}

void ListenerComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    type.name("ListenerComponent3D");
    type.defaults();
    type.field<&Settings::doppler>("doppler", {.flags = {.serialize = true, .inspect = true}});
}

std::unique_ptr<nodes::ComponentPool> ListenerComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<NodeTree3D&>(tree), mixer);
}

ListenerComponent3D::Pool::Pool(const ListenerComponent3D& listenerType, NodeTree3D& tree, audio::MixerClient sound) : ComponentPool(listenerType), mixer(sound) {
    shifted = tree.originShifted.connect([this](const OriginShift3D& shift) { shiftOrigin(shift.offset); }, {.priority = NodeTree3D::kPartPriority});
}

// The tree that places the listener is the world that the voices play in, so what plays at a point moves with it.
void ListenerComponent3D::Pool::shiftOrigin(const math::DVec3& offset) {
    for (Entry& entry : entries) {
        if (entry.previous) {
            entry.previous = offset.rebase(*entry.previous);
        }
    }

    if (placing) {
        mixer.shiftOrigin(offset);
    }
}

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
    placing = false;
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
        if (placing) {
            continue;
        }

        const math::Quat rotation = entry.node.getWorldRotation();
        mixer.setListener({.position = position, .forward = rotation.rotate(math::Vec3::forward()), .up = rotation.rotate(math::Vec3::up()), .velocity = velocity});
        placing = true;
    }
}

} // namespace haylen::nodes3d
