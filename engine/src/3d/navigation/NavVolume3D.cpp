#include "haylen/3d/navigation/NavVolume3D.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

#include "3d/navigation/NavVolumeState3D.hpp"
#include "3d/navigation/VolumeBaker3D.hpp"
#include "haylen/3d/navigation/VolumeSearch3D.hpp"

namespace haylen::navigation3d {

const NavVolume3D::QueryOptions NavVolume3D::kDefaultQuery{};

void NavVolume3D::Settings::validate() const {
    if (!std::isfinite(cellSize) || cellSize < 0.01F || cellSize > 100.0F) {
        throw std::invalid_argument("The setting \"cellSize\" of a navigation volume must be a number from 0.01 to 100 meters.");
    }
    if (!std::isfinite(agentRadius) || agentRadius < 0.0F) {
        throw std::invalid_argument("The setting \"agentRadius\" of a navigation volume must be a finite number of at least 0.");
    }
    if (bounds && (bounds->isEmpty() || !bounds->min.isFinite() || !bounds->max.isFinite())) {
        throw std::invalid_argument("The setting \"bounds\" of a navigation volume must be a box of finite numbers whose largest corner lies at or above its smallest corner.");
    }
}

void NavVolume3D::QueryOptions::validate() const {
    if (!searchExtents.isFinite() || searchExtents.x < 0.0F || searchExtents.y < 0.0F || searchExtents.z < 0.0F) {
        throw std::invalid_argument("The option \"searchExtents\" of a query of a navigation volume must be a vector of finite numbers of at least zero.");
    }
    if (maxNodes == 0) {
        throw std::invalid_argument("The option \"maxNodes\" of a query of a navigation volume must be at least 1.");
    }
}

NavVolume3D::NavVolume3D(std::shared_ptr<const State> value) noexcept : state(std::move(value)) {}

NavVolume3D NavVolume3D::build(const SourceGeometry& source, const Settings& settings, core::JobSystem* jobs) {
    return NavVolume3D(VolumeBaker3D::bake(source, settings, jobs));
}

void NavVolume3D::buildAsync(core::JobSystem& jobs, std::shared_ptr<const SourceGeometry> source, const Settings& settings, BuildCallback callback) {
    settings.validate();
    // clang-format off
    jobs.run([&jobs, source = std::move(source), settings] {
        return build(*source, settings, &jobs);
    }, std::move(callback));
    // clang-format on
}

const NavVolume3D::Settings& NavVolume3D::getSettings() const noexcept {
    return state->settings;
}

const math::Box3D& NavVolume3D::getBounds() const noexcept {
    return state->bounds;
}

std::size_t NavVolume3D::getCellCount() const noexcept {
    return state->cells.size();
}

const std::vector<std::string>& NavVolume3D::getAreas() const noexcept {
    return state->areas;
}

std::uint8_t NavVolume3D::getArea(std::string_view name) const {
    return state->getArea(name);
}

std::optional<NavVolume3D::Location> NavVolume3D::findNearest(math::Vec3 point, const QueryOptions& options) const {
    options.validate();
    const QueryFilter defaultFilter;
    const std::optional<std::pair<std::uint32_t, math::Vec3>> found = state->findNearest(point, options.searchExtents, options.filter != nullptr ? *options.filter : defaultFilter);
    if (!found) {
        return std::nullopt;
    }

    return Location{.position = found->second, .area = state->cells[found->first].area};
}

std::optional<NavVolume3D::Path> NavVolume3D::findPath(math::Vec3 start, math::Vec3 goal, const QueryOptions& options) const {
    VolumeSearch3D search;
    Path path;
    if (!search.findPath(*this, start, goal, path, options)) {
        return std::nullopt;
    }

    return path;
}

void NavVolume3D::findPathAsync(core::JobSystem& jobs, math::Vec3 start, math::Vec3 goal, const QueryOptions& options, PathCallback callback) const {
    options.validate();
    const QueryFilter filter = options.filter != nullptr ? *options.filter : QueryFilter{};
    // clang-format off
    jobs.run([volume = *this, start, goal, options, filter] {
        QueryOptions own = options;
        own.filter = &filter;
        return volume.findPath(start, goal, own);
    }, std::move(callback));
    // clang-format on
}

std::optional<NavVolume3D::RayHit> NavVolume3D::raycast(math::Vec3 start, math::Vec3 end, const QueryOptions& options) const {
    options.validate();
    const QueryFilter defaultFilter;
    const QueryFilter& filter = options.filter != nullptr ? *options.filter : defaultFilter;
    const std::optional<std::uint32_t> cell = state->locate(start);
    if (!cell || filter.isExcluded(state->cells[*cell].area)) {
        return std::nullopt;
    }

    const State::Trace trace = state->trace(start, end, filter, std::numeric_limits<float>::infinity());
    return RayHit{.hit = trace.blocked, .fraction = trace.fraction, .position = start + (end - start) * trace.fraction, .normal = trace.normal};
}

std::vector<NavVolume3D::Cell> NavVolume3D::getCells() const {
    std::vector<Cell> cells;
    cells.reserve(state->cells.size());
    for (std::uint32_t cell = 0; cell < state->cells.size(); ++cell) {
        cells.push_back({.box = state->getCellBox(cell), .area = state->cells[cell].area});
    }

    return cells;
}

} // namespace haylen::navigation3d
