// The command "haylen engine contract" generates this file from `engine/contract/lighting3d.json`, and the digest of the rest of the file is `10564ef36f12f6fbdb5bf1fc72152ac97f6e36fd6a38e34a90e9d0549b0094e7`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenLighting3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::lighting3d {

// The client of the service `haylen.lighting3d.LightProfiles3D`, which calls the table of its provider. The distributions of the light of real luminaires, kept until they are released or their owners end, which the point lights of `haylen.graphics3d.RenderWorlds3D` shine by.
class LightProfiles3DClient final {
  public:
    // The profile that `create` makes.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_LIGHTING3D_LIGHT_PROFILES3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.lighting3d.LightProfiles3D.Options";

        float peakIntensity{};
        varn_dataview* samples = nullptr;
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenLighting3DLightProfiles3DOptions toC(const Options& value) noexcept {
            HaylenLighting3DLightProfiles3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.peakIntensity = value.peakIntensity;
            result.samples = value.samples;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenLighting3DLightProfiles3DOptions& value) noexcept {
            Options result;
            result.peakIntensity = value.peakIntensity;
            result.samples = value.samples;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.lighting3d.LightProfiles3D";

    LightProfiles3DClient() = default;
    explicit LightProfiles3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenLighting3DLightProfiles3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const LightProfiles3DClient::Options& options) const {
        const HaylenLighting3DLightProfiles3DOptions optionsValue = LightProfiles3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    [[nodiscard]] HaylenHandle read(HaylenOwner owner, std::string_view text, std::string_view name) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->read(self, owner, haylen::core::ContractValues::toC(text), haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "read");
        return result;
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle profile) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, profile, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, owner, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return result;
    }

    void release(HaylenHandle profile) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, profile, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenLighting3DLightProfiles3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::lighting3d
