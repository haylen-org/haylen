// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `e5e339436b5aa11717aae66502a132ed1c7a0d23061aedc7066411927becd9bb`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics2D.h"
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

    // How a canvas draws.
    struct Canvas {
        std::int32_t order{};
        Canvases2DClient::Sort sort{};
        haylen::math::Color clear{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DCanvases2DCanvas toC(const Canvas& value) noexcept {
            HaylenGraphics2DCanvases2DCanvas result{};
            result.header.type = HAYLEN_GRAPHICS2D_CANVASES2D_CANVAS_TYPE;
            result.header.next = value.next;
            result.order = value.order;
            result.sort = static_cast<std::uint32_t>(value.sort);
            result.clear = haylen::core::ContractValues::toC(value.clear);
            return result;
        }
        [[nodiscard]] static Canvas fromC(const HaylenGraphics2DCanvases2DCanvas& value) noexcept {
            Canvas result;
            result.order = value.order;
            result.sort = static_cast<Canvases2DClient::Sort>(value.sort);
            result.clear = haylen::core::ContractValues::fromC(value.clear);
            result.next = value.header.next;
            return result;
        }
    };

    // The view of a canvas of a world.
    struct Camera {
        haylen::math::Vec2 position{};
        float zoom{};
        float rotation{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DCanvases2DCamera toC(const Camera& value) noexcept {
            HaylenGraphics2DCanvases2DCamera result{};
            result.header.type = HAYLEN_GRAPHICS2D_CANVASES2D_CAMERA_TYPE;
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

  private:
    const HaylenGraphics2DCanvases2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics2d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::Canvases2DClient::Sort> : EnumTable<haylen::graphics2d::Canvases2DClient::Sort> {
    static constexpr std::array<Entry, 3> kNames{{{"layer", Value::Layer}, {"depth", Value::Depth}, {"y", Value::Y}}};
};

} // namespace haylen::core
