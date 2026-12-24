// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `ff88e1b51d758d15b5558e1772db4005a387cd40b7243cc98d0a4b2a58380519`.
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
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// The client of the service `haylen.graphics3d.Materials3D`, which calls the table of its provider. The materials of plugins, each one how a surface of a mesh draws, kept until it is released or its owner ends, which the instances of `RenderWorlds3D` and the passes of `Passes3D` draw with. A material with a surface shader of its own draws through it in place of the standard surface, with the values that `set` and `setTexture` give its uniforms and textures. An option that `Options` leaves out, such as the transmission, the clear coat and the fade over the distance, is a property of the registered type `Material3D`, which `haylen.core.Types` reads and writes on the object of `getInstance`.
class Materials3DClient final {
  public:
    // How light reaches a surface.
    enum class Model : std::uint32_t {
        Lit,
        Unlit,
        Lambert,
        BlinnPhong,
        Toon,
        Hair,
        ShadowOnly,
        Normal,
        Depth,
        Distance,
        Matcap,
    };

    // How the alpha of a surface draws, which also picks the queue it draws in.
    enum class AlphaMode : std::uint32_t {
        Opaque,
        Mask,
        Hashed,
        Blend,
    };

    // How a blended surface lays its light over what lies behind it.
    enum class Blend : std::uint32_t {
        Normal,
        Additive,
        Subtractive,
        Multiply,
        Premultiplied,
        Custom,
    };

    // What the width of the contour of a material counts.
    enum class ContourUnit : std::uint32_t {
        Meters,
        Points,
    };

    // Which depth that a view holds lets a point of a surface draw.
    enum class DepthTest : std::uint32_t {
        Nearer,
        NearerOrEqual,
        Equal,
        Farther,
        FartherOrEqual,
        NotEqual,
        Always,
        Never,
    };

    // What a blend multiplies the light of a surface or what lies behind it by. A material holds no blend color, so it refuses the two factors of the blend color.
    enum class BlendFactor : std::uint32_t {
        Zero,
        One,
        SourceColor,
        OneMinusSourceColor,
        SourceAlpha,
        OneMinusSourceAlpha,
        DestinationColor,
        OneMinusDestinationColor,
        DestinationAlpha,
        OneMinusDestinationAlpha,
        SourceAlphaSaturated,
        BlendColor,
        OneMinusBlendColor,
    };

    // How a blend combines the light of a surface with what lies behind it, each multiplied by its factor.
    enum class BlendOperation : std::uint32_t {
        Add,
        Subtract,
        ReverseSubtract,
        Minimum,
        Maximum,
    };

    // Which stencil of a pixel lets a surface draw, with the reference of the surface on the left of the comparison.
    enum class CompareFunction : std::uint32_t {
        Never,
        Less,
        Equal,
        LessEqual,
        Greater,
        NotEqual,
        GreaterEqual,
        Always,
    };

    // What becomes of the stencil of a pixel.
    enum class StencilOperation : std::uint32_t {
        Keep,
        Zero,
        Replace,
        IncrementClamp,
        DecrementClamp,
        Invert,
        IncrementWrap,
        DecrementWrap,
    };

