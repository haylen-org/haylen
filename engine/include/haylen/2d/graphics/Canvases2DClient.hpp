// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `0f736445783bb73c799503779088ad0c39efe98e185284e8e27b5e8fc0cef7d2`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics2D.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// The client of the service `haylen.graphics2d.Canvases2D`, which calls the table of its provider. The canvases of the 2D renderer that a frame draws, which plugins of every language begin while the app draws a frame, such as in a hook of the stage `haylen.stage.render`. A canvas lasts until the next one begins or the frame ends, and canvases reach the screen by their order, lowest first.
class Canvases2DClient final {
  public:
    // How the draws of a canvas sort.
    enum class Sort : std::uint32_t {
        Layer,
        Depth,
        Y,
    };

    // The shape of a light.
    enum class LightType : std::uint32_t {
        Point,
        Spot,
        Directional,
    };

    // How a light joins the light that the ones before it left.
    enum class LightBlend : std::uint32_t {
        Add,
        Subtract,
        Mix,
        Max,
    };

    // How wide the edge of a shadow fades, in texels of the shadow map of its light.
    enum class ShadowFilter : std::uint32_t {
        None,
        Pcf5,
        Pcf13,
    };

    // The edges of an occluder that cast no shadow, by how the light sees them wound on the screen.
    enum class OccluderCull : std::uint32_t {
        Disabled,
        Clockwise,
        CounterClockwise,
    };

    // Where a draw list stands among the other draws of a canvas and how it takes light there. A plugin starts from the order of `getDefaultPlacement` and changes what it needs.
    struct Order {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_CANVASES2D_ORDER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.Canvases2D.Order";

        std::int32_t layer{};
        float depth{};
        float sortOffset{};
        std::uint32_t sortId{};
        std::uint32_t visibility{};
        float specular{};
        float shininess{};
        float emission{};
        std::uint32_t lightMask{};
        bool unshaded{};
        float distortion{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DCanvases2DOrder toC(const Order& value) noexcept {
            HaylenGraphics2DCanvases2DOrder result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.layer = value.layer;
            result.depth = value.depth;
            result.sortOffset = value.sortOffset;
            result.sortId = value.sortId;
            result.visibility = value.visibility;
            result.specular = value.specular;
            result.shininess = value.shininess;
            result.emission = value.emission;
            result.lightMask = value.lightMask;
            result.unshaded = value.unshaded;
            result.distortion = value.distortion;
            return result;
        }
        [[nodiscard]] static Order fromC(const HaylenGraphics2DCanvases2DOrder& value) noexcept {
            Order result;
            result.layer = value.layer;
            result.depth = value.depth;
            result.sortOffset = value.sortOffset;
            result.sortId = value.sortId;
            result.visibility = value.visibility;
            result.specular = value.specular;
            result.shininess = value.shininess;
            result.emission = value.emission;
            result.lightMask = value.lightMask;
            result.unshaded = value.unshaded;
            result.distortion = value.distortion;
            result.next = value.header.next;
            return result;
        }
    };

    // Where and how a draw list draws in a canvas, so one list draws many things, or one thing that moves, without being recorded again. A plugin starts from the values of `getDefaultPlacement` and changes what it needs.
    struct Placement {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_CANVASES2D_PLACEMENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.Canvases2D.Placement";

        haylen::math::Vec2 position{};
        float rotation{};
        haylen::math::Vec2 scale{};
        haylen::math::Color tint{0.0F, 0.0F, 0.0F, 0.0F};
        Canvases2DClient::Order order{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DCanvases2DPlacement toC(const Placement& value) noexcept {
            HaylenGraphics2DCanvases2DPlacement result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = value.rotation;
            result.scale = haylen::core::ContractValues::toC(value.scale);
            result.tint = haylen::core::ContractValues::toC(value.tint);
            result.order = Canvases2DClient::Order::toC(value.order);
            return result;
        }
        [[nodiscard]] static Placement fromC(const HaylenGraphics2DCanvases2DPlacement& value) noexcept {
            Placement result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = value.rotation;
            result.scale = haylen::core::ContractValues::fromC(value.scale);
            result.tint = haylen::core::ContractValues::fromC(value.tint);
            result.order = Canvases2DClient::Order::fromC(value.order);
            result.next = value.header.next;
            return result;
        }
    };

