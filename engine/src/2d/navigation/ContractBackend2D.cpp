#include "2d/navigation/ContractBackend2D.hpp"

#include <format>
#include <stdexcept>

#include "2d/navigation/ContractNavMesh2D.hpp"
#include "2d/navigation/ContractTypes2D.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::navigation2d {

// The name is kept as the backend is added, since the registry knows the backend by it while it stays.
ContractBackend2D::ContractBackend2D(Backend2DClient backend) : client(backend), name(backend.getName()) {
    if (name.empty()) {
        throw std::invalid_argument("A 2D navigation backend of a plugin has no name, and the app chooses a backend by its name.");
    }
}

std::string_view ContractBackend2D::getName() const noexcept {
    return name;
}

std::unique_ptr<NavMeshBackend2D> ContractBackend2D::bake(const SourceGeometry2D& source, const NavMeshSettings2D& settings) const {
    ContractTypes2D::GeometryLists lists;
    const Geometry2D geometry = ContractTypes2D::toContract(source, lists);
    const BakeSettings2D crossing = ContractTypes2D::toContract(settings);
    const NavMesh2DClient mesh = core::ContractError::asInvalidArgument([this, &geometry, &crossing] { return client.bake(geometry, crossing); });
    return take(mesh);
}

// The plugin answers `invalid` with a sentence that names the file for bytes that it cannot read, which the asset reports as a damaged file.
std::unique_ptr<NavMeshBackend2D> ContractBackend2D::decode(std::span<const std::uint8_t> bytes, std::string_view file) const {
    NavMesh2DClient mesh;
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

std::unique_ptr<NavMeshBackend2D> ContractBackend2D::take(NavMesh2DClient mesh) const {
    if (!mesh.isPresent()) {
        throw std::runtime_error(std::format("The 2D navigation backend \"{}\" of a plugin answered without a navigation mesh.", name));
    }

    return std::make_unique<ContractNavMesh2D>(mesh);
}

} // namespace haylen::navigation2d
