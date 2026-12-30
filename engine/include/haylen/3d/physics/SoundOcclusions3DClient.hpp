// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `b1ace46095ab052d22b097cfe4b515b47d99869bd5aa07b9929580edb6dc7582`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics3d {

// The client of the service `haylen.physics3d.SoundOcclusions3D`, which calls the table of its provider. The occlusions of sounds that plugins add to the 3D worlds, which muffle the voices of the mixer that bodies hide from the listener, such as a sound behind a wall. After every step an occlusion casts five rays from the listener to each voice that it follows, and the share of them that hit a body sets the occlusion of the voice. An occlusion that was removed, or whose owner or world ended, fails with `stale`.
class SoundOcclusions3DClient final {
  public:
    // How an occlusion muffles the voices, whose every option counts as it is.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SOUND_OCCLUSIONS3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.SoundOcclusions3D.Options";

        float direct{};
        float reverb{};
        float spread{};
        float smoothing{};
        std::uint32_t mask{};
        bool sensors{};
        std::span<const HaylenHandle> ignore{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSoundOcclusions3DOptions toC(const Options& value) noexcept {
            HaylenPhysics3DSoundOcclusions3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.direct = value.direct;
            result.reverb = value.reverb;
            result.spread = value.spread;
            result.smoothing = value.smoothing;
            result.mask = value.mask;
            result.sensors = value.sensors;
            result.ignore = value.ignore.data();
            result.ignoreCount = value.ignore.size();
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenPhysics3DSoundOcclusions3DOptions& value) noexcept {
            Options result;
            result.direct = value.direct;
            result.reverb = value.reverb;
            result.spread = value.spread;
            result.smoothing = value.smoothing;
            result.mask = value.mask;
            result.sensors = value.sensors;
            result.ignore = value.ignoreCount == 0 ? std::span<const HaylenHandle>() : std::span<const HaylenHandle>(value.ignore, value.ignoreCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics3d.SoundOcclusions3D";

    SoundOcclusions3DClient() = default;
    explicit SoundOcclusions3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DSoundOcclusions3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] SoundOcclusions3DClient::Options getDefaultOptions() const noexcept {
        HaylenPhysics3DSoundOcclusions3DOptions result{};
        table->getDefaultOptions(self, &result);
        return SoundOcclusions3DClient::Options::fromC(result);
    }

    HaylenHandle add(HaylenHandle world, HaylenOwner owner, const SoundOcclusions3DClient::Options& options) const {
        const HaylenPhysics3DSoundOcclusions3DOptions optionsValue = SoundOcclusions3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, world, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void configure(HaylenHandle occlusion, const SoundOcclusions3DClient::Options& options) const {
        const HaylenPhysics3DSoundOcclusions3DOptions optionsValue = SoundOcclusions3DClient::Options::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->configure(self, occlusion, &optionsValue, failure.getError());
        failure.check(code, kName, "configure");
    }

    void addVoice(HaylenHandle occlusion, HaylenHandle voice) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addVoice(self, occlusion, voice, failure.getError());
        failure.check(code, kName, "addVoice");
    }

    void removeVoice(HaylenHandle occlusion, HaylenHandle voice) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeVoice(self, occlusion, voice, failure.getError());
        failure.check(code, kName, "removeVoice");
    }

    [[nodiscard]] float getBlocked(HaylenHandle occlusion, HaylenHandle voice) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBlocked(self, occlusion, voice, &result, failure.getError());
        failure.check(code, kName, "getBlocked");
        return result;
    }

    void remove(HaylenHandle occlusion) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, occlusion, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenPhysics3DSoundOcclusions3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d
