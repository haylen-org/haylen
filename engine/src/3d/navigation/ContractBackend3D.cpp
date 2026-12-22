#include "3d/navigation/ContractBackend3D.hpp"

#include <format>
#include <stdexcept>

#include "3d/navigation/ContractNavMesh3D.hpp"
#include "3d/navigation/ContractTypes3D.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::navigation3d {

// The name is kept as the backend is added, since the registry knows the backend by it while it stays.
ContractBackend3D::ContractBackend3D(Backend3DClient backend) : client(backend), name(backend.getName()) {
    if (name.empty()) {
        throw std::invalid_argument("A 3D navigation backend of a plugin has no name, and the app chooses a backend by its name.");
    }
}

std::string_view ContractBackend3D::getName() const noexcept {
    return name;
}

std::unique_ptr<NavMeshBackend3D> ContractBackend3D::bake(const SourceGeometry3D& source, const NavMeshSettings3D& settings) const {
    ContractTypes3D::GeometryLists lists;
    const Geometry3D geometry = ContractTypes3D::toContract(source, lists);
    const BakeSettings3D crossing = ContractTypes3D::toContract(settings);
    const NavMesh3DClient mesh = core::ContractError::asInvalidArgument([this, &geometry, &crossing] { return client.bake(geometry, crossing); });
    return take(mesh);
}

// The plugin answers `invalid` with a sentence that names the file for bytes that it cannot read, which the asset reports as a damaged file.
std::unique_ptr<NavMeshBackend3D> ContractBackend3D::decode(std::span<const std::uint8_t> bytes, std::string_view file) const {
    NavMesh3DClient mesh;
    try {
        mesh = client.decode(std::as_bytes(bytes), file);
    } catch (const core::ContractError& failure) {
        if (failure.getResult() != HAYLEN_RESULT_INVALID) {
            throw;
        }

        throw content::Error(content::Error::Code::UnsupportedFormat, failure.what());
    }

    return take(mesh);
}

std::unique_ptr<NavMeshBackend3D> ContractBackend3D::take(NavMesh3DClient mesh) const {
    if (!mesh.isPresent()) {
        throw std::runtime_error(std::format("The 3D navigation backend \"{}\" of a plugin answered without a navigation mesh.", name));
    }

    return std::make_unique<ContractNavMesh3D>(mesh);
}

} // namespace haylen::navigation3d
