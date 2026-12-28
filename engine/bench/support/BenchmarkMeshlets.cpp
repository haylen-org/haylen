#include "support/BenchmarkMeshlets.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <utility>

#include "3d/graphics/LodLevels3D.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::bench {

// The surfaces of a view as how near they lie, one over their distance along the view, with 0 where nothing lies, and a pyramid whose every number holds the farthest surface of the two by two numbers under it.
class BenchmarkMeshlets::DepthImage final {
  public:
    explicit DepthImage(math::Vec2 size) {
        levels.push_back(Level{.width = static_cast<int>(size.x), .height = static_cast<int>(size.y)});
        levels.front().nearness.assign(static_cast<std::size_t>(levels.front().width) * static_cast<std::size_t>(levels.front().height), 0.0F);
    }

    // Takes a point of clip space to pixels with how near it lies.
    [[nodiscard]] math::Vec3 toPixel(math::Vec4 clip) const noexcept {
        const float nearness = 1.0F / clip.w;
        return {(clip.x * nearness * 0.5F + 0.5F) * static_cast<float>(levels.front().width), (0.5F - clip.y * nearness * 0.5F) * static_cast<float>(levels.front().height), nearness};
    }

    // Draws a triangle that faces the view, whose corners run counter-clockwise on the screen, into the pixels whose middles it covers.
    void draw(math::Vec3 a, math::Vec3 b, math::Vec3 c) noexcept {
        Level& image = levels.front();
        const float area = getArea(a, b, c);
        if (area >= 0.0F) {
            return;
        }

        const auto lastColumn = static_cast<float>(image.width - 1);
        const auto lastRow = static_cast<float>(image.height - 1);
        const int left = static_cast<int>(std::clamp(std::ceil(std::min({a.x, b.x, c.x}) - 0.5F), 0.0F, lastColumn + 1.0F));
        const int right = static_cast<int>(std::clamp(std::floor(std::max({a.x, b.x, c.x}) - 0.5F), -1.0F, lastColumn));
        const int top = static_cast<int>(std::clamp(std::ceil(std::min({a.y, b.y, c.y}) - 0.5F), 0.0F, lastRow + 1.0F));
        const int bottom = static_cast<int>(std::clamp(std::floor(std::max({a.y, b.y, c.y}) - 0.5F), -1.0F, lastRow));
        for (int y = top; y <= bottom; ++y) {
            for (int x = left; x <= right; ++x) {
                const math::Vec3 middle{static_cast<float>(x) + 0.5F, static_cast<float>(y) + 0.5F, 0.0F};
                const float shareA = getArea(middle, b, c) / area;
                const float shareB = getArea(a, middle, c) / area;
                const float shareC = 1.0F - shareA - shareB;
                if (shareA >= 0.0F && shareB >= 0.0F && shareC >= 0.0F) {
                    float& nearness = image.nearness[image.getPlace(x, y)];
                    nearness = std::max(nearness, a.z * shareA + b.z * shareB + c.z * shareC);
                }
            }
        }
    }

    // Builds the levels of the pyramid once every surface drew.
    void buildPyramid() {
        while (levels.back().width > 1 || levels.back().height > 1) {
            const Level& below = levels.back();
            Level level{.width = (below.width + 1) / 2, .height = (below.height + 1) / 2};
            for (int y = 0; y < level.height; ++y) {
                for (int x = 0; x < level.width; ++x) {
                    level.nearness.push_back(below.getFarthest(x * 2, y * 2, std::min(x * 2 + 1, below.width - 1), std::min(y * 2 + 1, below.height - 1)));
                }
            }

            levels.push_back(std::move(level));
        }
    }

