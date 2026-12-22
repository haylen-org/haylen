#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "haylen/3d/physics/SoftBodyShape3D.hpp"
#include "haylen/3d/physics/SoftBodyShape3DClient.hpp"

namespace haylen::physics3d {

// A template of soft bodies that a backend of a plugin made through `haylen.physics3d.SoftBodyShape3D`, which keeps the vertices, faces and pins it was made of, and releases the template of the plugin as it ends.
class ContractSoftBodyShape3D final : public SoftBodyShape3D {
  public:
    ContractSoftBodyShape3D(SoftBodyShape3DClient shape, const Settings& made, std::string_view backend);
    ~ContractSoftBodyShape3D() override;

    ContractSoftBodyShape3D(const ContractSoftBodyShape3D&) = delete;
    ContractSoftBodyShape3D& operator=(const ContractSoftBodyShape3D&) = delete;

    // The object of a template of a backend of a plugin, which the world checked to be one.
    [[nodiscard]] static SoftBodyShape3DClient clientOf(const std::shared_ptr<const SoftBodyShape3D>& shape);

    [[nodiscard]] std::string_view getBackendName() const noexcept override;

  private:
    SoftBodyShape3DClient client;
    std::string backendName;
};

} // namespace haylen::physics3d
