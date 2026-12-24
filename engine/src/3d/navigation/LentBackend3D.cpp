#include "3d/navigation/LentBackend3D.hpp"

#include <cstdint>

#include "3d/navigation/ContractTypes3D.hpp"
#include "3d/navigation/LentNavMesh3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::navigation3d {

std::string_view LentBackend3D::getName() noexcept {
    return backend->getName();
}

NavigationCapabilities3D LentBackend3D::getCapabilities() noexcept {
    return backend->getCapabilities();
}

NavMesh3DClient LentBackend3D::bake(const NavGeometry3D& geometry, const BakeSettings3D& settings) {
    // clang-format off
    NavMesh3D mesh = core::ContractError::asInvalidResult([this, &geometry, &settings] {
        const std::shared_ptr<const SourceGeometry3D> source = ContractTypes3D::fromContract(geometry);
        return NavMesh3D::build(*backend, *source, ContractTypes3D::fromContract(settings));
    });
    // clang-format on
    return LentNavMesh3D::lend(std::make_shared<NavMesh3D>(std::move(mesh)), jobs);
}

// A file that the backend refuses answers `invalid` with the sentence that names it.
NavMesh3DClient LentBackend3D::decode(std::span<const std::byte> bytes, std::string_view file) {
    const std::span<const std::uint8_t> data(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size());
    try {
        return LentNavMesh3D::lend(std::make_shared<NavMesh3D>(NavMesh3D::decode(*backend, data, file)), jobs);
    } catch (const content::Error& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

} // namespace haylen::navigation3d
