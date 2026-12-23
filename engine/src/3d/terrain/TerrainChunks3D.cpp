#include "3d/terrain/TerrainChunks3D.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <utility>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::terrain3d {

void TerrainChunks3D::setSource(const TerrainSource3D& value) {
    if (source == value) {
        return;
    }

    source = value;
    next.clear();
    lifetime.restart();
    changing = false;
    stale = true;
}

// A look of the same material keeps the images of the terrains, which only another material or a change of their ground writes again.
void TerrainChunks3D::setLook(Look value) {
    stale = stale || look.lodDistance != value.lodDistance;
    if (!(look.material == value.material)) {
        paints.clear();
    }

    look = std::move(value);
    repaints = true;
    for (Paint& paint : paints) {
        if (paint.surface) {
            paint.surface->setOptions(getSurface(*paint.terrain));
            paint.taken = false;
        }
    }
}

void TerrainChunks3D::setVisible(bool value) {
    repaints = repaints || look.visible != value;
    look.visible = value;
}

void TerrainChunks3D::see(const graphics3d::RenderWorld3D::View& view) {
    viewers.push_back(view.viewer);
    watched = true;
}

// The world calls it once for each view after every view of the frame was seen, so the first call does the work of the frame.
void TerrainChunks3D::prepare(graphics3d::RenderWorld3D& world) {
    if (viewers.empty()) {
        return;
    }

    if (!changing) {
        aim();
    }
    viewers.clear();

    if (changing) {
        upload();
    }
    if (changing && std::ranges::all_of(next, [](const Piece& piece) { return piece.mesh.isValid(); })) {
        swap(world);
    }
    if (changing && shown.empty()) {
        services.frames.markIncomplete();
    }

    for (Piece& piece : shown) {
        show(world, piece);
    }
    for (Paint& paint : paints) {
        refresh(paint);
    }
    repaints = false;
}

bool TerrainChunks3D::shows(const Piece& piece, const TerrainLod3D::Chunk& chunk) const noexcept {
    const TerrainLod3D::Chunk& held = piece.chunk;
    return piece.terrain.get() == source.getTiles()[chunk.tile].terrain && held.level == chunk.level && held.column == chunk.column && held.row == chunk.row && held.stitches == chunk.stitches && held.revision == chunk.revision;
}

// The samples of every new chunk are read at once, so all of them hold the ground of one moment and their edges meet.
void TerrainChunks3D::aim() {
    const std::uint64_t current = source.getSignature();
    if (!stale && current == signature && viewers == aimed) {
        return;
    }

    stale = false;
    signature = current;
    aimed.assign(viewers.begin(), viewers.end());
    const std::span<const TerrainLod3D::Tile> tiles = source.getTiles();
    const std::span<const TerrainLod3D::Chunk> chunks = lod.select(tiles, viewers, {.lodDistance = look.lodDistance});
    if (std::ranges::equal(shown, chunks, [this](const Piece& piece, const TerrainLod3D::Chunk& chunk) { return shows(piece, chunk); })) {
        return;
    }

    changing = true;
    for (const TerrainLod3D::Chunk& chunk : chunks) {
        const auto held = std::ranges::find_if(shown, [this, &chunk](const Piece& piece) { return shows(piece, chunk); });
        Piece& piece = next.emplace_back(Piece{.terrain = source.share(tiles[chunk.tile]), .chunk = chunk});
        if (held != shown.end()) {
            piece.mesh = held->mesh;
        } else {
            build(piece);
        }
    }
}

void TerrainChunks3D::build(Piece& piece) {
    piece.building = std::make_shared<Building>();
    // clang-format off
    services.jobs.run([samples = TerrainLod3D::readSamples(source.getTiles(), piece.chunk)] { return TerrainLod3D::buildMesh(samples); },
        [building = piece.building](core::JobSystem::Result<graphics3d::MeshData3D> result) {
            if (!result.isOk()) {
                throw std::runtime_error(result.error);
            }

            building->data = std::move(result.value);
        }, {.owner = lifetime.getLifetime()});
    // clang-format on
}

// At least one mesh reaches the GPU in each frame, so the chunks always move on.
void TerrainChunks3D::upload() {
    const auto start = std::chrono::steady_clock::now();
    const std::chrono::duration<double> budget(services.assets.getUploadBudget());
    for (Piece& piece : next) {
        if (piece.mesh.isValid() || !piece.building->data) {
            continue;
        }

        piece.mesh = graphics3d::Mesh3D::create(services.device, *piece.building->data, {.contour = false, .label = "haylen-terrain3d-chunk"});
        piece.building.reset();
        if (std::chrono::steady_clock::now() - start >= budget) {
            return;
        }
    }
}

// The chunks that stay keep their instances, so views that follow the motion of their surfaces keep what they gathered of them.
void TerrainChunks3D::swap(graphics3d::RenderWorld3D& world) {
    for (Piece& piece : shown) {
        const auto kept = std::ranges::find_if(next, [&piece](const Piece& other) { return other.mesh == piece.mesh; });
        if (kept != next.end()) {
            kept->instance = piece.instance;
            kept->position = piece.position;
        } else {
            world.remove(piece.instance);
        }
    }

    std::swap(shown, next);
    next.clear();
    changing = false;
    std::erase_if(paints, [this](const Paint& paint) { return std::ranges::none_of(shown, [&paint](const Piece& piece) { return piece.terrain == paint.terrain; }); });
}

