#include "2d/navigation/ContractBackend2D.hpp"

#include <format>
#include <stdexcept>

#include "2d/navigation/ContractNavMesh2D.hpp"
#include "2d/navigation/ContractTypes2D.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/core/ContractCapabilities.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/JobSystem.hpp"

namespace haylen::navigation2d {

// The name and the capabilities are kept as the backend is added, since both stay the same while it lives.
ContractBackend2D::ContractBackend2D(Backend2DClient backend, core::JobSystem& jobSystem) : client(backend), jobs(&jobSystem), name(backend.getName()), described(std::format("2D navigation backend \"{}\"", name)), capabilities(backend.getCapabilities()) {
    if (name.empty()) {
        throw std::invalid_argument("A 2D navigation backend of a plugin has no name, and the app chooses a backend by its name.");
    }

    if (const auto mismatch = client.findMismatch(capabilities)) {
        throw std::invalid_argument(core::ContractCapabilities::describe(described, "table", *mismatch));
    }
}

NavigationCapabilities2D ContractBackend2D::getCapabilities() const noexcept {
    return capabilities;
}

std::string_view ContractBackend2D::getName() const noexcept {
    return name;
}

std::unique_ptr<NavMeshBackend2D> ContractBackend2D::bake(const SourceGeometry2D& source, const NavMeshSettings2D& settings) const {
    ContractTypes2D::GeometryLists lists;
    const NavGeometry2D geometry = ContractTypes2D::toContract(source, lists);
    const BakeSettings2D crossing = ContractTypes2D::toContract(settings);
    const NavMesh2DClient mesh = core::ContractError::asInvalidArgument([this, &geometry, &crossing] { return calls->run([&] { return client.bake(geometry, crossing); }); });
    return hold(mesh);
}

// The plugin answers `invalid` with a sentence that names the file for bytes that it cannot read, which the asset reports as a damaged file.
std::unique_ptr<NavMeshBackend2D> ContractBackend2D::decode(std::span<const std::uint8_t> bytes, std::string_view file) const {
    NavMesh2DClient mesh;
    try {
        mesh = calls->run([&] { return client.decode(std::as_bytes(bytes), file); });
    } catch (const core::ContractError& failure) {
        if (failure.getResult() != HAYLEN_RESULT_INVALID) {
            throw;
        }

        throw content::Error(content::Error::Code::UnsupportedFormat, failure.what());
    }

    return hold(mesh);
}

std::unique_ptr<NavMeshBackend2D> ContractBackend2D::hold(NavMesh2DClient mesh) const {
    if (const auto mismatch = mesh.findMismatch(capabilities)) {
        if (jobs->isFrameThread()) {
            mesh.release();
        } else {
            jobs->postToFrame([mesh] { mesh.release(); });
        }

        throw core::ContractError(HAYLEN_RESULT_FAILED, core::ContractCapabilities::describe(described, "mesh", *mismatch));
    }

    return std::make_unique<ContractNavMesh2D>(mesh, capabilities, described);
}

} // namespace haylen::navigation2d
