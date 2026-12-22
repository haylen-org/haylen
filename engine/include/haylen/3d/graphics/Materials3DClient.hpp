// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `84189747c25118e2ba75a3162dd513f09cb65da6b435c3e2200a42751f98d613`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

// The client of the service `haylen.graphics3d.Materials3D`, which calls the table of its provider. The materials of plugins, each one how a surface of a mesh draws, kept until it is released or its owner ends, which the passes of `Passes3D` draw with. A material with a surface shader of its own draws through it in place of the standard surface, with the values that `set` gives its uniforms.
class Materials3DClient final {
  public:
    // How light reaches a surface.
    enum class Model : std::uint32_t {
        Lit,
        Unlit,
    };

    // How the alpha of a surface draws, which also picks the queue it draws in.
    enum class AlphaMode : std::uint32_t {
        Opaque,
        Mask,
        Hashed,
        Blend,
    };

    // How a material draws.
    struct Options {
        std::span<const std::byte> shader{};
        Materials3DClient::Model model{};
        haylen::math::Color baseColor{};
        float metallic{};
        float roughness{};
        haylen::math::Color emissiveColor{};
        float emissiveStrength{};
        Materials3DClient::AlphaMode alphaMode{};
        float alphaCutoff{};
        bool doubleSided{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DMaterials3DOptions toC(const Options& value) noexcept {
            HaylenGraphics3DMaterials3DOptions result{};
            result.header.type = HAYLEN_GRAPHICS3D_MATERIALS3D_OPTIONS_TYPE;
            result.header.next = value.next;
            result.shader = haylen::core::ContractValues::toC(value.shader);
            result.model = static_cast<std::uint32_t>(value.model);
            result.baseColor = haylen::core::ContractValues::toC(value.baseColor);
            result.metallic = value.metallic;
            result.roughness = value.roughness;
            result.emissiveColor = haylen::core::ContractValues::toC(value.emissiveColor);
            result.emissiveStrength = value.emissiveStrength;
            result.alphaMode = static_cast<std::uint32_t>(value.alphaMode);
            result.alphaCutoff = value.alphaCutoff;
            result.doubleSided = value.doubleSided;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenGraphics3DMaterials3DOptions& value) noexcept {
            Options result;
            result.shader = haylen::core::ContractValues::fromC(value.shader);
            result.model = static_cast<Materials3DClient::Model>(value.model);
            result.baseColor = haylen::core::ContractValues::fromC(value.baseColor);
            result.metallic = value.metallic;
            result.roughness = value.roughness;
            result.emissiveColor = haylen::core::ContractValues::fromC(value.emissiveColor);
            result.emissiveStrength = value.emissiveStrength;
            result.alphaMode = static_cast<Materials3DClient::AlphaMode>(value.alphaMode);
            result.alphaCutoff = value.alphaCutoff;
            result.doubleSided = value.doubleSided;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics3d.Materials3D";

    Materials3DClient() = default;
    explicit Materials3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DMaterials3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Materials3DClient::Options& options) const {
        const HaylenGraphics3DMaterials3DOptions optionsValue = Materials3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void release(HaylenHandle material) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, material, failure.getError());
        failure.check(code, kName, "release");
    }

    void set(HaylenHandle material, std::string_view name, std::span<const float> values) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->set(self, material, haylen::core::ContractValues::toC(name), values.data(), values.size(), failure.getError());
        failure.check(code, kName, "set");
    }

  private:
    const HaylenGraphics3DMaterials3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Materials3DClient::Model> : EnumTable<haylen::graphics3d::Materials3DClient::Model> {
    static constexpr std::array<Entry, 2> kNames{{{"lit", Value::Lit}, {"unlit", Value::Unlit}}};
};

template <> struct EnumNames<haylen::graphics3d::Materials3DClient::AlphaMode> : EnumTable<haylen::graphics3d::Materials3DClient::AlphaMode> {
    static constexpr std::array<Entry, 4> kNames{{{"opaque", Value::Opaque}, {"mask", Value::Mask}, {"hashed", Value::Hashed}, {"blend", Value::Blend}}};
};

} // namespace haylen::core