    // How a canvas draws.
    struct Canvas {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_CANVASES2D_CANVAS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.Canvases2D.Canvas";

        std::int32_t order{};
        Canvases2DClient::Sort sort{};
        haylen::math::Color clear{0.0F, 0.0F, 0.0F, 0.0F};
        bool lit{};
        haylen::math::Color ambientLight{0.0F, 0.0F, 0.0F, 0.0F};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DCanvases2DCanvas toC(const Canvas& value) noexcept {
            HaylenGraphics2DCanvases2DCanvas result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.order = value.order;
            result.sort = static_cast<std::uint32_t>(value.sort);
            result.clear = haylen::core::ContractValues::toC(value.clear);
            result.lit = value.lit;
            result.ambientLight = haylen::core::ContractValues::toC(value.ambientLight);
            return result;
        }
        [[nodiscard]] static Canvas fromC(const HaylenGraphics2DCanvases2DCanvas& value) noexcept {
            Canvas result;
            result.order = value.order;
            result.sort = static_cast<Canvases2DClient::Sort>(value.sort);
            result.clear = haylen::core::ContractValues::fromC(value.clear);
            result.lit = value.lit;
            result.ambientLight = haylen::core::ContractValues::fromC(value.ambientLight);
            result.next = value.header.next;
            return result;
        }
    };

    // The view of a canvas of a world.
    struct Camera {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_CANVASES2D_CAMERA_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.Canvases2D.Camera";

        haylen::math::Vec2 position{};
        float zoom{};
        float rotation{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DCanvases2DCamera toC(const Camera& value) noexcept {
            HaylenGraphics2DCanvases2DCamera result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.zoom = value.zoom;
            result.rotation = value.rotation;
            return result;
        }
        [[nodiscard]] static Camera fromC(const HaylenGraphics2DCanvases2DCamera& value) noexcept {
            Camera result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.zoom = value.zoom;
            result.rotation = value.rotation;
            result.next = value.header.next;
            return result;
        }
    };

    // A light in the units of the canvas that draws it.
    struct Light {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_CANVASES2D_LIGHT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.Canvases2D.Light";