    // Whether every pixel that the box around the sphere may cover shows a surface in front of the whole box, by the test that the renderer makes of its copies on the GPU: a box that reaches behind the camera is always seen, and the part of the box on the screen widens by a pixel and reads the first level where it spans at most four numbers along each side.
    [[nodiscard]] bool hides(const math::Sphere3D& sphere, const math::Mat4& viewProjection) const noexcept {
        math::Vec2 least{std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
        math::Vec2 most{std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
        float nearest = 0.0F;
        for (int corner = 0; corner < 8; ++corner) {
            const math::Vec3 side{(corner & 1) != 0 ? 1.0F : -1.0F, (corner & 2) != 0 ? 1.0F : -1.0F, (corner & 4) != 0 ? 1.0F : -1.0F};
            const math::Vec4 clip = viewProjection * math::Vec4::fromVec3(sphere.center + side * sphere.radius, 1.0F);
            if (clip.w <= 0.0F) {
                return false;
            }

            const math::Vec3 pixel = toPixel(clip);
            least = {std::min(least.x, pixel.x), std::min(least.y, pixel.y)};
            most = {std::max(most.x, pixel.x), std::max(most.y, pixel.y)};
            nearest = std::max(nearest, pixel.z);
        }

        const Level& image = levels.front();
        const int left = static_cast<int>(std::clamp(std::floor(least.x) - 1.0F, 0.0F, static_cast<float>(image.width - 1)));
        const int right = static_cast<int>(std::clamp(std::floor(most.x) + 1.0F, 0.0F, static_cast<float>(image.width - 1)));
        const int top = static_cast<int>(std::clamp(std::floor(least.y) - 1.0F, 0.0F, static_cast<float>(image.height - 1)));
        const int bottom = static_cast<int>(std::clamp(std::floor(most.y) + 1.0F, 0.0F, static_cast<float>(image.height - 1)));
        std::size_t level = 0;
        while (level + 1 < levels.size() && ((right >> level) - (left >> level) > 3 || (bottom >> level) - (top >> level) > 3)) {
            ++level;
        }

        return nearest < levels[level].getFarthest(left >> level, top >> level, right >> level, bottom >> level);
    }

  private:
    struct Level {
        int width = 0;
        int height = 0;
        std::vector<float> nearness{};

        [[nodiscard]] std::size_t getPlace(int x, int y) const noexcept {
            return static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x);
        }

        [[nodiscard]] float getFarthest(int left, int top, int right, int bottom) const noexcept {
            float farthest = std::numeric_limits<float>::max();
            for (int y = top; y <= bottom; ++y) {
                for (int x = left; x <= right; ++x) {
                    farthest = std::min(farthest, nearness[getPlace(x, y)]);
                }
            }

            return farthest;
        }
    };

    // Twice the area of a triangle in pixels, below 0 for corners that run counter-clockwise, since the rows of the image run down.
    [[nodiscard]] static float getArea(math::Vec3 a, math::Vec3 b, math::Vec3 c) noexcept {
        return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    }

    std::vector<Level> levels;
};

BenchmarkMeshlets::Count& BenchmarkMeshlets::Count::operator+=(const Count& other) noexcept {
    whole += other.whole;
    drawn += other.drawn;
    outside += other.outside;
    facingAway += other.facingAway;
    hidden += other.hidden;
    return *this;
}

BenchmarkMeshlets::BenchmarkMeshlets(std::span<const graphics3d::MeshData3D> data) {
    for (const graphics3d::MeshData3D& source : data) {
        Mesh mesh{.positions = source.positions, .lods = source.lods, .sphere = source.sphere};
        std::vector<std::vector<graphics3d::MeshData3D::Submesh>> levels{source.getSubmeshes()};
        for (const graphics3d::MeshData3D::Lod& lod : source.lods) {
            levels.push_back(lod.submeshes);
        }

        // The tool splits the first level of a mesh, so each level joins it as a mesh of its own.
        for (const std::vector<graphics3d::MeshData3D::Submesh>& submeshes : levels) {
            graphics3d::MeshData3D level{.positions = source.positions};
            for (const graphics3d::MeshData3D::Submesh& submesh : submeshes) {
                for (std::uint32_t corner = 0; corner < submesh.indexCount; ++corner) {
                    level.indices.push_back(source.getCorner(submesh.firstIndex + corner));
                }
            }

            mesh.triangles.push_back(level.indices.size() / 3);
            mesh.levels.push_back(graphics3d::MeshTools3D::buildMeshlets(level));
        }

        meshes.push_back(std::move(mesh));
    }
}

BenchmarkMeshlets::Count BenchmarkMeshlets::count(std::span<const Copy> copies, const graphics3d::Camera3D& camera, math::Vec2 size) const {
    const math::Mat4 projection = camera.getProjectionMatrix(size, math::Mat4::DepthRange::ZeroToOne, false);
    const math::Mat4 viewProjection = projection * camera.getViewMatrix();
    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(viewProjection, math::Mat4::DepthRange::ZeroToOne);
    const float scale = std::max(projection.get(0, 0), projection.get(1, 1));

    // The copies in the view draw the level that their share of it picks, as the renderer picks it.
    Count result{};
    std::vector<std::vector<graphics3d::LodLimit3D>> limits;
    for (const Mesh& mesh : meshes) {
        limits.push_back(graphics3d::LodLevels3D::measure({}, mesh.lods));
    }

    std::vector<Shown> shown;
    DepthImage image(size);
    for (const Copy& copy : copies) {
        const Mesh& mesh = meshes[copy.mesh];
        result.whole += mesh.triangles.front();
        const math::Sphere3D sphere = place(mesh.sphere, copy.transform);
        if (frustum.classify(sphere) == math::Frustum3D::Containment::Outside) {
            continue;
        }

        const float share = sphere.radius * scale / std::max(math::Vec3::distance(sphere.center, camera.position), camera.nearPlane);
        shown.push_back({.copy = &copy, .mesh = &mesh, .level = graphics3d::LodLevels3D::pick(limits.at(copy.mesh), {.share = share}, 0), .sphere = sphere});
        draw(image, shown.back(), viewProjection);
    }

    image.buildPyramid();
    for (const Shown& each : shown) {
        if (image.hides(each.sphere, viewProjection)) {
            continue;
        }

        result.drawn += each.mesh->triangles[each.level];
        for (const graphics3d::MeshTools3D::Meshlet& meshlet : each.mesh->levels[each.level].meshlets) {
            const math::Sphere3D sphere = place(meshlet.bounds, each.copy->transform);
            if (frustum.classify(sphere) == math::Frustum3D::Containment::Outside) {
                result.outside += meshlet.triangleCount;
            } else if (facesAway(meshlet, sphere, each.copy->transform, camera.position)) {
                result.facingAway += meshlet.triangleCount;
            } else if (image.hides(sphere, viewProjection)) {
                result.hidden += meshlet.triangleCount;
            }
        }
    }

    return result;
}

math::Sphere3D BenchmarkMeshlets::place(const math::Sphere3D& sphere, const math::Mat4& transform) noexcept {
    return {transform.apply(sphere.center), sphere.radius * transform.applyVector({1.0F, 0.0F, 0.0F}).getLength()};
}

bool BenchmarkMeshlets::facesAway(const graphics3d::MeshTools3D::Meshlet& meshlet, const math::Sphere3D& sphere, const math::Mat4& transform, math::Vec3 eye) {
    // A meshlet whose triangles face every way has no cone.
    if (meshlet.coneCutoff >= 1.0F) {
        return false;
    }

    const math::Vec3 sight = sphere.center - eye;
    const math::Vec3 axis = transform.applyVector(meshlet.coneAxis).getNormalized();
    return math::Vec3::dot(sight, axis) >= meshlet.coneCutoff * sight.getLength() + sphere.radius;
}

// Draws the depth of the level of a copy. A triangle that reaches behind the camera draws nothing, so it hides nothing.
void BenchmarkMeshlets::draw(DepthImage& image, const Shown& shown, const math::Mat4& viewProjection) {
    const math::Mat4 transform = viewProjection * shown.copy->transform;
    const graphics3d::MeshTools3D::Meshlets& level = shown.mesh->levels[shown.level];
    std::vector<math::Vec4> corners;
    for (const graphics3d::MeshTools3D::Meshlet& meshlet : level.meshlets) {
        corners.clear();
        for (std::uint32_t vertex = 0; vertex < meshlet.vertexCount; ++vertex) {
            corners.push_back(transform * math::Vec4::fromVec3(shown.mesh->positions[level.vertices[meshlet.vertexOffset + vertex]], 1.0F));
        }

        for (std::uint32_t triangle = 0; triangle < meshlet.triangleCount; ++triangle) {
            const std::size_t first = meshlet.triangleOffset + static_cast<std::size_t>(triangle) * 3;
            const std::array<math::Vec4, 3> clip{corners[level.triangles[first]], corners[level.triangles[first + 1]], corners[level.triangles[first + 2]]};
            if (clip[0].w > 0.0F && clip[1].w > 0.0F && clip[2].w > 0.0F) {
                image.draw(image.toPixel(clip[0]), image.toPixel(clip[1]), image.toPixel(clip[2]));
            }
        }
    }
}

} // namespace haylen::bench
