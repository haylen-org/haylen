#include "2d/nodes/ListenerComponent2D.hpp"

#include <cmath>
#include <utility>

#include "haylen/audio/SpatializerClient.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::nodes2d {

ListenerComponent2D::ListenerComponent2D(core::TypeRegistry& types, audio::MixerClient sound) : ComponentType(types.add<Settings>()), mixer(sound) {}

void ListenerComponent2D::Settings::describe(core::TypeBuilder<Settings>& type) {
    type.name("ListenerComponent2D");
    type.defaults();
    type.field<&Settings::doppler>("doppler", {.flags = {.serialize = true, .inspect = true}});
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 2D alone.
std::unique_ptr<nodes::ComponentPool> ListenerComponent2D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<NodeTree2D&>(tree), mixer);
}

ListenerComponent2D::Pool::Pool(const ListenerComponent2D& listenerType, NodeTree2D& owner, audio::MixerClient sound) : ComponentPool(listenerType), tree(owner), mixer(sound) {}

void ListenerComponent2D::Pool::add(const nodes::Node&) {
    entries.emplace_back();
}

void ListenerComponent2D::Pool::remove(std::size_t index) {
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
}

void ListenerComponent2D::Pool::apply(std::size_t) {}

// A copy measures its velocity from its own motion.
void ListenerComponent2D::Pool::copy(std::size_t index, const nodes::Node&) {
    entries.push_back({.settings = entries[index].settings, .previous = std::nullopt});
}

// A mirror turns nobody around, so a mirrored transform, whose turn reads the same as that of the opposite mirror half a circle away, takes the turn nearer to none. A character that faces the other way through a negative scale keeps its left and right.
float ListenerComponent2D::Pool::getTurn(const NodePlacement2D& placement) noexcept {
    const bool mirrored = placement.scale.x * placement.scale.y < 0.0F;
    return mirrored && std::cos(placement.rotation) < 0.0F ? placement.rotation + math::Math::kPi : placement.rotation;
}

// The up axis is the turn of the right axis of the node a quarter turn toward `y`, so the listener faces into the plane along `-z`, and a listener that comes back on measures no velocity from where it was before.
void ListenerComponent2D::Pool::run(nodes::Phase, const Batch& batch) {
    bool placed = false;
    for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
        Entry& entry = entries[index];
        if (batch.active[index] == 0) {
            entry.previous.reset();
            continue;
        }

        const NodePlacement2D placement = NodePlacement2D::of(tree.getWorldState(batch.nodes[index].getIndex()).transform);
        const math::Vec2 position = placement.position;
        math::Vec2 velocity{};
        if (entry.settings.doppler && entry.previous && batch.deltaSeconds > 0.0F) {
            velocity = (position - *entry.previous) / batch.deltaSeconds;
        }

        entry.previous = position;
        if (placed) {
            continue;
        }

        const float turn = getTurn(placement);
        const audio::SpatializerClient::Listener listener{
            .position = {position.x, position.y, 0.0F},
            .forward = math::Vec3::forward(),
            .up = {-std::sin(turn), std::cos(turn), 0.0F},
            .velocity = {velocity.x, velocity.y, 0.0F},
        };
        mixer.setListener(listener);
        placed = true;
    }
}

} // namespace haylen::nodes2d