        Canvases2DClient::LightType type{};
        haylen::math::Vec2 position{};
        float radius{};
        float rotation{};
        haylen::math::Vec2 scale{};
        haylen::math::Color color{0.0F, 0.0F, 0.0F, 0.0F};
        float intensity{};
        float innerConeAngle{};
        float outerConeAngle{};
        float height{};
        HaylenHandle texture{};
        Canvases2DClient::LightBlend blend{};
        std::uint32_t itemMask{};
        std::int32_t layerMin{};
        std::int32_t layerMax{};
        bool castsShadows{};
        Canvases2DClient::ShadowFilter shadowFilter{};
        float shadowSmoothness{};
        haylen::math::Color shadowColor{0.0F, 0.0F, 0.0F, 0.0F};
        std::uint32_t shadowMask{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DCanvases2DLight toC(const Light& value) noexcept {
            HaylenGraphics2DCanvases2DLight result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.type = static_cast<std::uint32_t>(value.type);
            result.position = haylen::core::ContractValues::toC(value.position);
            result.radius = value.radius;
            result.rotation = value.rotation;
            result.scale = haylen::core::ContractValues::toC(value.scale);
            result.color = haylen::core::ContractValues::toC(value.color);
            result.intensity = value.intensity;
            result.innerConeAngle = value.innerConeAngle;
            result.outerConeAngle = value.outerConeAngle;
            result.height = value.height;
            result.texture = value.texture;
            result.blend = static_cast<std::uint32_t>(value.blend);
            result.itemMask = value.itemMask;
            result.layerMin = value.layerMin;
            result.layerMax = value.layerMax;
            result.castsShadows = value.castsShadows;
            result.shadowFilter = static_cast<std::uint32_t>(value.shadowFilter);
            result.shadowSmoothness = value.shadowSmoothness;
            result.shadowColor = haylen::core::ContractValues::toC(value.shadowColor);
            result.shadowMask = value.shadowMask;
            return result;
        }
        [[nodiscard]] static Light fromC(const HaylenGraphics2DCanvases2DLight& value) noexcept {
            Light result;
            result.type = static_cast<Canvases2DClient::LightType>(value.type);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.radius = value.radius;
            result.rotation = value.rotation;
            result.scale = haylen::core::ContractValues::fromC(value.scale);
            result.color = haylen::core::ContractValues::fromC(value.color);
            result.intensity = value.intensity;
            result.innerConeAngle = value.innerConeAngle;
            result.outerConeAngle = value.outerConeAngle;
            result.height = value.height;
            result.texture = value.texture;
            result.blend = static_cast<Canvases2DClient::LightBlend>(value.blend);
            result.itemMask = value.itemMask;
            result.layerMin = value.layerMin;
            result.layerMax = value.layerMax;
            result.castsShadows = value.castsShadows;
            result.shadowFilter = static_cast<Canvases2DClient::ShadowFilter>(value.shadowFilter);
            result.shadowSmoothness = value.shadowSmoothness;
            result.shadowColor = haylen::core::ContractValues::fromC(value.shadowColor);
            result.shadowMask = value.shadowMask;
            result.next = value.header.next;
            return result;
        }
    };

    // An outline that blocks lights with shadows, in the units of the canvas that draws it.
    struct Occluder {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_CANVASES2D_OCCLUDER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.Canvases2D.Occluder";

        std::span<const HaylenVec2> points{};
        bool closed{};
        Canvases2DClient::OccluderCull cull{};
        std::uint32_t mask{};
        haylen::math::Vec2 position{};
        float rotation{};
        haylen::math::Vec2 scale{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DCanvases2DOccluder toC(const Occluder& value) noexcept {
            HaylenGraphics2DCanvases2DOccluder result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            result.closed = value.closed;
            result.cull = static_cast<std::uint32_t>(value.cull);
            result.mask = value.mask;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = value.rotation;
            result.scale = haylen::core::ContractValues::toC(value.scale);
            return result;
        }
        [[nodiscard]] static Occluder fromC(const HaylenGraphics2DCanvases2DOccluder& value) noexcept {
            Occluder result;
            result.points = value.pointsCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.points, value.pointsCount);
            result.closed = value.closed;
            result.cull = static_cast<Canvases2DClient::OccluderCull>(value.cull);
            result.mask = value.mask;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = value.rotation;
            result.scale = haylen::core::ContractValues::fromC(value.scale);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics2d.Canvases2D";

    Canvases2DClient() = default;
    explicit Canvases2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics2DCanvases2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void beginScreen(const Canvases2DClient::Canvas& canvas) const {
        const HaylenGraphics2DCanvases2DCanvas canvasValue = Canvases2DClient::Canvas::toC(canvas);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->beginScreen(self, &canvasValue, failure.getError());
        failure.check(code, kName, "beginScreen");
    }

    void beginWorld(const Canvases2DClient::Camera& camera, const Canvases2DClient::Canvas& canvas) const {
        const HaylenGraphics2DCanvases2DCamera cameraValue = Canvases2DClient::Camera::toC(camera);
        const HaylenGraphics2DCanvases2DCanvas canvasValue = Canvases2DClient::Canvas::toC(canvas);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->beginWorld(self, &cameraValue, &canvasValue, failure.getError());
        failure.check(code, kName, "beginWorld");
    }

    void beginTarget(HaylenHandle target, const Canvases2DClient::Canvas& canvas) const {
        const HaylenGraphics2DCanvases2DCanvas canvasValue = Canvases2DClient::Canvas::toC(canvas);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->beginTarget(self, target, &canvasValue, failure.getError());
        failure.check(code, kName, "beginTarget");
    }

    void beginTargetWorld(HaylenHandle target, const Canvases2DClient::Camera& camera, const Canvases2DClient::Canvas& canvas) const {
        const HaylenGraphics2DCanvases2DCamera cameraValue = Canvases2DClient::Camera::toC(camera);
        const HaylenGraphics2DCanvases2DCanvas canvasValue = Canvases2DClient::Canvas::toC(canvas);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->beginTargetWorld(self, target, &cameraValue, &canvasValue, failure.getError());
        failure.check(code, kName, "beginTargetWorld");
    }

    void draw(HaylenHandle list) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->draw(self, list, failure.getError());
        failure.check(code, kName, "draw");
    }