math::Mat4 TerrainChunks3D::getTransform(const Piece& piece) noexcept {
    return math::Mat4::compose(TerrainLod3D::getOrigin(*piece.terrain, piece.chunk), math::Quat::identity(), {1.0F, 1.0F, 1.0F});
}

void TerrainChunks3D::show(graphics3d::RenderWorld3D& world, Piece& piece) {
    const math::Vec3 position = piece.terrain->getOptions().position;
    if (!piece.instance.isValid()) {
        piece.position = position;
        piece.instance = world.add({.mesh = piece.mesh, .materials = {getPaint(piece.terrain).material}, .transform = getTransform(piece), .layers = look.layers, .castsShadows = look.castsShadows, .visible = look.visible});
        return;
    }

    if (piece.position != position) {
        piece.position = position;
        world.setTransform(piece.instance, getTransform(piece));
    }
    if (repaints) {
        world.setMaterials(piece.instance, {getPaint(piece.terrain).material});
        world.setLayers(piece.instance, look.layers);
        world.setCastsShadows(piece.instance, look.castsShadows);
        world.setVisible(piece.instance, look.visible);
    }
}

TerrainSurface3D::Options TerrainChunks3D::getSurface(const Terrain3D& terrain) const {
    TerrainSurface3D::Options surface = look.surface;
    surface.layers.resize(std::max(surface.layers.size(), static_cast<std::size_t>(terrain.getOptions().layers)));
    return surface;
}

TerrainChunks3D::Paint& TerrainChunks3D::getPaint(const std::shared_ptr<Terrain3D>& terrain) {
    const auto held = std::ranges::find(paints, terrain, &Paint::terrain);
    if (held != paints.end()) {
        return *held;
    }

    Paint& paint = paints.emplace_back(Paint{.terrain = terrain, .material = look.material});
    if (TerrainSurface3D::suits(look.material)) {
        paint.material = graphics3d::Material3D::create(look.material.getOptions());
        paint.surface.emplace(getSurface(*terrain));
    }

    return paint;
}

void TerrainChunks3D::refresh(Paint& paint) {
    if (!paint.surface) {
        return;
    }

    const std::uint32_t version = look.material.getVersion();
    const std::uint32_t revision = paint.terrain->getRevision();
    const math::Vec3 position = paint.terrain->getOptions().position;
    if (paint.taken && paint.version == version && paint.revision == revision && paint.position == position) {
        return;
    }

    if (!paint.taken || paint.version != version) {
        paint.material.assign(look.material);
    }

    paint.surface->update(services.device, paint.terrain, paint.material);
    paint.taken = true;
    paint.version = version;
    paint.revision = revision;
    paint.position = position;
}

bool TerrainChunks3D::owns(graphics3d::MeshInstance3D instance) const noexcept {
    return std::ranges::find(shown, instance, &Piece::instance) != shown.end();
}

std::optional<graphics3d::RenderWorld3D::Hit> TerrainChunks3D::raycast(const graphics3d::RenderWorld3D&, const math::Ray3D& ray, const graphics3d::RenderWorld3D::RaycastOptions& options) const {
    if ((look.layers & options.layers) == 0 || (!look.visible && !options.hidden)) {
        return std::nullopt;
    }

    const std::optional<math::RayHit3D> hit = source.raycast(ray);
    if (!hit) {
        return std::nullopt;
    }

    // The point lies on the edge of a chunk or inside one, so the chunk nearest to it on x and z holds it.
    const Piece* nearest = nullptr;
    float least = std::numeric_limits<float>::max();
    for (const Piece& piece : shown) {
        const math::Vec3 corner = TerrainLod3D::getOrigin(*piece.terrain, piece.chunk);
        const float side = static_cast<float>(piece.terrain->getOptions().chunkCells << piece.chunk.level) * piece.terrain->getSpacing();
        const math::Vec3 inside{std::clamp(hit->point.x, corner.x, corner.x + side), hit->point.y, std::clamp(hit->point.z, corner.z, corner.z + side)};
        const float distance = math::Vec3::distance(inside, hit->point);
        if (distance < least) {
            least = distance;
            nearest = &piece;
        }
    }

    if (nearest == nullptr || !nearest->instance.isValid()) {
        return std::nullopt;
    }

    const bool front = math::Vec3::dot(hit->normal, ray.direction) <= 0.0F;
    return graphics3d::RenderWorld3D::Hit{.instance = nearest->instance, .point = hit->point, .normal = front ? hit->normal : -hit->normal, .smoothNormal = hit->normal, .front = front, .distance = hit->distance};
}

void TerrainChunks3D::leave(graphics3d::RenderWorld3D& world) noexcept {
    for (Piece& piece : shown) {
        world.remove(piece.instance);
        piece.instance = {};
    }
}

} // namespace haylen::terrain3d
