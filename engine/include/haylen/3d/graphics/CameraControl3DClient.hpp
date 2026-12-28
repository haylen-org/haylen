// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `9d4793c5356b62f8958407fdf0702d5ffa5a50c20aed97666eec4af2869d96b9`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The client of the interface `haylen.graphics3d.CameraControl3D`, which calls the table of its provider. A kind of camera control of a plugin, which makes one control for each camera that an app moves with it. Every function runs on the frame thread, and a function that fails reaches the caller of the control as an error.
class CameraControl3DClient final {
  public:
    // What an app asks of a new control.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_CAMERA_CONTROL3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.CameraControl3D.Options";

        std::string_view settings{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DCameraControl3DOptions toC(const Options& value) noexcept {
            HaylenGraphics3DCameraControl3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.settings = haylen::core::ContractValues::toC(value.settings);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenGraphics3DCameraControl3DOptions& value) noexcept {
            Options result;
            result.settings = haylen::core::ContractValues::fromC(value.settings);
            result.next = value.header.next;
            return result;
        }
    };

    // What a control moves of a camera.
    struct Pose {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_CAMERA_CONTROL3D_POSE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.CameraControl3D.Pose";

        haylen::math::Vec3 position{};
        haylen::math::Quat rotation{};
        float fieldOfView{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DCameraControl3DPose toC(const Pose& value) noexcept {
            HaylenGraphics3DCameraControl3DPose result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = haylen::core::ContractValues::toC(value.rotation);
            result.fieldOfView = value.fieldOfView;
            return result;
        }
        [[nodiscard]] static Pose fromC(const HaylenGraphics3DCameraControl3DPose& value) noexcept {
            Pose result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = haylen::core::ContractValues::fromC(value.rotation);
            result.fieldOfView = value.fieldOfView;
            result.next = value.header.next;
            return result;
        }
    };

    // The input of a frame, gathered from the mouse, the touch, the keyboard and the gamepad as the controls of the engine take it.
    struct Input {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_CAMERA_CONTROL3D_INPUT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.CameraControl3D.Input";

        haylen::math::Vec2 rotate{};
        haylen::math::Vec2 pan{};
        float zoom{};
        haylen::math::Vec3 move{};
        float roll{};
        bool focused{};
        haylen::math::Vec2 focus{};
        float aspect{};
        bool fast{};
        bool reducedMotion{};
        bool targeted{};
        haylen::math::Vec3 target{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DCameraControl3DInput toC(const Input& value) noexcept {
            HaylenGraphics3DCameraControl3DInput result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.rotate = haylen::core::ContractValues::toC(value.rotate);
            result.pan = haylen::core::ContractValues::toC(value.pan);
            result.zoom = value.zoom;
            result.move = haylen::core::ContractValues::toC(value.move);
            result.roll = value.roll;
            result.focused = value.focused;
            result.focus = haylen::core::ContractValues::toC(value.focus);
            result.aspect = value.aspect;
            result.fast = value.fast;
            result.reducedMotion = value.reducedMotion;
            result.targeted = value.targeted;
            result.target = haylen::core::ContractValues::toC(value.target);
            return result;
        }
        [[nodiscard]] static Input fromC(const HaylenGraphics3DCameraControl3DInput& value) noexcept {
            Input result;
            result.rotate = haylen::core::ContractValues::fromC(value.rotate);
            result.pan = haylen::core::ContractValues::fromC(value.pan);
            result.zoom = value.zoom;
            result.move = haylen::core::ContractValues::fromC(value.move);
            result.roll = value.roll;
            result.focused = value.focused;
            result.focus = haylen::core::ContractValues::fromC(value.focus);
            result.aspect = value.aspect;
            result.fast = value.fast;
            result.reducedMotion = value.reducedMotion;
            result.targeted = value.targeted;
            result.target = haylen::core::ContractValues::fromC(value.target);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics3d.CameraControl3D";

    CameraControl3DClient() = default;
    explicit CameraControl3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DCameraControl3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->create == nullptr) {
            return "the function \"create\"";
        }
        if (table->attach == nullptr) {
            return "the function \"attach\"";
        }
        if (table->shiftOrigin == nullptr) {
            return "the function \"shiftOrigin\"";
        }
        if (table->update == nullptr) {
            return "the function \"update\"";
        }
        return {};
    }

    [[nodiscard]] std::uint64_t create(const CameraControl3DClient::Pose& pose, const CameraControl3DClient::Options& options) const {
        const HaylenGraphics3DCameraControl3DPose poseValue = CameraControl3DClient::Pose::toC(pose);
        const HaylenGraphics3DCameraControl3DOptions optionsValue = CameraControl3DClient::Options::toC(options);
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, &poseValue, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void attach(std::uint64_t control, const CameraControl3DClient::Pose& pose) const {
        const HaylenGraphics3DCameraControl3DPose poseValue = CameraControl3DClient::Pose::toC(pose);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->attach(self, control, &poseValue, failure.getError());
        failure.check(code, kName, "attach");
    }

    void shiftOrigin(std::uint64_t control, haylen::math::DVec3 offset) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->shiftOrigin(self, control, haylen::core::ContractValues::toC(offset), failure.getError());
        failure.check(code, kName, "shiftOrigin");
    }

    [[nodiscard]] CameraControl3DClient::Pose update(std::uint64_t control, const CameraControl3DClient::Pose& pose, const CameraControl3DClient::Input& input, float deltaTime) const {
        const HaylenGraphics3DCameraControl3DPose poseValue = CameraControl3DClient::Pose::toC(pose);
        const HaylenGraphics3DCameraControl3DInput inputValue = CameraControl3DClient::Input::toC(input);
        HaylenGraphics3DCameraControl3DPose result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, control, &poseValue, &inputValue, deltaTime, &result, failure.getError());
        failure.check(code, kName, "update");
        return CameraControl3DClient::Pose::fromC(result);
    }

    void destroy(std::uint64_t control) const noexcept {
        if (table->destroy == nullptr) {
            return;
        }
        table->destroy(self, control);
    }

  private:
    const HaylenGraphics3DCameraControl3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d
