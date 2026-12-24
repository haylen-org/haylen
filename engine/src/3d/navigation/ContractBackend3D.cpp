#include "3d/navigation/ContractBackend3D.hpp"

#include <format>
#include <stdexcept>

#include "3d/navigation/ContractNavMesh3D.hpp"
#include "3d/navigation/ContractTypes3D.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/core/ContractCapabilities.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::navigation3d {

// The name and the capabilities are kept as the backend is added, since both stay the same while it lives.
ContractBackend3D::ContractBackend3D(Backend3DClient backend) : client(backend), name(backend.getName()), described(std::format("3D navigation backend \"{}\"", name)), capabilities(backend.getCapabilities()) {
    if (name.empty()) {
        throw std::invalid_argument("A 3D navigation backend of a plugin has no name, and the app chooses a backend by its name.");
    }

    if (const auto mismatch = client.findMismatch(capabilities)) {
        throw std::invalid_argument(core::ContractCapabilities::describe(described, "table", *mismatch));
    }
}

NavigationCapabilities3D ContractBackend3D::getCapabilities() const noexcept {
    return capabilities;
}

std::string_view ContractBackend3D::getName() const noexcept {
    return name;
}

std::unique_ptr<NavMeshBackend3D> ContractBackend3D::bake(const SourceGeometry3D& source, const NavMeshSettings3D& settings) const {
    ContractTypes3D::GeometryLists lists;
    const NavGeometry3D geometry = ContractTypes3D::toContract(source, lists);
    const BakeSettings3D crossing = ContractTypes3D::toContract(settings);
    return core::ContractError::asInvalidArgument([this, &geometry, &crossing] { return calls->run([&] { return hold(client.bake(geometry, crossing)); }); });
}

// The plugin answers `invalid` with a sentence that names the file for bytes that it cannot read, which the asset reports as a damaged file.
std::unique_ptr<NavMeshBackend3D> ContractBackend3D::decode(std::span<const std::uint8_t> bytes, std::string_view file) const {
    try {
        return calls->run([&] { return hold(client.decode(std::as_bytes(bytes), file)); });
    } catch (const core::ContractError& failure) {
        if (failure.getResult() != HAYLEN_RESULT_INVALID) {
            throw;
        }

        throw content::Error(content::Error::Code::UnsupportedFormat, failure.what());
    }
}

std::unique_ptr<NavMeshBackend3D> ContractBackend3D::hold(NavMesh3DClient mesh) const {
    if (const auto mismatch = mesh.findMismatch(capabilities)) {
        mesh.release();
        throw core::ContractError(HAYLEN_RESULT_FAILED, core::ContractCapabilities::describe(described, "mesh", *mismatch));
    }

    return std::make_unique<ContractNavMesh3D>(mesh, capabilities, described);
}

} // namespace haylen::navigation3d
