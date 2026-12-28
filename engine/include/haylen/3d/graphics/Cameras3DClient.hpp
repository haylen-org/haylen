// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `8c769b2f8c24e2b922a89fcab4a534216f4e8d858f522a7c3eef4849564425c5`.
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
#include "haylen/math/Quat.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The client of the service `haylen.graphics3d.Cameras3D`, which calls the table of its provider. The cameras of plugins, each one a view of a render world, which `Views3D.render` draws through and which lives until it is released or its owner ends. An option that `Options` leaves out, such as the grading, the depth of field of a physical camera or the resolution scale, is a property of the registered type `Camera3D`, which `haylen.core.Types` reads and writes on the object of `getInstance`.
class Cameras3DClient final {
  public:
    // How a camera projects the world.
    enum class Projection : std::uint32_t {
        Perspective,
        Orthographic,
    };

    // The axis that keeps the field of view and the orthographic size while the shape of the view changes.
    enum class FovAxis : std::uint32_t {
        Vertical,
        Horizontal,
    };

    // What a view holds before it draws.
    enum class Clear : std::uint32_t {
        Color,
        Image,
        Environment,
        Depth,
        None,
    };

    // How a camera sees. A plugin starts from the options of `getDefaults` and changes what it needs.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_CAMERAS3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.Cameras3D.Options";

        haylen::math::Vec3 position{};
        haylen::math::Quat rotation{};
        Cameras3DClient::Projection projection{};
        float fieldOfView{};
        Cameras3DClient::FovAxis fovAxis{};
        float orthographicSize{};
        float nearPlane{};
        float farPlane{};
        float exposure{};
        haylen::math::Rect2D viewport{};
        std::uint32_t layers{};
        Cameras3DClient::Clear clear{};
        haylen::math::Color clearColor{0.0F, 0.0F, 0.0F, 0.0F};
        HaylenHandle backgroundImage{};
        std::string_view antialiasing{};
        std::span<const HaylenString> effects{};
        std::string_view toneMapping{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DCameras3DOptions toC(const Options& value) noexcept {
            HaylenGraphics3DCameras3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = haylen::core::ContractValues::toC(value.rotation);
            result.projection = static_cast<std::uint32_t>(value.projection);
            result.fieldOfView = value.fieldOfView;
            result.fovAxis = static_cast<std::uint32_t>(value.fovAxis);
            result.orthographicSize = value.orthographicSize;
            result.nearPlane = value.nearPlane;
            result.farPlane = value.farPlane;
            result.exposure = value.exposure;
            result.viewport = haylen::core::ContractValues::toC(value.viewport);
            result.layers = value.layers;
            result.clear = static_cast<std::uint32_t>(value.clear);
            result.clearColor = haylen::core::ContractValues::toC(value.clearColor);
            result.backgroundImage = value.backgroundImage;
            result.antialiasing = haylen::core::ContractValues::toC(value.antialiasing);
            result.effects = value.effects.data();
            result.effectsCount = value.effects.size();
            result.toneMapping = haylen::core::ContractValues::toC(value.toneMapping);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenGraphics3DCameras3DOptions& value) noexcept {
            Options result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = haylen::core::ContractValues::fromC(value.rotation);
            result.projection = static_cast<Cameras3DClient::Projection>(value.projection);
            result.fieldOfView = value.fieldOfView;
            result.fovAxis = static_cast<Cameras3DClient::FovAxis>(value.fovAxis);
            result.orthographicSize = value.orthographicSize;
            result.nearPlane = value.nearPlane;
            result.farPlane = value.farPlane;
            result.exposure = value.exposure;
            result.viewport = haylen::core::ContractValues::fromC(value.viewport);
            result.layers = value.layers;
            result.clear = static_cast<Cameras3DClient::Clear>(value.clear);
            result.clearColor = haylen::core::ContractValues::fromC(value.clearColor);
            result.backgroundImage = value.backgroundImage;
            result.antialiasing = haylen::core::ContractValues::fromC(value.antialiasing);
            result.effects = value.effectsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.effects, value.effectsCount);
            result.toneMapping = haylen::core::ContractValues::fromC(value.toneMapping);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics3d.Cameras3D";

    Cameras3DClient() = default;
    explicit Cameras3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DCameras3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] Cameras3DClient::Options getDefaults() const {
        HaylenGraphics3DCameras3DOptions result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getDefaults(self, &result, failure.getError());
        failure.check(code, kName, "getDefaults");
        return Cameras3DClient::Options::fromC(result);
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Cameras3DClient::Options& options) const {
        const HaylenGraphics3DCameras3DOptions optionsValue = Cameras3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void setOptions(HaylenHandle camera, const Cameras3DClient::Options& options) const {
        const HaylenGraphics3DCameras3DOptions optionsValue = Cameras3DClient::Options::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setOptions(self, camera, &optionsValue, failure.getError());
        failure.check(code, kName, "setOptions");
    }

    void setPose(HaylenHandle camera, haylen::math::Vec3 position, haylen::math::Quat rotation) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPose(self, camera, haylen::core::ContractValues::toC(position), haylen::core::ContractValues::toC(rotation), failure.getError());
        failure.check(code, kName, "setPose");
    }

    void cut(HaylenHandle camera) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->cut(self, camera, failure.getError());
        failure.check(code, kName, "cut");
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle camera) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, camera, &result, failure.getError());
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

    void release(HaylenHandle camera) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, camera, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenGraphics3DCameras3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Cameras3DClient::Projection> : EnumTable<haylen::graphics3d::Cameras3DClient::Projection> {
    static constexpr std::array<Entry, 2> kNames{{{"perspective", Value::Perspective}, {"orthographic", Value::Orthographic}}};
};

template <> struct EnumNames<haylen::graphics3d::Cameras3DClient::FovAxis> : EnumTable<haylen::graphics3d::Cameras3DClient::FovAxis> {
    static constexpr std::array<Entry, 2> kNames{{{"vertical", Value::Vertical}, {"horizontal", Value::Horizontal}}};
};

template <> struct EnumNames<haylen::graphics3d::Cameras3DClient::Clear> : EnumTable<haylen::graphics3d::Cameras3DClient::Clear> {
    static constexpr std::array<Entry, 5> kNames{{{"color", Value::Color}, {"image", Value::Image}, {"environment", Value::Environment}, {"depth", Value::Depth}, {"none", Value::None}}};
};

} // namespace haylen::core