    // The factors and operations that a material of the blend `custom` blends by, on the light of the surface multiplied by its alpha.
    struct BlendEquation {
        Materials3DClient::BlendOperation colorOperation{};
        Materials3DClient::BlendFactor sourceColor{};
        Materials3DClient::BlendFactor destinationColor{};
        Materials3DClient::BlendOperation alphaOperation{};
        Materials3DClient::BlendFactor sourceAlpha{};
        Materials3DClient::BlendFactor destinationAlpha{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DMaterials3DBlendEquation toC(const BlendEquation& value) noexcept {
            HaylenGraphics3DMaterials3DBlendEquation result{};
            result.header.type = HAYLEN_GRAPHICS3D_MATERIALS3D_BLEND_EQUATION_TYPE;
            result.header.next = value.next;
            result.colorOperation = static_cast<std::uint32_t>(value.colorOperation);
            result.sourceColor = static_cast<std::uint32_t>(value.sourceColor);
            result.destinationColor = static_cast<std::uint32_t>(value.destinationColor);
            result.alphaOperation = static_cast<std::uint32_t>(value.alphaOperation);
            result.sourceAlpha = static_cast<std::uint32_t>(value.sourceAlpha);
            result.destinationAlpha = static_cast<std::uint32_t>(value.destinationAlpha);
            return result;
        }
        [[nodiscard]] static BlendEquation fromC(const HaylenGraphics3DMaterials3DBlendEquation& value) noexcept {
            BlendEquation result;
            result.colorOperation = static_cast<Materials3DClient::BlendOperation>(value.colorOperation);
            result.sourceColor = static_cast<Materials3DClient::BlendFactor>(value.sourceColor);
            result.destinationColor = static_cast<Materials3DClient::BlendFactor>(value.destinationColor);
            result.alphaOperation = static_cast<Materials3DClient::BlendOperation>(value.alphaOperation);
            result.sourceAlpha = static_cast<Materials3DClient::BlendFactor>(value.sourceAlpha);
            result.destinationAlpha = static_cast<Materials3DClient::BlendFactor>(value.destinationAlpha);
            result.next = value.header.next;
            return result;
        }
    };

    // The channels of the image of a view that a surface writes.
    struct ColorWrite {
        bool red{};
        bool green{};
        bool blue{};
        bool alpha{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DMaterials3DColorWrite toC(const ColorWrite& value) noexcept {
            HaylenGraphics3DMaterials3DColorWrite result{};
            result.header.type = HAYLEN_GRAPHICS3D_MATERIALS3D_COLOR_WRITE_TYPE;
            result.header.next = value.next;
            result.red = value.red;
            result.green = value.green;
            result.blue = value.blue;
            result.alpha = value.alpha;
            return result;
        }
        [[nodiscard]] static ColorWrite fromC(const HaylenGraphics3DMaterials3DColorWrite& value) noexcept {
            ColorWrite result;
            result.red = value.red;
            result.green = value.green;
            result.blue = value.blue;
            result.alpha = value.alpha;
            result.next = value.header.next;
            return result;
        }
    };

    // The stencil test of the faces of one side of a surface and what it does to the stencil.
    struct StencilFace {
        Materials3DClient::CompareFunction compare{};
        Materials3DClient::StencilOperation fail{};
        Materials3DClient::StencilOperation depthFail{};
        Materials3DClient::StencilOperation pass{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DMaterials3DStencilFace toC(const StencilFace& value) noexcept {
            HaylenGraphics3DMaterials3DStencilFace result{};
            result.header.type = HAYLEN_GRAPHICS3D_MATERIALS3D_STENCIL_FACE_TYPE;
            result.header.next = value.next;
            result.compare = static_cast<std::uint32_t>(value.compare);
            result.fail = static_cast<std::uint32_t>(value.fail);
            result.depthFail = static_cast<std::uint32_t>(value.depthFail);
            result.pass = static_cast<std::uint32_t>(value.pass);
            return result;
        }
        [[nodiscard]] static StencilFace fromC(const HaylenGraphics3DMaterials3DStencilFace& value) noexcept {
            StencilFace result;
            result.compare = static_cast<Materials3DClient::CompareFunction>(value.compare);
            result.fail = static_cast<Materials3DClient::StencilOperation>(value.fail);
            result.depthFail = static_cast<Materials3DClient::StencilOperation>(value.depthFail);
            result.pass = static_cast<Materials3DClient::StencilOperation>(value.pass);
            result.next = value.header.next;
            return result;
        }
    };

