#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/ai/Perception.hpp"
#include "haylen/ai/PerceptionClock.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

class Hearing2D;
class Sight2D;
class PhysicsWorld2D;

// The senses of the agents of one 2D world, which look and listen after every step of the world in C++ and publish what they find into the perception of each agent, in world units. Every sight finds the bodies in reach of its eye with the broad phase and casts its rays of line of sight, and the sights of a step spread over the job system of the world. Every hearing hears the noises reported since the step before within its range and theirs. Then each perception that a sense ever published into updates once with the time of the step while somebody uses it, on the first senses that it serves, so its events are ready when the step returns and a target is lost once its last sense ended too. Positions reach the perceptions with a z of 0. The senses act every step of their world until they are destroyed or their world ends, and must go before their world, and their sights and hearings before them.
class Senses2D final {
  public:
    // A noise heard as far as `range` world units, where it fades to nothing, as loud as `loudness` from 0 to 1 at its position. The body that made it is the target its hearers perceive, and its team is the category of the first shape of that body unless `team` names one. A noise without a body is perceived as the target `ai::Perception::kUnknownTarget`, and a noise without a team reaches every hearing.
    struct Noise {
        math::Vec2 position;
        float range = 300.0F;
        float loudness = 1.0F;
        std::optional<Body2D> source{};
        std::optional<std::uint32_t> team{};
    };

    // Throws `std::logic_error` for a destroyed world.
    explicit Senses2D(PhysicsWorld2D& owner);
    ~Senses2D();

    Senses2D(const Senses2D&) = delete;
    Senses2D& operator=(const Senses2D&) = delete;

    // Stops the senses at once, before the object goes, as the end of their world does, and loses the targets in view in their perceptions. Destroying destroyed senses does nothing.
    void destroy() noexcept;
    [[nodiscard]] bool isValid() const noexcept {
        return !destroyed;
    }

    // Takes a noise that the hearings hear in the next step. Throws `std::invalid_argument` for a position that is not finite, a range that is not a finite number above zero, a loudness out of 0 to 1 and a source that is not a live body of the world.
    void reportNoise(const Noise& noise);

    [[nodiscard]] PhysicsWorld2D& getWorld() const noexcept {
        return world;
    }
    [[nodiscard]] std::size_t getSightCount() const noexcept {
        return sights.size();
    }
    [[nodiscard]] std::size_t getHearingCount() const noexcept {
        return hearings.size();
    }

    // The perceptions that the last step updated, each once, or that the end of the senses did.
    [[nodiscard]] const std::vector<ai::Perception*>& getPerceptions() const noexcept {
        return perceptionClock.getUpdated();
    }

  private:
    friend class Sight2D;
    friend class Hearing2D;

    // A noise of a step with its team and the handle of its source, which the frame thread reads before the hearings measure it side by side.
    struct HeardNoise {
        math::Vec2 position;
        float range = 0.0F;
        float loudness = 0.0F;
        std::uint32_t team = 0;
        std::optional<std::uint64_t> source{};
    };

    // The sights and hearings that one thread of the job system takes at a time in a step.
    static constexpr std::size_t kSightChunk = 16;

    // A target this close to an eye or a noise this close to an ear needs no line, in world units.
    static constexpr float kTouching = 1.0e-3F;

    void requireLive() const;
    void step(float deltaSeconds);
    void look();
    void listen();

    PhysicsWorld2D& world;
    core::Connection hook;
    core::Connection destroyHook;
    bool destroyed = false;
    std::vector<Sight2D*> sights;
    std::vector<Hearing2D*> hearings;
    std::vector<Noise> noises;

    // The storage that each step reuses, so a step that repeats allocates nothing.
    std::vector<Sight2D*> looking;
    std::vector<HeardNoise> heard;
    ai::PerceptionClock perceptionClock;
};

} // namespace haylen::physics2d