    [[nodiscard]] Canvases2DClient::Placement getDefaultPlacement() const noexcept {
        if (table->getDefaultPlacement == nullptr) {
            return {};
        }
        HaylenGraphics2DCanvases2DPlacement result{};
        table->getDefaultPlacement(self, &result);
        return Canvases2DClient::Placement::fromC(result);
    }

    void drawPlaced(HaylenHandle list, const Canvases2DClient::Placement& placement) const {
        if (table->drawPlaced == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The canvases draw a list only in the order that it recorded.");
        }
        const HaylenGraphics2DCanvases2DPlacement placementValue = Canvases2DClient::Placement::toC(placement);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->drawPlaced(self, list, &placementValue, failure.getError());
        failure.check(code, kName, "drawPlaced");
    }

    void drawLight(const Canvases2DClient::Light& light) const {
        const HaylenGraphics2DCanvases2DLight lightValue = Canvases2DClient::Light::toC(light);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->drawLight(self, &lightValue, failure.getError());
        failure.check(code, kName, "drawLight");
    }

    void drawOccluder(const Canvases2DClient::Occluder& occluder) const {
        const HaylenGraphics2DCanvases2DOccluder occluderValue = Canvases2DClient::Occluder::toC(occluder);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->drawOccluder(self, &occluderValue, failure.getError());
        failure.check(code, kName, "drawOccluder");
    }

  private:
    const HaylenGraphics2DCanvases2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics2d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::Canvases2DClient::Sort> : EnumTable<haylen::graphics2d::Canvases2DClient::Sort> {
    static constexpr std::array<Entry, 3> kNames{{{"layer", Value::Layer}, {"depth", Value::Depth}, {"y", Value::Y}}};
};

template <> struct EnumNames<haylen::graphics2d::Canvases2DClient::LightType> : EnumTable<haylen::graphics2d::Canvases2DClient::LightType> {
    static constexpr std::array<Entry, 3> kNames{{{"point", Value::Point}, {"spot", Value::Spot}, {"directional", Value::Directional}}};
};

template <> struct EnumNames<haylen::graphics2d::Canvases2DClient::LightBlend> : EnumTable<haylen::graphics2d::Canvases2DClient::LightBlend> {
    static constexpr std::array<Entry, 4> kNames{{{"add", Value::Add}, {"subtract", Value::Subtract}, {"mix", Value::Mix}, {"max", Value::Max}}};
};

template <> struct EnumNames<haylen::graphics2d::Canvases2DClient::ShadowFilter> : EnumTable<haylen::graphics2d::Canvases2DClient::ShadowFilter> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"pcf5", Value::Pcf5}, {"pcf13", Value::Pcf13}}};
};

template <> struct EnumNames<haylen::graphics2d::Canvases2DClient::OccluderCull> : EnumTable<haylen::graphics2d::Canvases2DClient::OccluderCull> {
    static constexpr std::array<Entry, 3> kNames{{{"disabled", Value::Disabled}, {"clockwise", Value::Clockwise}, {"counterClockwise", Value::CounterClockwise}}};
};

} // namespace haylen::core
