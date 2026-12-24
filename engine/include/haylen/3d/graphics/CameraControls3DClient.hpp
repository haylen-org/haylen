// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `b5051aec3652dc1a05043a0a5080c6305dee5fe2be5b9e6eea62ac5be6635f52`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/graphics/CameraControl3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics3d {

// The client of the service `haylen.graphics3d.CameraControls3D`, which calls the table of its provider. The kinds of camera control that plugins add by name, such as the dolly of a film set or the camera of a kind of vehicle, which an app makes beside the orbit, the fly, the follow and the rail of the engine.
class CameraControls3DClient final {
  public:
    static constexpr std::string_view kName = "haylen.graphics3d.CameraControls3D";

    CameraControls3DClient() = default;
    explicit CameraControls3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DCameraControls3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, CameraControl3DClient control, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), control.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle control) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, control, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] CameraControl3DClient find(std::string_view name) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "find");
        failure.requireWhole<CameraControl3DClient>(result, kName, "find");
        return CameraControl3DClient(result);
    }

  private:
    const HaylenGraphics3DCameraControls3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d
