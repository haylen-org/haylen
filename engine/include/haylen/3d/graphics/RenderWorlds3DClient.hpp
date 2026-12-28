// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `bfb8d0b200d0e7aae48e5f1dee94edfa91abd948767d340a6c413e67b3ca9f46`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The client of the service `haylen.graphics3d.RenderWorlds3D`, which calls the table of its provider. What the 3D renderer draws: worlds of instances of meshes and models, placed in meters, with the lights that light them, which the views of `Views3D` and the views of scripts show. A plugin makes a world of its own or takes the one of the tree of a scene, whose nodes and instances then show together. The other parts of a world, such as its environment, decals, fog and probes, are components of nodes, which `haylen.nodes.Trees.addComponent` adds to the tree of that world. An instance and a light live until they are removed, their owner ends or their world is gone.
class RenderWorlds3DClient final {
  public:
    // Where a light shines from.
    enum class LightType : std::uint32_t {
        Directional,
        Point,
        Spot,
        Ambient,
        Hemisphere,
        Rectangle,
        Disk,
    };

    // What the intensity of a light counts.
    enum class IntensityUnit : std::uint32_t {
        Standard,
        Lumens,
    };

    // How the edges of shadows soften.
    enum class ShadowFilter : std::uint32_t {
        Automatic,
        Pcf,
        Pcss,
        Vsm,
        Evsm,
    };

    // How a light casts shadows.
    enum class ShadowMethod : std::uint32_t {
        Map,
        Volume,
        Planar,
    };

    // The body that a directional light shows as in a sky.
    enum class SkyBody : std::uint32_t {
        Auto,
        Sun,
        Moon,
        None,
    };

    // The channel of the baked shadow masks that holds the shadows of a light.
    enum class ShadowMask : std::uint32_t {
        None,
        Red,
        Green,
        Blue,
        Alpha,
    };

    // How a world starts. A struct of zeros is a world around the origin.
    struct WorldOptions {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_WORLD_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.RenderWorlds3D.WorldOptions";

        haylen::math::DVec3 origin{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DRenderWorlds3DWorldOptions toC(const WorldOptions& value) noexcept {
            HaylenGraphics3DRenderWorlds3DWorldOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.origin = haylen::core::ContractValues::toC(value.origin);
            return result;
        }
        [[nodiscard]] static WorldOptions fromC(const HaylenGraphics3DRenderWorlds3DWorldOptions& value) noexcept {
            WorldOptions result;
            result.origin = haylen::core::ContractValues::fromC(value.origin);
            result.next = value.header.next;
            return result;
        }
    };

    // A line of one width around the silhouette of an instance, such as the mark of a picked object.
    struct Outline {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_OUTLINE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.RenderWorlds3D.Outline";

        bool enabled{};
        haylen::math::Color color{0.0F, 0.0F, 0.0F, 0.0F};
        float width{};
        float hiddenOpacity{};
        bool setsHiddenColor{};
        haylen::math::Color hiddenColor{0.0F, 0.0F, 0.0F, 0.0F};
        float glow{};
        float pulse{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DRenderWorlds3DOutline toC(const Outline& value) noexcept {
            HaylenGraphics3DRenderWorlds3DOutline result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.enabled = value.enabled;
            result.color = haylen::core::ContractValues::toC(value.color);
            result.width = value.width;
            result.hiddenOpacity = value.hiddenOpacity;
            result.setsHiddenColor = value.setsHiddenColor;
            result.hiddenColor = haylen::core::ContractValues::toC(value.hiddenColor);
            result.glow = value.glow;
            result.pulse = value.pulse;
            return result;
        }
        [[nodiscard]] static Outline fromC(const HaylenGraphics3DRenderWorlds3DOutline& value) noexcept {
            Outline result;
            result.enabled = value.enabled;
            result.color = haylen::core::ContractValues::fromC(value.color);
            result.width = value.width;
            result.hiddenOpacity = value.hiddenOpacity;
            result.setsHiddenColor = value.setsHiddenColor;
            result.hiddenColor = haylen::core::ContractValues::fromC(value.hiddenColor);
            result.glow = value.glow;
            result.pulse = value.pulse;
            result.next = value.header.next;
            return result;
        }
    };

    // How an instance draws. A plugin starts from the options of `getDefaults` and changes what it needs.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.RenderWorlds3D.Options";

