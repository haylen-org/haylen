// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `3bbfeb0aecc240ce2c687999dd6526952e5d40b55706c4f913243c627fc9169c`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/graphics/CameraControl3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/DVec3.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.CameraControl3D`, whose object fills the table of the contract with the functions of the class.
class CameraControl3DProvider {
  public:
    virtual ~CameraControl3DProvider() = default;

    CameraControl3DProvider(const CameraControl3DProvider&) = delete;
    CameraControl3DProvider& operator=(const CameraControl3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] CameraControl3DClient getClient() noexcept {
        return CameraControl3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static CameraControl3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<CameraControl3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint64_t create(const CameraControl3DClient::Pose& pose, const CameraControl3DClient::Options& options) = 0;
    virtual void attach(std::uint64_t control, const CameraControl3DClient::Pose& pose) = 0;
    virtual void shiftOrigin(std::uint64_t control, haylen::math::DVec3 offset) = 0;
    [[nodiscard]] virtual CameraControl3DClient::Pose update(std::uint64_t control, const CameraControl3DClient::Pose& pose, const CameraControl3DClient::Input& input, float deltaTime) = 0;
    virtual void destroy(std::uint64_t control) noexcept = 0;

  protected:
    CameraControl3DProvider() = default;

  private:
    static HaylenResult createEntry(void* self, const HaylenGraphics3DCameraControl3DPose* pose, const HaylenGraphics3DCameraControl3DOptions* options, uint64_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CameraControl3DClient::kName, "create", {{pose == nullptr ? nullptr : &pose->header, HAYLEN_GRAPHICS3D_CAMERA_CONTROL3D_POSE_TYPE, "haylen.graphics3d.CameraControl3D.Pose"}, {options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS3D_CAMERA_CONTROL3D_OPTIONS_TYPE, "haylen.graphics3d.CameraControl3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(pose->header.next, static_cast<CameraControl3DProvider*>(self)->getKnownChains(), CameraControl3DClient::kName, "create");
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<CameraControl3DProvider*>(self)->getKnownChains(), CameraControl3DClient::kName, "create");
            *result = static_cast<CameraControl3DProvider*>(self)->create(CameraControl3DClient::Pose::fromC(*pose), CameraControl3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult attachEntry(void* self, uint64_t control, const HaylenGraphics3DCameraControl3DPose* pose, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CameraControl3DClient::kName, "attach", {{pose == nullptr ? nullptr : &pose->header, HAYLEN_GRAPHICS3D_CAMERA_CONTROL3D_POSE_TYPE, "haylen.graphics3d.CameraControl3D.Pose"}}}, [&] {
            haylen::core::ContractChain::requireKnown(pose->header.next, static_cast<CameraControl3DProvider*>(self)->getKnownChains(), CameraControl3DClient::kName, "attach");
            static_cast<CameraControl3DProvider*>(self)->attach(control, CameraControl3DClient::Pose::fromC(*pose));
        });
        // clang-format on
    }

    static HaylenResult shiftOriginEntry(void* self, uint64_t control, HaylenDVec3 offset, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CameraControl3DClient::kName, "shiftOrigin", {}}, [&] { static_cast<CameraControl3DProvider*>(self)->shiftOrigin(control, haylen::core::ContractValues::fromC(offset)); });
    }

    static HaylenResult updateEntry(void* self, uint64_t control, const HaylenGraphics3DCameraControl3DPose* pose, const HaylenGraphics3DCameraControl3DInput* input, float deltaTime, HaylenGraphics3DCameraControl3DPose* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CameraControl3DClient::kName, "update", {{pose == nullptr ? nullptr : &pose->header, HAYLEN_GRAPHICS3D_CAMERA_CONTROL3D_POSE_TYPE, "haylen.graphics3d.CameraControl3D.Pose"}, {input == nullptr ? nullptr : &input->header, HAYLEN_GRAPHICS3D_CAMERA_CONTROL3D_INPUT_TYPE, "haylen.graphics3d.CameraControl3D.Input"}}}, [&] {
            haylen::core::ContractChain::requireKnown(pose->header.next, static_cast<CameraControl3DProvider*>(self)->getKnownChains(), CameraControl3DClient::kName, "update");
            haylen::core::ContractChain::requireKnown(input->header.next, static_cast<CameraControl3DProvider*>(self)->getKnownChains(), CameraControl3DClient::kName, "update");
            *result = CameraControl3DClient::Pose::toC(static_cast<CameraControl3DProvider*>(self)->update(control, CameraControl3DClient::Pose::fromC(*pose), CameraControl3DClient::Input::fromC(*input), deltaTime));
        });
        // clang-format on
    }

    static void destroyEntry(void* self, uint64_t control) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, CameraControl3DClient::kName, "destroy", {}}, [&]() noexcept { static_cast<CameraControl3DProvider*>(self)->destroy(control); });
    }

    [[nodiscard]] static const HaylenGraphics3DCameraControl3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DCameraControl3DTable table{.create = &CameraControl3DProvider::createEntry, .attach = &CameraControl3DProvider::attachEntry, .shiftOrigin = &CameraControl3DProvider::shiftOriginEntry, .update = &CameraControl3DProvider::updateEntry, .destroy = &CameraControl3DProvider::destroyEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
