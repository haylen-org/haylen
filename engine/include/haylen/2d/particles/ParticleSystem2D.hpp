#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/particles/ParticleEffect2D.hpp"
#include "haylen/2d/particles/ParticleEmitter2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::graphics2d {
class Renderer2D;
}

namespace haylen::particles2d {

// The emitters of an effect, which update, draw, move, scale, turn, mirror and restart together, such as the flash, fireball, smoke and debris of an explosion. Every emitter sits at its offset from the position of the system and draws in the order the effect lists it.
class ParticleSystem2D final {
    // A component whose node comes on again starts from where the node stands.
    friend class ParticlesComponent2D;

  public:
    // Throws what `ParticleEmitter2D` throws for the configuration of each emitter.
    explicit ParticleSystem2D(const ParticleEffect2D& effect, std::uint64_t seed = 0, const std::shared_ptr<GpuSimulation2D>& gpu = {});

    void update(float deltaSeconds);
    void update(float deltaSeconds, core::JobSystem& jobs);
    void draw(graphics2d::Renderer2D& renderer) const;
    void restart();
    void clear() noexcept;

    [[nodiscard]] std::size_t getCount() const noexcept;

    // The area of the world that the emitters draw into together, as `ParticleEmitter2D::getDrawnArea` tells it, or nothing while one of them does not know its own.
    [[nodiscard]] std::optional<math::Rect2D> getDrawnArea() const;
    [[nodiscard]] bool isAlive() const noexcept;
    [[nodiscard]] bool isEmitting() const noexcept;
    void setEmitting(bool value);

    [[nodiscard]] std::size_t getEmitterCount() const noexcept {
        return parts.size();
    }
    [[nodiscard]] const std::shared_ptr<ParticleEmitter2D>& getEmitter(std::size_t index) const;
    [[nodiscard]] const std::string& getName(std::size_t index) const;

    // Returns the emitter with the name, or nothing when no emitter has it.
    [[nodiscard]] std::shared_ptr<ParticleEmitter2D> findEmitter(std::string_view name) const;

    // The place of the system, whose setters move every emitter at once, so a burst right after leaves from there.
    [[nodiscard]] math::Vec2 getPosition() const noexcept {
        return position;
    }
    void setPosition(math::Vec2 value) noexcept;
    [[nodiscard]] float getX() const noexcept {
        return position.x;
    }
    void setX(float value) noexcept;
    [[nodiscard]] float getY() const noexcept {
        return position.y;
    }
    void setY(float value) noexcept;
    [[nodiscard]] float getScale() const noexcept {
        return scale;
    }
    void setScale(float value) noexcept;
    [[nodiscard]] float getRotation() const noexcept {
        return rotation;
    }
    void setRotation(float value) noexcept;
    [[nodiscard]] bool isMirrored() const noexcept {
        return mirrored;
    }
    void setMirrored(bool value) noexcept;

  private:
    struct Part {
        std::string name{};
        math::Vec2 offset{};
        float scale = 1.0F;
        std::shared_ptr<ParticleEmitter2D> emitter;
    };

    // Places every emitter at its offset, mirrored, turned and scaled with the system.
    void place() noexcept;

    // Places the emitters without spawning anything along the way they went while the system rested.
    void hold();

    // Places the emitters after a rest that nobody saw, with the particles that each had around it, and the `turn` that the system made meanwhile.
    void carry(float turn) noexcept;

    // Whether the particles of every emitter look the same whichever way the system turns, and whether every emitter that does not turns its particles with the system as a whole.
    [[nodiscard]] bool isSameTurned() const noexcept;
    [[nodiscard]] bool turnsWhole() const noexcept;

    // Whether every emitter that still plays goes on until the app stops it, the seconds in which the particles take their whole room and the count of the changes that code asked for.
    [[nodiscard]] bool isEndless() const noexcept;
    [[nodiscard]] float getSettleSeconds() const noexcept;
    [[nodiscard]] std::uint64_t getChanges() const noexcept;
    void advance(float deltaSeconds, core::JobSystem* jobs);

    math::Vec2 position{};
    float scale = 1.0F;
    float rotation = 0.0F;
    bool mirrored = false;
    std::vector<Part> parts;
};

} // namespace haylen::particles2d
