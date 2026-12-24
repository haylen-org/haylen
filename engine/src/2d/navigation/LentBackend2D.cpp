#include "2d/navigation/LentBackend2D.hpp"

#include <cstdint>

#include "2d/navigation/ContractTypes2D.hpp"
#include "2d/navigation/LentNavMesh2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::navigation2d {

std::string_view LentBackend2D::getName() noexcept {
    return backend->getName();
}

NavigationCapabilities2D LentBackend2D::getCapabilities() noexcept {
    return backend->getCapabilities();
}

NavMesh2DClient LentBackend2D::bake(const NavGeometry2D& geometry, const BakeSettings2D& settings) {
    // clang-format off
    NavMesh2D mesh = core::ContractError::asInvalidResult([this, &geometry, &settings] {
        const std::shared_ptr<const SourceGeometry2D> source = ContractTypes2D::fromContract(geometry);
        return NavMesh2D::build(*backend, *source, ContractTypes2D::fromContract(settings));
    });
    // clang-format on
    return LentNavMesh2D::lend(std::make_shared<NavMesh2D>(std::move(mesh)), jobs);
}

// A file that the backend refuses answers `invalid` with the sentence that names it.
NavMesh2DClient LentBackend2D::decode(std::span<const std::byte> bytes, std::string_view file) {
    const std::span<const std::uint8_t> data(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size());
    try {
        return LentNavMesh2D::lend(std::make_shared<NavMesh2D>(NavMesh2D::decode(*backend, data, file)), jobs);
    } catch (const content::Error& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

} // namespace haylen::navigation2d