        std::span<const HaylenHandle> materials{};
        haylen::math::Color tint{0.0F, 0.0F, 0.0F, 0.0F};
        haylen::math::Vec4 customData{};
        std::span<const float> attributes{};
        haylen::math::Vec4 lightMapPlace{};
        std::uint32_t layers{};
        std::uint32_t stencil{};
        bool castsShadows{};
        bool receivesShadows{};
        bool shadowOnly{};
        bool visible{};
        float minDistance{};
        float maxDistance{};
        float lodBias{};
        bool setsSortPoint{};
        haylen::math::Vec3 sortPoint{};
        bool culled{};
        RenderWorlds3DClient::Outline outline{};
        bool dualQuaternions{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DRenderWorlds3DOptions toC(const Options& value) noexcept {
            HaylenGraphics3DRenderWorlds3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.materials = value.materials.data();
            result.materialsCount = value.materials.size();
            result.tint = haylen::core::ContractValues::toC(value.tint);
            result.customData = haylen::core::ContractValues::toC(value.customData);
            result.attributes = value.attributes.data();
            result.attributesCount = value.attributes.size();
            result.lightMapPlace = haylen::core::ContractValues::toC(value.lightMapPlace);
            result.layers = value.layers;
            result.stencil = value.stencil;
            result.castsShadows = value.castsShadows;
            result.receivesShadows = value.receivesShadows;
            result.shadowOnly = value.shadowOnly;
            result.visible = value.visible;
            result.minDistance = value.minDistance;
            result.maxDistance = value.maxDistance;
            result.lodBias = value.lodBias;
            result.setsSortPoint = value.setsSortPoint;
            result.sortPoint = haylen::core::ContractValues::toC(value.sortPoint);
            result.culled = value.culled;
            result.outline = RenderWorlds3DClient::Outline::toC(value.outline);
            result.dualQuaternions = value.dualQuaternions;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenGraphics3DRenderWorlds3DOptions& value) noexcept {
            Options result;
            result.materials = value.materialsCount == 0 ? std::span<const HaylenHandle>() : std::span<const HaylenHandle>(value.materials, value.materialsCount);
            result.tint = haylen::core::ContractValues::fromC(value.tint);
            result.customData = haylen::core::ContractValues::fromC(value.customData);
            result.attributes = value.attributesCount == 0 ? std::span<const float>() : std::span<const float>(value.attributes, value.attributesCount);
            result.lightMapPlace = haylen::core::ContractValues::fromC(value.lightMapPlace);
            result.layers = value.layers;
            result.stencil = value.stencil;
            result.castsShadows = value.castsShadows;
            result.receivesShadows = value.receivesShadows;
            result.shadowOnly = value.shadowOnly;
            result.visible = value.visible;
            result.minDistance = value.minDistance;
            result.maxDistance = value.maxDistance;
            result.lodBias = value.lodBias;
            result.setsSortPoint = value.setsSortPoint;
            result.sortPoint = haylen::core::ContractValues::fromC(value.sortPoint);
            result.culled = value.culled;
            result.outline = RenderWorlds3DClient::Outline::fromC(value.outline);
            result.dualQuaternions = value.dualQuaternions;
            result.next = value.header.next;
            return result;
        }
    };

    // What each copy of an instance has of its own beside its transform, each one a list for every copy or nothing.
    struct Copies {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_COPIES_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.RenderWorlds3D.Copies";

        varn_dataview* tints = nullptr;
        varn_dataview* customData = nullptr;
        varn_dataview* attributes = nullptr;
        varn_dataview* lightMapPlaces = nullptr;
        varn_dataview* visible = nullptr;
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DRenderWorlds3DCopies toC(const Copies& value) noexcept {
            HaylenGraphics3DRenderWorlds3DCopies result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.tints = value.tints;
            result.customData = value.customData;
            result.attributes = value.attributes;
            result.lightMapPlaces = value.lightMapPlaces;
            result.visible = value.visible;
            return result;
        }
        [[nodiscard]] static Copies fromC(const HaylenGraphics3DRenderWorlds3DCopies& value) noexcept {
            Copies result;
            result.tints = value.tints;
            result.customData = value.customData;
            result.attributes = value.attributes;
            result.lightMapPlaces = value.lightMapPlaces;
            result.visible = value.visible;
            result.next = value.header.next;
            return result;
        }
    };

