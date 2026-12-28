// The command "haylen engine contract" generates this file from `engine/contract/lighting3d.json`, and the digest of the rest of the file is `51db01d254bafd461cf521b9bb02d262d1ddfd07eb9ad24a877fd0078a4294c1`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenLighting3D.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::lighting3d {

// The client of the service `haylen.lighting3d.LightProbes3D`, which calls the table of its provider. The light that a tool or a plugin baked for the probes of a grid, kept until it is released or its owner ends. A `lightProbeGrid3d` component gives it in place of captures of the world, along its own axes.
class LightProbes3DClient final {
  public:
    // The probes that `create` makes.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_LIGHTING3D_LIGHT_PROBES3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.lighting3d.LightProbes3D.Options";

        std::uint32_t countX{};
        std::uint32_t countY{};
        std::uint32_t countZ{};
        varn_dataview* harmonics = nullptr;
        varn_dataview* weights = nullptr;
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenLighting3DLightProbes3DOptions toC(const Options& value) noexcept {
            HaylenLighting3DLightProbes3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.countX = value.countX;
            result.countY = value.countY;
            result.countZ = value.countZ;
            result.harmonics = value.harmonics;
            result.weights = value.weights;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenLighting3DLightProbes3DOptions& value) noexcept {
            Options result;
            result.countX = value.countX;
            result.countY = value.countY;
            result.countZ = value.countZ;
            result.harmonics = value.harmonics;
            result.weights = value.weights;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.lighting3d.LightProbes3D";

    LightProbes3DClient() = default;
    explicit LightProbes3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenLighting3DLightProbes3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const LightProbes3DClient::Options& options) const {
        const HaylenLighting3DLightProbes3DOptions optionsValue = LightProbes3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void setOfComponent(HaylenHandle probes, std::uint64_t tree, std::uint64_t node) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setOfComponent(self, probes, tree, node, failure.getError());
        failure.check(code, kName, "setOfComponent");
    }

    [[nodiscard]] HaylenHandle getOfComponent(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getOfComponent(self, tree, node, owner, &result, failure.getError());
        failure.check(code, kName, "getOfComponent");
        return result;
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle probes) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, probes, &result, failure.getError());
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

    void release(HaylenHandle probes) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, probes, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenLighting3DLightProbes3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::lighting3d