    // The stencil that a surface tests and writes in its views, a number from 0 to 255 beside the depth of each pixel, which is 0 as a view begins.
    struct Stencil {
        bool enabled{};
        Materials3DClient::StencilFace front{};
        Materials3DClient::StencilFace back{};
        bool separatesBack{};
        std::uint32_t reference{};
        std::uint32_t readMask{};
        std::uint32_t writeMask{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DMaterials3DStencil toC(const Stencil& value) noexcept {
            HaylenGraphics3DMaterials3DStencil result{};
            result.header.type = HAYLEN_GRAPHICS3D_MATERIALS3D_STENCIL_TYPE;
            result.header.next = value.next;
            result.enabled = value.enabled;
            result.front = Materials3DClient::StencilFace::toC(value.front);
            result.back = Materials3DClient::StencilFace::toC(value.back);
            result.separatesBack = value.separatesBack;
            result.reference = value.reference;
            result.readMask = value.readMask;
            result.writeMask = value.writeMask;
            return result;
        }
        [[nodiscard]] static Stencil fromC(const HaylenGraphics3DMaterials3DStencil& value) noexcept {
            Stencil result;
            result.enabled = value.enabled;
            result.front = Materials3DClient::StencilFace::fromC(value.front);
            result.back = Materials3DClient::StencilFace::fromC(value.back);
            result.separatesBack = value.separatesBack;
            result.reference = value.reference;
            result.readMask = value.readMask;
            result.writeMask = value.writeMask;
            result.next = value.header.next;
            return result;
        }
    };

    // A texture of the standard surface and how it reads the texture coordinates of the mesh. A struct of zeros is no texture.
    struct TextureSlot {
        HaylenHandle texture{};
        std::uint32_t texCoord{};
        haylen::math::Vec2 offset{};
        float rotation{};
        haylen::math::Vec2 scale{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DMaterials3DTextureSlot toC(const TextureSlot& value) noexcept {
            HaylenGraphics3DMaterials3DTextureSlot result{};
            result.header.type = HAYLEN_GRAPHICS3D_MATERIALS3D_TEXTURE_SLOT_TYPE;
            result.header.next = value.next;
            result.texture = value.texture;
            result.texCoord = value.texCoord;
            result.offset = haylen::core::ContractValues::toC(value.offset);
            result.rotation = value.rotation;
            result.scale = haylen::core::ContractValues::toC(value.scale);
            return result;
        }
        [[nodiscard]] static TextureSlot fromC(const HaylenGraphics3DMaterials3DTextureSlot& value) noexcept {
            TextureSlot result;
            result.texture = value.texture;
            result.texCoord = value.texCoord;
            result.offset = haylen::core::ContractValues::fromC(value.offset);
            result.rotation = value.rotation;
            result.scale = haylen::core::ContractValues::fromC(value.scale);
            result.next = value.header.next;
            return result;
        }
    };

