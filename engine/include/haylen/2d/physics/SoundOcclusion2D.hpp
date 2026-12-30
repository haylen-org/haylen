#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/RayBatch2D.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"

namespace haylen::physics {

class OccludedVoices;

} // namespace haylen::physics

namespace haylen::physics2d {

class PhysicsWorld2D;

// Muffles the voices of a mixer that obstacles of a 2D world hide from the listener, like a sound behind a wall or a pillar. After every step the world casts, in one batch, five rays from the listener to each voice it follows: one to the voice and four to points across the line to it, up to `spread` world units to each side, so an obstacle that hides part of the voice blocks part of its sound. The share of the rays that hit a body moves the occlusion of the voice toward that share times `direct` for its direct sound and times `reverb` for what it sends to reverb buses, over about `smoothing` seconds, so a voice that passes behind a pillar fades instead of snapping. Rays ignore the bodies of `ignore`, such as the body of the player and the bodies that make the sounds, the bodies outside `mask` and sensors unless `sensors` is true. A voice that ends leaves on its own, and a voice that leaves or that the occlusion still follows when it is removed hears no obstacle again. The occlusion acts every step of its world until it is removed, which the end of its world does too.
class SoundOcclusion2D final {
  public:
    struct Options {
        float direct = 1.0F;
        float reverb = 0.5F;
        float spread = 16.0F;
        float smoothing = 0.1F;
        std::uint32_t mask = ~std::uint32_t{0};
        bool sensors = false;
        std::vector<Body2D> ignore{};
    };

    // The rays that the occlusion casts for each voice.
    static constexpr std::size_t kRaysPerVoice = 5;

    // Throws `std::invalid_argument` with a sentence that names the option for a `direct` or `reverb` outside 0 to 1 and a negative or infinite `spread` or `smoothing` and a body to ignore that is not a live body of the world, and `std::logic_error` for a destroyed world.
    SoundOcclusion2D(PhysicsWorld2D& owner, audio::MixerClient sounds, Options settings);
    ~SoundOcclusion2D();

    SoundOcclusion2D(const SoundOcclusion2D&) = delete;
    SoundOcclusion2D& operator=(const SoundOcclusion2D&) = delete;

    // Stops the occlusion at once, before the object goes, and lets every voice it followed sound unoccluded. Removing a removed occlusion does nothing.
    void remove() noexcept;
    [[nodiscard]] bool isValid() const noexcept {
        return !destroyed;
    }

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }
    [[nodiscard]] PhysicsWorld2D& getWorld() const noexcept {
        return world;
    }

    // Changes the options, checked as the constructor checks them.
    void setOptions(Options value);

    // Follows a voice that plays in the plane of a 2D scene. Following a voice twice does nothing. Throws `std::invalid_argument` for a voice that does not play in the plane, and `std::logic_error` once removed.
    void addVoice(HaylenHandle voice);

    // Stops following the voice, which hears no obstacle again. Removing a voice that the occlusion does not follow does nothing.
    void removeVoice(HaylenHandle voice);

    [[nodiscard]] bool hasVoice(HaylenHandle voice) const noexcept;
    [[nodiscard]] std::size_t size() const noexcept;

    // Returns the share of the rays of the voice that hit a body, smoothed, from 0 to 1, or 0 for a voice that the occlusion does not follow.
    [[nodiscard]] float getBlocked(HaylenHandle voice) const noexcept;

  private:
    // The rays that end this many meters before the points they aim at, so the surface of the body that makes a sound never blocks it.
    static constexpr float kEndMargin = 0.05F;

    void check(const Options& value) const;
    void update(float deltaSeconds);
    void aim(std::size_t index, math::Vec2 listener, math::Vec2 target);

    PhysicsWorld2D& world;
    audio::MixerClient mixer;
    Options options;
    core::Connection hook;
    core::Connection ending;
    bool destroyed = false;
    std::unique_ptr<physics::OccludedVoices> voices;
    RayBatch2D batch;
};

} // namespace haylen::physics2d