    // A light of a render world. A plugin starts from the light of `getDefaultLight` and changes what it needs. A light with a measured profile is the component `light3d` of a node in the tree of the world.
    struct Light {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_LIGHT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.RenderWorlds3D.Light";

        RenderWorlds3DClient::LightType type{};
        haylen::math::Color color{0.0F, 0.0F, 0.0F, 0.0F};
        haylen::math::Color groundColor{0.0F, 0.0F, 0.0F, 0.0F};
        float temperature{};
        float intensity{};
        RenderWorlds3DClient::IntensityUnit intensityUnit{};
        float specular{};
        float fogIntensity{};
        std::uint32_t layers{};
        haylen::math::Vec3 position{};
        haylen::math::Vec3 direction{};
        float range{};
        float maxDistance{};
        float fadeDistance{};
        float innerConeAngle{};
        float outerConeAngle{};
        haylen::math::Vec2 size{};
        haylen::math::Vec3 widthAxis{};
        HaylenHandle profile{};
        HaylenHandle cookie{};
        bool castsShadows{};
        RenderWorlds3DClient::ShadowMethod shadowMethod{};
        haylen::math::Vec3 shadowPlaneNormal{};
        float shadowPlaneDistance{};
        std::uint32_t shadowMapSize{};
        std::uint32_t shadowCascades{};
        float shadowDistance{};
        float shadowCascadeSplit{};
        float shadowCascadeBlend{};
        float shadowDistanceFade{};
        float shadowBias{};
        float shadowNormalBias{};
        RenderWorlds3DClient::ShadowFilter shadowFilter{};
        float sourceRadius{};
        float sourceAngle{};
        RenderWorlds3DClient::SkyBody skyBody{};
        float shadowBlur{};
        float shadowLeakReduction{};
        float shadowIntensity{};
        RenderWorlds3DClient::ShadowMask shadowMask{};
        bool contactShadows{};
        bool lensFlare{};
        bool lightShafts{};
        bool visible{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DRenderWorlds3DLight toC(const Light& value) noexcept {
            HaylenGraphics3DRenderWorlds3DLight result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.type = static_cast<std::uint32_t>(value.type);
            result.color = haylen::core::ContractValues::toC(value.color);
            result.groundColor = haylen::core::ContractValues::toC(value.groundColor);
            result.temperature = value.temperature;
            result.intensity = value.intensity;
            result.intensityUnit = static_cast<std::uint32_t>(value.intensityUnit);
            result.specular = value.specular;
            result.fogIntensity = value.fogIntensity;
            result.layers = value.layers;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.direction = haylen::core::ContractValues::toC(value.direction);
            result.range = value.range;
            result.maxDistance = value.maxDistance;
            result.fadeDistance = value.fadeDistance;
            result.innerConeAngle = value.innerConeAngle;
            result.outerConeAngle = value.outerConeAngle;
            result.size = haylen::core::ContractValues::toC(value.size);
            result.widthAxis = haylen::core::ContractValues::toC(value.widthAxis);
            result.profile = value.profile;
            result.cookie = value.cookie;
            result.castsShadows = value.castsShadows;
            result.shadowMethod = static_cast<std::uint32_t>(value.shadowMethod);
            result.shadowPlaneNormal = haylen::core::ContractValues::toC(value.shadowPlaneNormal);
            result.shadowPlaneDistance = value.shadowPlaneDistance;
            result.shadowMapSize = value.shadowMapSize;
            result.shadowCascades = value.shadowCascades;
            result.shadowDistance = value.shadowDistance;
            result.shadowCascadeSplit = value.shadowCascadeSplit;
            result.shadowCascadeBlend = value.shadowCascadeBlend;
            result.shadowDistanceFade = value.shadowDistanceFade;
            result.shadowBias = value.shadowBias;
            result.shadowNormalBias = value.shadowNormalBias;
            result.shadowFilter = static_cast<std::uint32_t>(value.shadowFilter);
            result.sourceRadius = value.sourceRadius;
            result.sourceAngle = value.sourceAngle;
            result.skyBody = static_cast<std::uint32_t>(value.skyBody);
            result.shadowBlur = value.shadowBlur;
            result.shadowLeakReduction = value.shadowLeakReduction;
            result.shadowIntensity = value.shadowIntensity;
            result.shadowMask = static_cast<std::uint32_t>(value.shadowMask);
            result.contactShadows = value.contactShadows;
            result.lensFlare = value.lensFlare;
            result.lightShafts = value.lightShafts;
            result.visible = value.visible;
            return result;
        }
        [[nodiscard]] static Light fromC(const HaylenGraphics3DRenderWorlds3DLight& value) noexcept {
            Light result;
            result.type = static_cast<RenderWorlds3DClient::LightType>(value.type);
            result.color = haylen::core::ContractValues::fromC(value.color);
            result.groundColor = haylen::core::ContractValues::fromC(value.groundColor);
            result.temperature = value.temperature;
            result.intensity = value.intensity;
            result.intensityUnit = static_cast<RenderWorlds3DClient::IntensityUnit>(value.intensityUnit);
            result.specular = value.specular;
            result.fogIntensity = value.fogIntensity;
            result.layers = value.layers;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.direction = haylen::core::ContractValues::fromC(value.direction);
            result.range = value.range;
            result.maxDistance = value.maxDistance;
            result.fadeDistance = value.fadeDistance;
            result.innerConeAngle = value.innerConeAngle;
            result.outerConeAngle = value.outerConeAngle;
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.widthAxis = haylen::core::ContractValues::fromC(value.widthAxis);
            result.profile = value.profile;
            result.cookie = value.cookie;
            result.castsShadows = value.castsShadows;
            result.shadowMethod = static_cast<RenderWorlds3DClient::ShadowMethod>(value.shadowMethod);
            result.shadowPlaneNormal = haylen::core::ContractValues::fromC(value.shadowPlaneNormal);
            result.shadowPlaneDistance = value.shadowPlaneDistance;
            result.shadowMapSize = value.shadowMapSize;
            result.shadowCascades = value.shadowCascades;
            result.shadowDistance = value.shadowDistance;
            result.shadowCascadeSplit = value.shadowCascadeSplit;
            result.shadowCascadeBlend = value.shadowCascadeBlend;
            result.shadowDistanceFade = value.shadowDistanceFade;
            result.shadowBias = value.shadowBias;
            result.shadowNormalBias = value.shadowNormalBias;
            result.shadowFilter = static_cast<RenderWorlds3DClient::ShadowFilter>(value.shadowFilter);
            result.sourceRadius = value.sourceRadius;
            result.sourceAngle = value.sourceAngle;
            result.skyBody = static_cast<RenderWorlds3DClient::SkyBody>(value.skyBody);
            result.shadowBlur = value.shadowBlur;
            result.shadowLeakReduction = value.shadowLeakReduction;
            result.shadowIntensity = value.shadowIntensity;
            result.shadowMask = static_cast<RenderWorlds3DClient::ShadowMask>(value.shadowMask);
            result.contactShadows = value.contactShadows;
            result.lensFlare = value.lensFlare;
            result.lightShafts = value.lightShafts;
            result.visible = value.visible;
            result.next = value.header.next;
            return result;
        }
    };