    // How a material draws. A struct of zeros is a black material that writes no color, so a plugin starts from the options of `getDefaults` and changes what it needs.
    struct Options {
        std::span<const std::byte> shader{};
        Materials3DClient::Model model{};
        haylen::math::Color baseColor{0.0F, 0.0F, 0.0F, 0.0F};
        Materials3DClient::TextureSlot baseColorTexture{};
        float metallic{};
        float roughness{};
        Materials3DClient::TextureSlot metallicRoughnessTexture{};
        Materials3DClient::TextureSlot normalTexture{};
        float normalScale{};
        Materials3DClient::TextureSlot occlusionTexture{};
        float occlusionStrength{};
        haylen::math::Color emissiveColor{0.0F, 0.0F, 0.0F, 0.0F};
        Materials3DClient::TextureSlot emissiveTexture{};
        float emissiveStrength{};
        Materials3DClient::AlphaMode alphaMode{};
        float alphaCutoff{};
        bool doubleSided{};
        bool singlePass{};
        Materials3DClient::Blend blend{};
        Materials3DClient::BlendEquation blendEquation{};
        Materials3DClient::DepthTest depthTest{};
        float depthBias{};
        float depthBiasSlope{};
        Materials3DClient::ColorWrite colorWrite{};
        Materials3DClient::Stencil stencil{};
        std::int32_t renderOrder{};
        std::int32_t shells{};
        std::span<const HaylenString> tags{};
        bool flatShading{};
        bool dither{};
        bool reactive{};
        float contourWidth{};
        Materials3DClient::ContourUnit contourUnit{};
        haylen::math::Color contourColor{0.0F, 0.0F, 0.0F, 0.0F};
        float wireframeWidth{};
        haylen::math::Color wireframeColor{0.0F, 0.0F, 0.0F, 0.0F};
        bool wireframeOnly{};
        HaylenHandle matcapTexture{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DMaterials3DOptions toC(const Options& value) noexcept {
            HaylenGraphics3DMaterials3DOptions result{};
            result.header.type = HAYLEN_GRAPHICS3D_MATERIALS3D_OPTIONS_TYPE;
            result.header.next = value.next;
            result.shader = haylen::core::ContractValues::toC(value.shader);
            result.model = static_cast<std::uint32_t>(value.model);
            result.baseColor = haylen::core::ContractValues::toC(value.baseColor);
            result.baseColorTexture = Materials3DClient::TextureSlot::toC(value.baseColorTexture);
            result.metallic = value.metallic;
            result.roughness = value.roughness;
            result.metallicRoughnessTexture = Materials3DClient::TextureSlot::toC(value.metallicRoughnessTexture);
            result.normalTexture = Materials3DClient::TextureSlot::toC(value.normalTexture);
            result.normalScale = value.normalScale;
            result.occlusionTexture = Materials3DClient::TextureSlot::toC(value.occlusionTexture);
            result.occlusionStrength = value.occlusionStrength;
            result.emissiveColor = haylen::core::ContractValues::toC(value.emissiveColor);
            result.emissiveTexture = Materials3DClient::TextureSlot::toC(value.emissiveTexture);
            result.emissiveStrength = value.emissiveStrength;
            result.alphaMode = static_cast<std::uint32_t>(value.alphaMode);
            result.alphaCutoff = value.alphaCutoff;
            result.doubleSided = value.doubleSided;
            result.singlePass = value.singlePass;
            result.blend = static_cast<std::uint32_t>(value.blend);
            result.blendEquation = Materials3DClient::BlendEquation::toC(value.blendEquation);
            result.depthTest = static_cast<std::uint32_t>(value.depthTest);
            result.depthBias = value.depthBias;
            result.depthBiasSlope = value.depthBiasSlope;
            result.colorWrite = Materials3DClient::ColorWrite::toC(value.colorWrite);
            result.stencil = Materials3DClient::Stencil::toC(value.stencil);
            result.renderOrder = value.renderOrder;
            result.shells = value.shells;
            result.tags = value.tags.data();
            result.tagsCount = value.tags.size();
            result.flatShading = value.flatShading;
            result.dither = value.dither;
            result.reactive = value.reactive;
            result.contourWidth = value.contourWidth;
            result.contourUnit = static_cast<std::uint32_t>(value.contourUnit);
            result.contourColor = haylen::core::ContractValues::toC(value.contourColor);
            result.wireframeWidth = value.wireframeWidth;
            result.wireframeColor = haylen::core::ContractValues::toC(value.wireframeColor);
            result.wireframeOnly = value.wireframeOnly;
            result.matcapTexture = value.matcapTexture;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenGraphics3DMaterials3DOptions& value) noexcept {
            Options result;
            result.shader = haylen::core::ContractValues::fromC(value.shader);
            result.model = static_cast<Materials3DClient::Model>(value.model);
            result.baseColor = haylen::core::ContractValues::fromC(value.baseColor);
            result.baseColorTexture = Materials3DClient::TextureSlot::fromC(value.baseColorTexture);
            result.metallic = value.metallic;
            result.roughness = value.roughness;
            result.metallicRoughnessTexture = Materials3DClient::TextureSlot::fromC(value.metallicRoughnessTexture);
            result.normalTexture = Materials3DClient::TextureSlot::fromC(value.normalTexture);
            result.normalScale = value.normalScale;
            result.occlusionTexture = Materials3DClient::TextureSlot::fromC(value.occlusionTexture);
            result.occlusionStrength = value.occlusionStrength;
            result.emissiveColor = haylen::core::ContractValues::fromC(value.emissiveColor);
            result.emissiveTexture = Materials3DClient::TextureSlot::fromC(value.emissiveTexture);
            result.emissiveStrength = value.emissiveStrength;
            result.alphaMode = static_cast<Materials3DClient::AlphaMode>(value.alphaMode);
            result.alphaCutoff = value.alphaCutoff;
            result.doubleSided = value.doubleSided;
            result.singlePass = value.singlePass;
            result.blend = static_cast<Materials3DClient::Blend>(value.blend);
            result.blendEquation = Materials3DClient::BlendEquation::fromC(value.blendEquation);
            result.depthTest = static_cast<Materials3DClient::DepthTest>(value.depthTest);
            result.depthBias = value.depthBias;
            result.depthBiasSlope = value.depthBiasSlope;
            result.colorWrite = Materials3DClient::ColorWrite::fromC(value.colorWrite);
            result.stencil = Materials3DClient::Stencil::fromC(value.stencil);
            result.renderOrder = value.renderOrder;
            result.shells = value.shells;
            result.tags = value.tagsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.tags, value.tagsCount);
            result.flatShading = value.flatShading;
            result.dither = value.dither;
            result.reactive = value.reactive;
            result.contourWidth = value.contourWidth;
            result.contourUnit = static_cast<Materials3DClient::ContourUnit>(value.contourUnit);
            result.contourColor = haylen::core::ContractValues::fromC(value.contourColor);
            result.wireframeWidth = value.wireframeWidth;
            result.wireframeColor = haylen::core::ContractValues::fromC(value.wireframeColor);
            result.wireframeOnly = value.wireframeOnly;
            result.matcapTexture = value.matcapTexture;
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

    [[nodiscard]] Materials3DClient::Options getDefaults() const noexcept {
        HaylenGraphics3DMaterials3DOptions result{};
        table->getDefaults(self, &result);
        return Materials3DClient::Options::fromC(result);
    }

    void setOptions(HaylenHandle material, const Materials3DClient::Options& options) const {
        const HaylenGraphics3DMaterials3DOptions optionsValue = Materials3DClient::Options::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setOptions(self, material, &optionsValue, failure.getError());
        failure.check(code, kName, "setOptions");
    }

    void set(HaylenHandle material, std::string_view name, std::span<const float> values) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->set(self, material, haylen::core::ContractValues::toC(name), values.data(), values.size(), failure.getError());
        failure.check(code, kName, "set");
    }

