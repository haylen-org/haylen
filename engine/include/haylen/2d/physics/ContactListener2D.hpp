#pragma once

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/ContactEvent2D.hpp"

namespace haylen::physics2d {

// Takes part in the contacts of a 2D world, such as a plugin that lets bodies pass through each other by a rule of its own or makes the ice of a level slippery for some bodies. A world calls its listeners on the threads of its step, many at once, while the bodies move, so a listener compares the handles it receives and reads data of its own that does not change during a step, and never calls a method of a body or of the world. The world asks again whenever the bodies of a contact move against each other, and a contact between bodies that rest against each other keeps the answer and the material it had.
class ContactListener2D {
  public:
    // The material of one contact, which starts as the bodies combine their own.
    struct Settings {
        float friction = 0.0F;
        float restitution = 0.0F;
    };

    ContactListener2D() = default;
    virtual ~ContactListener2D() = default;

    ContactListener2D(const ContactListener2D&) = delete;
    ContactListener2D& operator=(const ContactListener2D&) = delete;

    // Tells whether two bodies whose filters collide may touch. A pair that a listener refuses does not touch in that step.
    [[nodiscard]] virtual bool validate(const Body2D& first, const Body2D& second);

    // Changes the friction and restitution of a contact that begins or continues, which comes with its normal, approach speed and points, whose impulses are still zero.
    virtual void adjust(const ContactEvent2D& contact, Settings& settings);
};

} // namespace haylen::physics2d