    // The light that the grids of light probes give a point.
    struct LightSample {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_RENDER_WORLDS3D_LIGHT_SAMPLE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.RenderWorlds3D.LightSample";

        haylen::math::Vec3 illuminance{};
        float share{};
        bool complete{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DRenderWorlds3DLightSample toC(const LightSample& value) noexcept {
            HaylenGraphics3DRenderWorlds3DLightSample result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.illuminance = haylen::core::ContractValues::toC(value.illuminance);
            result.share = value.share;
            result.complete = value.complete;
            return result;
        }
        [[nodiscard]] static LightSample fromC(const HaylenGraphics3DRenderWorlds3DLightSample& value) noexcept {
            LightSample result;
            result.illuminance = haylen::core::ContractValues::fromC(value.illuminance);
            result.share = value.share;
            result.complete = value.complete;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics3d.RenderWorlds3D";

    RenderWorlds3DClient() = default;
    explicit RenderWorlds3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DRenderWorlds3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const RenderWorlds3DClient::WorldOptions& options) const {
        const HaylenGraphics3DRenderWorlds3DWorldOptions optionsValue = RenderWorlds3DClient::WorldOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    [[nodiscard]] HaylenHandle getOfTree(std::uint64_t tree, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getOfTree(self, tree, owner, &result, failure.getError());
        failure.check(code, kName, "getOfTree");
        return result;
    }

    [[nodiscard]] RenderWorlds3DClient::Options getDefaults() const noexcept {
        HaylenGraphics3DRenderWorlds3DOptions result{};
        table->getDefaults(self, &result);
        return RenderWorlds3DClient::Options::fromC(result);
    }

    [[nodiscard]] RenderWorlds3DClient::Light getDefaultLight() const noexcept {
        HaylenGraphics3DRenderWorlds3DLight result{};
        table->getDefaultLight(self, &result);
        return RenderWorlds3DClient::Light::fromC(result);
    }

    HaylenHandle addMesh(HaylenHandle world, HaylenHandle mesh, const haylen::math::Mat4& transform, const RenderWorlds3DClient::Options& options, HaylenOwner owner) const {
        const HaylenGraphics3DRenderWorlds3DOptions optionsValue = RenderWorlds3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addMesh(self, world, mesh, haylen::core::ContractValues::toC(transform), &optionsValue, owner, &result, failure.getError());
        failure.check(code, kName, "addMesh");
        return result;
    }

    HaylenHandle addModel(HaylenHandle world, HaylenHandle model, const haylen::math::Mat4& transform, const RenderWorlds3DClient::Options& options, HaylenOwner owner) const {
        const HaylenGraphics3DRenderWorlds3DOptions optionsValue = RenderWorlds3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addModel(self, world, model, haylen::core::ContractValues::toC(transform), &optionsValue, owner, &result, failure.getError());
        failure.check(code, kName, "addModel");
        return result;
    }

    void setOptions(HaylenHandle instance, const RenderWorlds3DClient::Options& options) const {
        const HaylenGraphics3DRenderWorlds3DOptions optionsValue = RenderWorlds3DClient::Options::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setOptions(self, instance, &optionsValue, failure.getError());
        failure.check(code, kName, "setOptions");
    }

    void setTransforms(std::span<const HaylenHandle> instances, varn_dataview* values) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTransforms(self, instances.data(), instances.size(), values, failure.getError());
        failure.check(code, kName, "setTransforms");
    }

    void writeTransforms(std::span<const HaylenHandle> instances, varn_dataview* values) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->writeTransforms(self, instances.data(), instances.size(), values, failure.getError());
        failure.check(code, kName, "writeTransforms");
    }

