#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/audio/Emitter.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::nodes3d {

// The `sound3d` component type of 3D nodes: a voice of the audio of the app that sounds from the world position of its node after the scenes update and faces the `-z` of the node with its cone. It plays while its node is active and `playing` is on, from `startAt` each time it begins, and a sound that does not loop plays once until it begins again.
class SoundComponent3D final : public nodes::ComponentType {
  public:
    // The values of a sound. The sound loads by its package path, the bus is the name of a bus of the mixer, the volume, pitch and loop are those of a play, `startAt` is the second of the sound that it begins at, which wraps around the end of a sound that loops and plays nothing past the end of one that does not, the angles and gains are those of the cone of the emitter, and `doppler` gives the mixer the velocity that it measures from the motion of the node.
    struct Settings {
        std::string sound{};
        std::string bus{"sfx"};
        float volume = 1.0F;
        float pitch = 1.0F;
        bool loop = true;
        bool playing = true;
        float startAt = 0.0F;
        float innerAngle = math::Math::kTau;
        float outerAngle = math::Math::kTau;
        float outerGain = 0.0F;
        float outerHighGain = 1.0F;
        bool doppler = true;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // One sound: its settings, its node, the sound, bus and loop that the settings gave it when they last applied, the voice that plays it and whether it began, so a sound that does not loop stays finished until it begins again, and how many times `playing` went off.
    struct Entry {
        Settings settings{};
        Node3D node{};
        audio::Sound sound{};
        std::string soundPath{};
        HaylenHandle bus{};
        bool loop = true;
        std::optional<HaylenHandle> voice{};
        bool begun = false;
        std::uint64_t stops = 0;
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const SoundComponent3D& soundType, audio::MixerClient sound, assets::Manager& manager);
        ~Pool() override;

        Pool(const Pool&) = delete;
        Pool& operator=(const Pool&) = delete;

        [[nodiscard]] std::size_t size() const noexcept override {
            return entries.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return &entries[index].settings;
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return &entries[index].settings;
        }

        // Loads the sound that the settings name and checks the rest, which throws as the assets of the engine and the mixer do for a sound that does not load or values that cannot play. A voice whose sound, bus or loop changes begins again, one whose volume or pitch changes keeps playing with them, and one whose `playing` goes off stops at once, so it begins again when `playing` comes back in the same frame. A new `startAt` waits until the sound begins.
        void apply(std::size_t index) override;
        void copy(std::size_t index, const nodes::Node& node) override;

        // How many times `playing` was turned off, which tells a part that turned a sound on, such as a timeline player, whether another part took the sound over since.
        [[nodiscard]] std::uint64_t getStops(std::size_t index) const noexcept {
            return entries[index].stops;
        }

        // Starts and stops the voices as their nodes and settings ask, and moves each voice to its node.
        void run(nodes::Phase phase, const Batch& batch) override;

      private:
        [[nodiscard]] static audio::Emitter makeEmitter(const Entry& entry);
        [[nodiscard]] static audio::MixerClient::PlayOptions makeOptions(const Entry& entry);
        void startVoice(Entry& entry);
        [[nodiscard]] HaylenHandle findBus(const std::string& name) const;
        void stopVoice(Entry& entry);

        audio::MixerClient mixer;
        assets::Manager& assets;
        std::vector<Entry> entries;
    };

    // Registers the values of a sound in the types of the engine, plays through the mixer of the app and loads sounds through the assets of the engine.
    SoundComponent3D(core::TypeRegistry& types, audio::MixerClient sound, assets::Manager& manager);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "sound3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::AfterTransforms};

    audio::MixerClient mixer;
    assets::Manager& assets;
};

} // namespace haylen::nodes3d
