#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionFilter3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/WorldHelper3D.hpp"
#include "haylen/3d/physics/WorldState3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;

// A chain of a 3D world, such as a chain, a rope of rigid segments or a cable: links of one shape in a line from `start` to `end`, each a dynamic body joined to the next by a point joint at the end they share. It hangs from `startBody` at `start`, or from the world there with `pinStart`, and holds `endBody` at `end`, or hangs from the world there too with `pinEnd`. Light links that hold a heavy load or take a hard pull stretch, tremble and come apart, since the solver moves them much more than the load, so with `tethers` a chain that hangs from something ties each link and the end body to its start with a distance joint that lets it come no farther than its length along the chain, as the long range attachments of cloth do, which holds the chain at its length under a heavy load and a hard pull along it. A joint of the chain that breaks or goes takes the tethers past it after that step, so the pieces of a broken chain fall apart. It owns its links and joints and takes them out of the world when it is destroyed, and it must go before its world.
class Chain3D final : public WorldHelper3D {
  public:
    static constexpr int kMaxLinks = 4096;

    // A link is `shape`, standing along its own `y` from one joint to the next, or a capsule of `radius` as long as a link. Each link weighs `mass` kilograms, or the mass of its shape, and the joints of the chain break at `breakForce` newtons.
    struct Options {
        math::Vec3 start{};
        math::Vec3 end{0.0F, -1.0F, 0.0F};
        int links = 10;
        std::shared_ptr<const CollisionShape3D> shape{};
        float radius = 0.05F;
        std::optional<float> mass{};
        float linearDamping = 0.05F;
        float angularDamping = 0.2F;
        bool pinStart = false;
        bool pinEnd = false;
        std::optional<Body3D> startBody{};
        std::optional<Body3D> endBody{};
        bool tethers = true;
        std::optional<float> breakForce{};
        CollisionFilter3D filter{};
    };

    // Throws `std::invalid_argument` with a sentence that names the option for a count of links out of range, ends that coincide, a radius that is not positive, an end that both hangs from a body and is pinned, an end body that is not a live body of the world and the values that `PhysicsWorld3D::addBody` and `PhysicsWorld3D::addJoint` refuse, `std::length_error` when the world holds `maxBodies` bodies already, and `std::logic_error` once the world is destroyed. A chain that fails leaves none of its bodies in the world.
    Chain3D(PhysicsWorld3D& owner, Options settings);
    ~Chain3D() override;

    Chain3D(const Chain3D&) = delete;
    Chain3D& operator=(const Chain3D&) = delete;

    // Takes the links and joints of the chain out of the world at once. Destroying a destroyed chain, or one whose world is gone, does nothing.
    void destroy() noexcept;
    [[nodiscard]] bool isValid() const noexcept;

    [[nodiscard]] std::size_t getLinkCount() const noexcept {
        return links.size();
    }

    // Throws `std::out_of_range` for a link past the last one.
    [[nodiscard]] Body3D getLink(std::size_t index) const;

    // The joint before the link of the index, to the link before it or to the start of the chain, and with the index of the link count the joint to the end, or nothing where the chain hangs free. Throws `std::out_of_range` past the joint to the end.
    [[nodiscard]] std::optional<Joint3D> getJoint(std::size_t index) const;

    // The length of a link and of the whole chain at rest, in meters.
    [[nodiscard]] float getLinkLength() const noexcept {
        return linkLength;
    }
    [[nodiscard]] float getLength() const noexcept {
        return linkLength * static_cast<float>(links.size());
    }

    // Whether the tethers hold the chain at its length, which a chain without them, or one that hangs free, never is.
    [[nodiscard]] bool isTethered() const noexcept {
        return tethered;
    }

    // Turns the tethers off, so the chain stretches as its joints alone let it, and on again. Throws `std::logic_error` for a chain made without tethers or once it is destroyed.
    void setTethered(bool value);

    // How much longer than at rest the chain hangs, in meters: the sum of the gaps that its joints opened between the ends they join, where a joint that broke or left counts for none. Throws `std::logic_error` once the chain is destroyed.
    [[nodiscard]] float getStretch() const;

    // The state of the helper, as `WorldHelper3D` describes.
    void saveState(WorldState3D::Writer& state) const override;
    [[nodiscard]] bool restoreState(WorldState3D::Reader& state) override;
    void hashLayout(core::Fnv1a<std::uint64_t>& hash) const override;
    void hashState(core::Fnv1a<std::uint64_t>& hash) const override;

  private:
    // The name of the helper in the layout of a world.
    static constexpr std::string_view kStateKind = "chain3d";

    // A link of the chain: its body, the joint that holds it to the link before it or to the start, and its tether to the start.
    struct Link {
        Body3D body;
        std::optional<Joint3D> joint{};
        std::optional<Joint3D> tether{};
    };

    // An end of the chain as a point in the space of the body it hangs from, or a point of the world.
    struct Anchor {
        std::optional<Body3D> body{};
        math::Vec3 local{};
    };

    void check() const;
    void requireLive() const;
    void build();
    [[nodiscard]] std::shared_ptr<const CollisionShape3D> linkShape() const;
    [[nodiscard]] static Anchor anchorOn(const std::optional<Body3D>& body, math::Vec3 point);
    [[nodiscard]] static math::Vec3 pointOf(const Anchor& anchor);
    [[nodiscard]] math::Vec3 endOf(const Body3D& link, float side) const;

    void shift(math::Vec3 offset);

    // Takes out the tethers past the first joint that went, after each step.
    void cutBroken();

    PhysicsWorld3D& world;
    Options options;
    std::vector<Link> links;
    std::optional<Joint3D> endJoint{};
    std::optional<Joint3D> endTether{};
    Anchor first{};
    Anchor last{};
    float linkLength = 0.0F;
    bool tethered = false;
    bool destroyed = false;

    // How many links from the start keep their tethers, which shrinks when a joint of the chain goes.
    std::size_t cut = 0;
    core::Connection hook;
    core::Connection originHook;
};

} // namespace haylen::physics3d
