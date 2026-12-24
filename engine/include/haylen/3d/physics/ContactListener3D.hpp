#pragma once

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/ContactEvent3D.hpp"

namespace haylen::physics3d {

// Takes part in the contacts of a 3D world, such as a plugin that lets bodies pass through each other by a rule of its own or makes the ice of a level slippery for some bodies. A world calls its listeners on the threads of its step, many at once, while the bodies move, so a listener compares the handles it receives and reads data of its own that does not change during a step, and never calls a method of a body or of the world.
class ContactListener3D {
  public:
    // The material of one contact, which starts as the bodies combine their own.
    struct Settings {
        float friction = 0.0F;
        float restitution = 0.0F;
    };

    ContactListener3D() = default;
    virtual ~ContactListener3D() = default;

    ContactListener3D(const ContactListener3D&) = delete;
    ContactListener3D& operator=(const ContactListener3D&) = delete;

    // Tells whether two bodies whose filters collide may touch. A pair that a listener refuses does not touch in that step, and the world asks again in each step that their bounds overlap.
    [[nodiscard]] virtual bool validate(const Body3D& first, const Body3D& second);

    // Changes the friction and restitution of a contact that begins or continues, which comes with its normal, approach speed and points, whose impulses are still zero.
    virtual void adjust(const ContactEvent3D& contact, Settings& settings);
};

} // namespace haylen::physics3d