    void teleport(HaylenHandle instance, const haylen::math::Mat4& transform) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->teleport(self, instance, haylen::core::ContractValues::toC(transform), failure.getError());
        failure.check(code, kName, "teleport");
    }

    void show(HaylenHandle instance) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->show(self, instance, failure.getError());
        failure.check(code, kName, "show");
    }

    void hide(HaylenHandle instance) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->hide(self, instance, failure.getError());
        failure.check(code, kName, "hide");
    }

    void setMesh(HaylenHandle instance, HaylenHandle mesh) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setMesh(self, instance, mesh, failure.getError());
        failure.check(code, kName, "setMesh");
    }

    void setPalette(HaylenHandle instance, varn_dataview* rows) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPalette(self, instance, rows, failure.getError());
        failure.check(code, kName, "setPalette");
    }

    void setMorphWeights(HaylenHandle instance, std::span<const float> weights) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setMorphWeights(self, instance, weights.data(), weights.size(), failure.getError());
        failure.check(code, kName, "setMorphWeights");
    }

    void setCopies(HaylenHandle instance, varn_dataview* matrices, const RenderWorlds3DClient::Copies& copies) const {
        const HaylenGraphics3DRenderWorlds3DCopies copiesValue = RenderWorlds3DClient::Copies::toC(copies);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setCopies(self, instance, matrices, &copiesValue, failure.getError());
        failure.check(code, kName, "setCopies");
    }

    void clearCopies(HaylenHandle instance) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->clearCopies(self, instance, failure.getError());
        failure.check(code, kName, "clearCopies");
    }

    void remove(HaylenHandle instance) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, instance, failure.getError());
        failure.check(code, kName, "remove");
    }

    HaylenHandle addLight(HaylenHandle world, const RenderWorlds3DClient::Light& light, HaylenOwner owner) const {
        const HaylenGraphics3DRenderWorlds3DLight lightValue = RenderWorlds3DClient::Light::toC(light);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addLight(self, world, &lightValue, owner, &result, failure.getError());
        failure.check(code, kName, "addLight");
        return result;
    }

    void setLight(HaylenHandle light, const RenderWorlds3DClient::Light& value) const {
        const HaylenGraphics3DRenderWorlds3DLight valueValue = RenderWorlds3DClient::Light::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setLight(self, light, &valueValue, failure.getError());
        failure.check(code, kName, "setLight");
    }

    void removeLight(HaylenHandle light) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeLight(self, light, failure.getError());
        failure.check(code, kName, "removeLight");
    }

    [[nodiscard]] HaylenHandle holdLoading(HaylenHandle world, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->holdLoading(self, world, owner, &result, failure.getError());
        failure.check(code, kName, "holdLoading");
        return result;
    }

    void releaseLoading(HaylenHandle hold) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->releaseLoading(self, hold, failure.getError());
        failure.check(code, kName, "releaseLoading");
    }

    [[nodiscard]] RenderWorlds3DClient::LightSample sampleLightProbes(HaylenHandle world, haylen::math::Vec3 point, haylen::math::Vec3 normal, std::uint32_t layers, varn_dataview* harmonics) const {
        HaylenGraphics3DRenderWorlds3DLightSample result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->sampleLightProbes(self, world, haylen::core::ContractValues::toC(point), haylen::core::ContractValues::toC(normal), layers, harmonics, &result, failure.getError());
        failure.check(code, kName, "sampleLightProbes");
        return RenderWorlds3DClient::LightSample::fromC(result);
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, world, &result, failure.getError());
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

    void release(HaylenHandle world) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, world, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenGraphics3DRenderWorlds3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::RenderWorlds3DClient::LightType> : EnumTable<haylen::graphics3d::RenderWorlds3DClient::LightType> {
    static constexpr std::array<Entry, 7> kNames{{{"directional", Value::Directional}, {"point", Value::Point}, {"spot", Value::Spot}, {"ambient", Value::Ambient}, {"hemisphere", Value::Hemisphere}, {"rectangle", Value::Rectangle}, {"disk", Value::Disk}}};
};