    void setTexture(HaylenHandle material, std::string_view name, HaylenHandle texture) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTexture(self, material, haylen::core::ContractValues::toC(name), texture, failure.getError());
        failure.check(code, kName, "setTexture");
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle material) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, material, &result, failure.getError());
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

    void release(HaylenHandle material) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, material, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenGraphics3DMaterials3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Materials3DClient::Model> : EnumTable<haylen::graphics3d::Materials3DClient::Model> {
    static constexpr std::array<Entry, 11> kNames{{{"lit", Value::Lit}, {"unlit", Value::Unlit}, {"lambert", Value::Lambert}, {"blinnPhong", Value::BlinnPhong}, {"toon", Value::Toon}, {"hair", Value::Hair}, {"shadowOnly", Value::ShadowOnly}, {"normal", Value::Normal}, {"depth", Value::Depth}, {"distance", Value::Distance}, {"matcap", Value::Matcap}}};
};

template <> struct EnumNames<haylen::graphics3d::Materials3DClient::AlphaMode> : EnumTable<haylen::graphics3d::Materials3DClient::AlphaMode> {
    static constexpr std::array<Entry, 4> kNames{{{"opaque", Value::Opaque}, {"mask", Value::Mask}, {"hashed", Value::Hashed}, {"blend", Value::Blend}}};
};

template <> struct EnumNames<haylen::graphics3d::Materials3DClient::Blend> : EnumTable<haylen::graphics3d::Materials3DClient::Blend> {
    static constexpr std::array<Entry, 6> kNames{{{"normal", Value::Normal}, {"additive", Value::Additive}, {"subtractive", Value::Subtractive}, {"multiply", Value::Multiply}, {"premultiplied", Value::Premultiplied}, {"custom", Value::Custom}}};
};

template <> struct EnumNames<haylen::graphics3d::Materials3DClient::ContourUnit> : EnumTable<haylen::graphics3d::Materials3DClient::ContourUnit> {
    static constexpr std::array<Entry, 2> kNames{{{"meters", Value::Meters}, {"points", Value::Points}}};
};

template <> struct EnumNames<haylen::graphics3d::Materials3DClient::DepthTest> : EnumTable<haylen::graphics3d::Materials3DClient::DepthTest> {
    static constexpr std::array<Entry, 8> kNames{{{"nearer", Value::Nearer}, {"nearerOrEqual", Value::NearerOrEqual}, {"equal", Value::Equal}, {"farther", Value::Farther}, {"fartherOrEqual", Value::FartherOrEqual}, {"notEqual", Value::NotEqual}, {"always", Value::Always}, {"never", Value::Never}}};
};

template <> struct EnumNames<haylen::graphics3d::Materials3DClient::BlendFactor> : EnumTable<haylen::graphics3d::Materials3DClient::BlendFactor> {
    static constexpr std::array<Entry, 13> kNames{{{"zero", Value::Zero}, {"one", Value::One}, {"sourceColor", Value::SourceColor}, {"oneMinusSourceColor", Value::OneMinusSourceColor}, {"sourceAlpha", Value::SourceAlpha}, {"oneMinusSourceAlpha", Value::OneMinusSourceAlpha}, {"destinationColor", Value::DestinationColor}, {"oneMinusDestinationColor", Value::OneMinusDestinationColor}, {"destinationAlpha", Value::DestinationAlpha}, {"oneMinusDestinationAlpha", Value::OneMinusDestinationAlpha}, {"sourceAlphaSaturated", Value::SourceAlphaSaturated}, {"blendColor", Value::BlendColor}, {"oneMinusBlendColor", Value::OneMinusBlendColor}}};
};

template <> struct EnumNames<haylen::graphics3d::Materials3DClient::BlendOperation> : EnumTable<haylen::graphics3d::Materials3DClient::BlendOperation> {
    static constexpr std::array<Entry, 5> kNames{{{"add", Value::Add}, {"subtract", Value::Subtract}, {"reverseSubtract", Value::ReverseSubtract}, {"minimum", Value::Minimum}, {"maximum", Value::Maximum}}};
};

template <> struct EnumNames<haylen::graphics3d::Materials3DClient::CompareFunction> : EnumTable<haylen::graphics3d::Materials3DClient::CompareFunction> {
    static constexpr std::array<Entry, 8> kNames{{{"never", Value::Never}, {"less", Value::Less}, {"equal", Value::Equal}, {"lessEqual", Value::LessEqual}, {"greater", Value::Greater}, {"notEqual", Value::NotEqual}, {"greaterEqual", Value::GreaterEqual}, {"always", Value::Always}}};
};

template <> struct EnumNames<haylen::graphics3d::Materials3DClient::StencilOperation> : EnumTable<haylen::graphics3d::Materials3DClient::StencilOperation> {
    static constexpr std::array<Entry, 8> kNames{{{"keep", Value::Keep}, {"zero", Value::Zero}, {"replace", Value::Replace}, {"incrementClamp", Value::IncrementClamp}, {"decrementClamp", Value::DecrementClamp}, {"invert", Value::Invert}, {"incrementWrap", Value::IncrementWrap}, {"decrementWrap", Value::DecrementWrap}}};
};

} // namespace haylen::core