template <> struct EnumNames<haylen::graphics3d::RenderWorlds3DClient::IntensityUnit> : EnumTable<haylen::graphics3d::RenderWorlds3DClient::IntensityUnit> {
    static constexpr std::array<Entry, 2> kNames{{{"standard", Value::Standard}, {"lumens", Value::Lumens}}};
};

template <> struct EnumNames<haylen::graphics3d::RenderWorlds3DClient::ShadowFilter> : EnumTable<haylen::graphics3d::RenderWorlds3DClient::ShadowFilter> {
    static constexpr std::array<Entry, 5> kNames{{{"automatic", Value::Automatic}, {"pcf", Value::Pcf}, {"pcss", Value::Pcss}, {"vsm", Value::Vsm}, {"evsm", Value::Evsm}}};
};

template <> struct EnumNames<haylen::graphics3d::RenderWorlds3DClient::ShadowMethod> : EnumTable<haylen::graphics3d::RenderWorlds3DClient::ShadowMethod> {
    static constexpr std::array<Entry, 3> kNames{{{"map", Value::Map}, {"volume", Value::Volume}, {"planar", Value::Planar}}};
};

template <> struct EnumNames<haylen::graphics3d::RenderWorlds3DClient::SkyBody> : EnumTable<haylen::graphics3d::RenderWorlds3DClient::SkyBody> {
    static constexpr std::array<Entry, 4> kNames{{{"auto", Value::Auto}, {"sun", Value::Sun}, {"moon", Value::Moon}, {"none", Value::None}}};
};

template <> struct EnumNames<haylen::graphics3d::RenderWorlds3DClient::ShadowMask> : EnumTable<haylen::graphics3d::RenderWorlds3DClient::ShadowMask> {
    static constexpr std::array<Entry, 5> kNames{{{"none", Value::None}, {"red", Value::Red}, {"green", Value::Green}, {"blue", Value::Blue}, {"alpha", Value::Alpha}}};
};

} // namespace haylen::core
