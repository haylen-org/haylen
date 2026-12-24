#include "3d/gltf/DataValidator3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>

#include "3d/gltf/AccessorView3D.hpp"
#include "3d/gltf/FormatNames3D.hpp"
#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/3d/gltf/GltfAnimationPointer3D.hpp"

namespace haylen::gltf {

using Problem = GltfReadError3D::Problem;

DataValidator3D::DataValidator3D(const GltfDocument3D& target, const GltfLimits3D& readerLimits, ValueMeter3D& valueMeter, const Diagnostics3D& documentDiagnostics, std::span<const double> steps, GltfReader3D::Empty value) : document(target), limits(readerLimits), meter(valueMeter), diagnostics(documentDiagnostics), checks(target.accessors.size()), compressionSteps(steps), empty(value) {}

void DataValidator3D::validate(const GltfDocument3D& document, const GltfLimits3D& limits, ValueMeter3D& meter, const Diagnostics3D& diagnostics, std::span<const double> compressionSteps, GltfReader3D::Empty empty) {
    DataValidator3D validator(document, limits, meter, diagnostics, compressionSteps, empty);
    validator.collect();
    for (std::size_t accessor = 0; accessor < document.accessors.size(); ++accessor) {
        validator.validateSparse(accessor);
    }

    for (std::size_t accessor = 0; accessor < document.accessors.size(); ++accessor) {
        validator.validateAccessor(accessor);
    }

    validator.validateSkinning();
    validator.validateManifolds();
}

void DataValidator3D::validateFilled(const GltfDocument3D& document, const GltfLimits3D& limits, ValueMeter3D& meter, const Diagnostics3D& diagnostics, std::span<const std::size_t> accessors) {
    const std::vector<double> steps(document.accessors.size(), 0.0);
    DataValidator3D validator(document, limits, meter, diagnostics, steps, GltfReader3D::Empty::Awaited);
    validator.collect();
    for (const std::size_t accessor : accessors) {
        validator.validateSparse(accessor);
        validator.validateAccessor(accessor);
    }

    validator.validateSkinning();
    validator.validateManifolds();
}

void DataValidator3D::collect() {
    for (std::size_t meshIndex = 0; meshIndex < document.meshes.size(); ++meshIndex) {
        const GltfMesh3D& mesh = document.meshes[meshIndex];
        if (mesh.source) {
            std::ranges::for_each(mesh.primitives, [this](const GltfMesh3D::Primitive& primitive) { describe(primitive); });
            continue;
        }

        for (std::size_t index = 0; index < mesh.primitives.size(); ++index) {
            const GltfMesh3D::Primitive& primitive = mesh.primitives[index];
            if (primitive.octree && primitive.octree->source) {
                describe(primitive);
                continue;
            }

            const std::string owner = Diagnostics3D::item("primitive", index, Diagnostics3D::item("mesh", meshIndex));
            const std::uint64_t vertices = document.accessors[primitive.attributes.front().accessor].count;
            const bool compressed = primitive.gaussianSplatting && primitive.gaussianSplatting->spzBufferView;
            for (const GltfMesh3D::Attribute& attribute : primitive.attributes) {
                const GltfAccessor3D& accessor = document.accessors[attribute.accessor];
                checks[attribute.accessor].described |= compressed && !accessor.bufferView && !accessor.sparse;
            }

            // The integers of quantized normals and tangents round every component, so only floats follow the rules of a unit vector and of a handedness.
            const std::optional<std::size_t> normals = primitive.findAttribute("NORMAL");
            if (normals && FormatNames3D::isFloating(document.accessors[*normals].componentType)) {
                checks[*normals].normals = "the normals of " + owner;
            }

            const std::optional<std::size_t> tangents = primitive.findAttribute("TANGENT");
            if (tangents && FormatNames3D::isFloating(document.accessors[*tangents].componentType)) {
                checks[*tangents].tangents = "the tangents of " + owner;
            }

            const std::optional<std::size_t> colors = primitive.findAttribute("COLOR_0");
            if (colors && FormatNames3D::isFloating(document.accessors[*colors].componentType)) {
                checks[*colors].colors = "the colors of " + owner;
            }

            if (primitive.indices) {
                Checks& indices = checks[*primitive.indices];
                indices.vertices = indices.indices.empty() ? vertices : std::min(indices.vertices, vertices);
                indices.indices = "the indices of " + owner;
            }
        }

        if (mesh.manifold) {
            const std::uint64_t vertices = document.accessors[mesh.manifold->primitive.attributes.front().accessor].count;
            for (const std::optional<std::size_t> accessor : {mesh.manifold->primitive.indices, mesh.manifold->mergeValues}) {
                if (accessor) {
                    Checks& indices = checks[*accessor];
                    indices.vertices = indices.indices.empty() ? vertices : std::min(indices.vertices, vertices);
                    indices.indices = "the vertices of the manifold of " + Diagnostics3D::item("mesh", meshIndex);
                }
            }
        }
    }

    for (std::size_t index = 0; index < document.nodes.size(); ++index) {
        if (const std::optional<std::size_t> rotations = document.nodes[index].findInstanceAttribute("ROTATION")) {
            checks[*rotations].rotations = "the rotations of the copies of " + Diagnostics3D::item("node", index);
        }
    }

    for (std::size_t index = 0; index < document.skins.size(); ++index) {
        const GltfSkin3D& skin = document.skins[index];
        if (skin.inverseBindMatrices) {
            Checks& matrices = checks[*skin.inverseBindMatrices];
            matrices.inverseBindMatrices = "the inverse bind matrices of " + Diagnostics3D::item("skin", index);
            matrices.joints = std::max<std::uint64_t>(matrices.joints, skin.joints.size());
        }
    }

    for (std::size_t index = 0; index < document.animations.size(); ++index) {
        const GltfAnimation3D& animation = document.animations[index];
        const std::string owner = Diagnostics3D::item("animation", index);
        for (std::size_t sampler = 0; sampler < animation.samplers.size(); ++sampler) {
            checks[animation.samplers[sampler].input].times = "the times of " + Diagnostics3D::item("sampler", sampler, owner);
        }

        for (const GltfAnimation3D::Channel& channel : animation.channels) {
            const std::optional<GltfAnimationPointer3D> pointer = channel.path == GltfAnimation3D::Path::Pointer ? GltfAnimationPointer3D::parse(channel.pointer) : std::nullopt;
            const bool pointedRotation = pointer && pointer->object == GltfAnimationPointer3D::Object::Node && pointer->property == GltfAnimationPointer3D::Property::Rotation;
            if ((channel.node && channel.path == GltfAnimation3D::Path::Rotation) || pointedRotation) {
                const GltfAnimation3D::Sampler& sampler = animation.samplers[channel.sampler];
                Checks& rotations = checks[sampler.output];
                rotations.rotations = "the rotations of " + Diagnostics3D::item("sampler", channel.sampler, owner);
                rotations.cubicSpline = sampler.interpolation == animation::Interpolation::CubicSpline;
            }
        }
    }
}

// The accessors of a primitive whose bytes stay in the file tell what the file holds, and `MeshSource3D` checks the data of meshes once it reads them.
void DataValidator3D::describe(const GltfMesh3D::Primitive& primitive) {
    // clang-format off
    const auto mark = [this](std::size_t accessor) {
        const GltfAccessor3D& entry = document.accessors[accessor];
        checks[accessor].described |= !entry.bufferView && !entry.sparse;
    };
    const auto markAll = [&mark](const std::vector<GltfMesh3D::Attribute>& attributes) {
        std::ranges::for_each(attributes, mark, &GltfMesh3D::Attribute::accessor);
    };
    // clang-format on
    markAll(primitive.attributes);
    std::ranges::for_each(primitive.targets, markAll);
    if (primitive.indices) {
        mark(*primitive.indices);
    }
}

void DataValidator3D::validateSparse(std::size_t accessor) {
    const GltfAccessor3D& found = document.accessors[accessor];
    if (!found.sparse) {
        return;
    }

    meter.take(found.sparse->count, GltfAccessor3D::getComponentSize(found.sparse->indicesComponentType));
    const AccessorView3D view(document, accessor);
    for (std::uint64_t position = 0; position < found.sparse->count; ++position) {
        const std::uint64_t index = view.getSparseIndex(position);
        if (index >= found.count) {
            diagnostics.invalid(Problem::InvalidSparseIndices, "the sparse index " + std::to_string(position) + " of accessor " + std::to_string(accessor) + " names element " + std::to_string(index) + ", past its " + std::to_string(found.count) + " elements");
        }

        if (position > 0 && index <= view.getSparseIndex(position - 1)) {
            diagnostics.invalid(Problem::InvalidSparseIndices, "the sparse indices of accessor " + std::to_string(accessor) + " do not grow at index " + std::to_string(position));
        }
    }
}

void DataValidator3D::fail(Problem problem, std::size_t accessor, std::uint64_t element, const std::string& use, std::string_view rule) const {
    const std::string subject = "element " + std::to_string(element) + " of accessor " + std::to_string(accessor) + (use.empty() ? "" : ", " + use + ",");
    diagnostics.invalid(problem, subject + " " + std::string(rule));
}

// A view of the codecs of meshoptimizer names its stream, and what Draco decoded and the readers of extensions unpacked lies in buffers of the reader.
bool DataValidator3D::isCompressed(const GltfAccessor3D& accessor) const noexcept {
    if (!accessor.bufferView) {
        return false;
    }

    const GltfBufferView3D& view = document.bufferViews[*accessor.bufferView];
    const GltfBuffer3D::Storage storage = document.buffers[view.buffer].storage;
    return view.compression || storage == GltfBuffer3D::Storage::Decoded || storage == GltfBuffer3D::Storage::Extension;
}

void DataValidator3D::validateAccessor(std::size_t accessor) {
    const GltfAccessor3D& found = document.accessors[accessor];
    const Checks& check = checks[accessor];
    if (check.described || isAwaited(accessor)) {
        return;
    }

    const bool floats = FormatNames3D::isFloating(found.componentType);
    const bool bounded = !isCompressed(found) && (!found.min.empty() || !found.max.empty());
    const bool needed = floats || bounded || !check.indices.empty() || !check.times.empty() || !check.rotations.empty() || !check.inverseBindMatrices.empty();
    if (!needed) {
        return;
    }

    meter.take(found.count, found.getElementSize());

    const std::size_t components = found.getComponentCount();
    std::array<double, AccessorView3D::kMaxComponents> lowest{};
    std::array<double, AccessorView3D::kMaxComponents> highest{};
    lowest.fill(std::numeric_limits<double>::infinity());
    highest.fill(-std::numeric_limits<double>::infinity());
    const double restart = FormatNames3D::getHighest(found.componentType);
    double previousTime = 0.0;

    // clang-format off
    const auto visit = [&](std::uint64_t element, const std::array<double, AccessorView3D::kMaxComponents>& values) {
        for (std::size_t component = 0; component < components; ++component) {
            const double value = values[component];
            if (floats && !std::isfinite(value)) {
                fail(Problem::NonFinite, accessor, element, std::string(), "is not a finite number");
            }

            lowest[component] = std::min(lowest[component], value);
            highest[component] = std::max(highest[component], value);
        }

        if (!check.normals.empty() || !check.tangents.empty()) {
            const double length = std::sqrt(values[0] * values[0] + values[1] * values[1] + values[2] * values[2]);
            if (std::abs(length - 1.0) > FormatNames3D::kUnitLengthThresholdVec3 + compressionSteps[accessor]) {
                fail(Problem::NotUnit, accessor, element, check.normals.empty() ? check.tangents : check.normals, "is not a unit vector");
            }
        }

        if (!check.tangents.empty() && values[3] != 1.0 && values[3] != -1.0) {
            fail(Problem::InvalidSign, accessor, element, check.tangents, "gives a handedness other than 1 or -1");
        }

        if (!check.colors.empty()) {
            for (std::size_t component = 0; component < components; ++component) {
                if (values[component] < -compressionSteps[accessor] || values[component] > 1.0 + compressionSteps[accessor]) {
                    fail(Problem::NotClamped, accessor, element, check.colors, "holds a color outside the range from 0 to 1");
                }
            }
        }

        if (!check.indices.empty()) {
            if (values[0] == restart) {
                fail(Problem::PrimitiveRestart, accessor, element, check.indices, "is the largest value of its type, which restarts strips on some graphics APIs");
            }

            if (values[0] >= static_cast<double>(check.vertices)) {
                fail(Problem::IndexOutOfRange, accessor, element, check.indices, "names vertex " + std::to_string(static_cast<std::uint64_t>(values[0])) + " of the " + std::to_string(check.vertices) + " vertices of the primitive");
            }
        }

        if (!check.times.empty()) {
            if (values[0] < 0.0) {
                fail(Problem::InvalidTimes, accessor, element, check.times, "is a negative time");
            }

            if (element > 0 && values[0] <= previousTime) {
                fail(Problem::InvalidTimes, accessor, element, check.times, "is not later than the time before it");
            }

            previousTime = values[0];
        }

        // A cubic spline holds an in tangent, a value and an out tangent for each keyframe, and only the values are rotations. The length is that of the floats that the accessor reader gives, which the tracks of clips check again.
        if (!check.rotations.empty() && (!check.cubicSpline || element % 3 == 1)) {
            double squared = 0.0;
            for (std::size_t component = 0; component < 4; ++component) {
                const double value = static_cast<float>(AccessorView3D::normalize(found.componentType, values[component]));
                squared += value * value;
            }

            if (std::abs(std::sqrt(squared) - 1.0) > FormatNames3D::kUnitLengthThresholdVec4) {
                fail(Problem::NotUnit, accessor, element, check.rotations, "is not a unit quaternion");
            }
        }

        if (!check.inverseBindMatrices.empty() && element < check.joints && (values[3] != 0.0 || values[7] != 0.0 || values[11] != 0.0 || values[15] != 1.0)) {
            fail(Problem::InvalidInverseBindMatrix, accessor, element, check.inverseBindMatrices, "has a last row other than 0, 0, 0, 1");
        }
    };
    // clang-format on

    const AccessorView3D view(document, accessor);
    view.forEach(visit);

    if (!bounded) {
        return;
    }

    // The bounds of floats match the data as floats, and the bounds of integers match the stored integers, also of normalized ones.
    for (std::size_t component = 0; component < components; ++component) {
        const bool minimumDiffers = !found.min.empty() && found.min[component] != lowest[component];
        const bool maximumDiffers = !found.max.empty() && found.max[component] != highest[component];
        if (minimumDiffers || maximumDiffers) {
            const std::string bound = minimumDiffers ? "\"min\"" : "\"max\"";
            const double declared = minimumDiffers ? found.min[component] : found.max[component];
            const double actual = minimumDiffers ? lowest[component] : highest[component];
            diagnostics.invalid(Problem::BoundsMismatch, "the bound " + bound + " of accessor " + std::to_string(accessor) + " gives " + core::Json(declared).dump() + " for component " + std::to_string(component) + ", while its data gives " + core::Json(actual).dump());
        }
    }
}

bool DataValidator3D::isAwaited(std::size_t accessor) const noexcept {
    const GltfAccessor3D& found = document.accessors[accessor];
    return empty == GltfReader3D::Empty::Awaited && !found.bufferView && !found.sparse;
}

bool DataValidator3D::isManifoldAwaited(const GltfMesh3D& mesh) const noexcept {
    // clang-format off
    const auto awaits = [this](const GltfMesh3D::Primitive& primitive) {
        return (primitive.indices && isAwaited(*primitive.indices)) || std::ranges::any_of(primitive.attributes, [this](const GltfMesh3D::Attribute& attribute) { return isAwaited(attribute.accessor); });
    };
    // clang-format on
    const GltfMesh3D::Manifold& manifold = *mesh.manifold;
    const bool merges = manifold.mergeIndices && (isAwaited(*manifold.mergeIndices) || isAwaited(*manifold.mergeValues));
    return merges || awaits(manifold.primitive) || std::ranges::any_of(mesh.primitives, awaits);
}

void DataValidator3D::validateManifolds() {
    for (std::size_t mesh = 0; mesh < document.meshes.size(); ++mesh) {
        if (document.meshes[mesh].manifold && !isManifoldAwaited(document.meshes[mesh])) {
            validateManifold(mesh);
        }
    }
}

// Every edge of a triangle of a manifold, from one vertex to the next, meets exactly one edge of another triangle that runs the other way, so the triangles close a solid.
void DataValidator3D::validateManifold(std::size_t mesh) {
    const GltfMesh3D::Manifold& manifold = *document.meshes[mesh].manifold;
    const std::string owner = "the manifold of " + Diagnostics3D::item("mesh", mesh);
    const std::uint64_t corners = document.accessors[*manifold.primitive.indices].count;
    if (corners > limits.maxBufferBytes / sizeof(std::uint64_t)) {
        diagnostics.exceed("maxBufferBytes", limits.maxBufferBytes, "holds " + owner + " with " + std::to_string(corners) + " edges, which take too many bytes to pair up");
    }

    const std::vector<std::uint32_t> indices = readIntegers(*manifold.primitive.indices);
    std::vector<std::uint64_t> edges;
    edges.reserve(indices.size() / 3 * 3);
    for (std::size_t corner = 0; corner + 2 < indices.size(); corner += 3) {
        for (std::size_t side = 0; side < 3; ++side) {
            edges.push_back(std::uint64_t{indices[corner + side]} << 32U | indices[corner + (side + 1) % 3]);
        }
    }

    std::ranges::sort(edges);
    for (std::size_t edge = 0; edge < edges.size(); ++edge) {
        const std::uint64_t from = edges[edge] >> 32U;
        const std::uint64_t to = edges[edge] & 0xFFFFFFFFU;
        const auto named = [from, to] { return "the edge from vertex " + std::to_string(from) + " to vertex " + std::to_string(to); };
        if (edge > 0 && edges[edge] == edges[edge - 1]) {
            diagnostics.invalid(Problem::NotManifold, owner + " runs " + named() + " in two triangles");
        }

        if (!std::ranges::binary_search(edges, to << 32U | from)) {
            diagnostics.invalid(Problem::NotManifold, owner + " has " + named() + ", which no triangle runs the other way");
        }
    }

    if (manifold.mergeIndices) {
        validateMerges(mesh, indices);
    }
}

// The merges replace places of the indices of the primitives one after another, in growing order, each with a vertex at the position of the one it replaces, and the result is the indices of the manifold.
void DataValidator3D::validateMerges(std::size_t mesh, const std::vector<std::uint32_t>& indices) {
    const GltfMesh3D& found = document.meshes[mesh];
    const std::string owner = "the merges of the manifold of " + Diagnostics3D::item("mesh", mesh);
    std::uint64_t total = 0;
    for (const GltfMesh3D::Primitive& primitive : found.primitives) {
        total += document.accessors[*primitive.indices].count;
    }

    const std::string differs = owner + " turn the indices of its primitives into others than its own";
    if (total != indices.size() || document.accessors[*found.manifold->mergeIndices].count > total) {
        diagnostics.invalid(Problem::InvalidValue, differs);
    }

    const std::vector<std::uint32_t> places = readIntegers(*found.manifold->mergeIndices);
    const std::vector<std::uint32_t> vertices = readIntegers(*found.manifold->mergeValues);
    for (std::size_t merge = 0; merge < places.size(); ++merge) {
        if (places[merge] >= total || (merge > 0 && places[merge] <= places[merge - 1])) {
            diagnostics.invalid(Problem::InvalidValue, owner + " name place " + std::to_string(places[merge]) + " of the " + std::to_string(total) + " indices of its primitives, which lies past their end or not after the place before it");
        }
    }

    const std::size_t positionAccessor = *found.manifold->primitive.findAttribute("POSITION");
    meter.take(document.accessors[positionAccessor].count, 3 * sizeof(double));
    const std::vector<double> positions = AccessorReader3D::readDoubles(document, positionAccessor);
    std::size_t place = 0;
    std::size_t merge = 0;
    // clang-format off
    const auto join = [&](std::uint64_t, const std::array<double, AccessorView3D::kMaxComponents>& element) {
        auto vertex = static_cast<std::uint32_t>(element[0]);
        if (merge < places.size() && places[merge] == place) {
            const auto from = positions.begin() + static_cast<std::ptrdiff_t>(std::size_t{vertex} * 3);
            const auto to = positions.begin() + static_cast<std::ptrdiff_t>(std::size_t{vertices[merge]} * 3);
            if (!std::equal(from, from + 3, to)) {
                diagnostics.invalid(Problem::InvalidValue, owner + " join vertex " + std::to_string(vertex) + " to vertex " + std::to_string(vertices[merge]) + " at another position");
            }

            vertex = vertices[merge];
            ++merge;
        }

        if (vertex != indices[place]) {
            diagnostics.invalid(Problem::InvalidValue, differs);
        }

        ++place;
    };
    // clang-format on
    for (const GltfMesh3D::Primitive& primitive : found.primitives) {
        const GltfAccessor3D& accessor = document.accessors[*primitive.indices];
        meter.take(accessor.count, accessor.getElementSize());
        AccessorView3D(document, *primitive.indices).forEach(join);
    }
}

std::vector<std::uint32_t> DataValidator3D::readIntegers(std::size_t accessor) {
    meter.take(document.accessors[accessor].count, sizeof(std::uint32_t));
    return AccessorReader3D::readUnsigned(document, accessor);
}

void DataValidator3D::validateSkinning() {
    // The joints of a mesh name joints of every skin that bends it, so the skin with the fewest joints bounds them.
    std::vector<std::optional<std::uint64_t>> joints(document.meshes.size());
    for (const GltfNode3D& node : document.nodes) {
        if (node.mesh && node.skin) {
            const std::uint64_t count = document.skins[*node.skin].joints.size();
            joints[*node.mesh] = std::min(joints[*node.mesh].value_or(count), count);
        }
    }

    for (std::size_t meshIndex = 0; meshIndex < document.meshes.size(); ++meshIndex) {
        if (!joints[meshIndex] || document.meshes[meshIndex].source) {
            continue;
        }

        const GltfMesh3D& mesh = document.meshes[meshIndex];
        for (std::size_t index = 0; index < mesh.primitives.size(); ++index) {
            validateInfluences(mesh.primitives[index], *joints[meshIndex], Diagnostics3D::item("primitive", index, Diagnostics3D::item("mesh", meshIndex)));
        }
    }
}

void DataValidator3D::validateInfluences(const GltfMesh3D::Primitive& primitive, std::uint64_t joints, const std::string& owner) {
    // The accessors of the joints and of the weights of each set in turn, and the largest sum of what the compression of a mesh moves the weights of one vertex by.
    std::vector<std::size_t> accessors;
    double tolerance = 0.0;
    for (std::uint32_t set = 0;; ++set) {
        const std::optional<std::size_t> jointAccessor = primitive.findAttribute("JOINTS_" + std::to_string(set));
        const std::optional<std::size_t> weightAccessor = primitive.findAttribute("WEIGHTS_" + std::to_string(set));
        if (!jointAccessor || !weightAccessor) {
            break;
        }

        if (isAwaited(*jointAccessor) || isAwaited(*weightAccessor)) {
            return;
        }

        accessors.insert(accessors.end(), {*jointAccessor, *weightAccessor});
        tolerance += compressionSteps[*weightAccessor] * 4.0;
    }

    if (accessors.empty()) {
        return;
    }

    const auto [checked, added] = checkedInfluences.try_emplace(accessors, joints);
    if (!added && checked->second <= joints) {
        return;
    }

    checked->second = joints;
    std::vector<AccessorView3D> views;
    for (const std::size_t accessor : accessors) {
        meter.take(document.accessors[accessor].count, document.accessors[accessor].getElementSize());
        views.emplace_back(document, accessor);
    }

    const std::size_t width = views.size() * 4;
    const std::uint64_t vertices = views.front().getCount();
    std::vector<float> influences(width * static_cast<std::size_t>(std::min(vertices, kVertexWindow)));
    for (std::uint64_t first = 0; first < vertices; first += kVertexWindow) {
        const std::uint64_t end = std::min(first + kVertexWindow, vertices);
        for (std::size_t view = 0; view < views.size(); ++view) {
            const GltfAccessor3D& accessor = views[view].getAccessor();
            // clang-format off
            views[view].forEach(first, end, [&](std::uint64_t vertex, const std::array<double, AccessorView3D::kMaxComponents>& values) {
                const std::size_t start = static_cast<std::size_t>(vertex - first) * width + view * 4;
                for (std::size_t component = 0; component < 4; ++component) {
                    influences[start + component] = static_cast<float>(accessor.normalized ? AccessorView3D::normalize(accessor.componentType, values[component]) : values[component]);
                }
            });
            // clang-format on
        }

        for (std::uint64_t vertex = first; vertex < end; ++vertex) {
            validateVertex(vertex, std::span(influences).subspan(static_cast<std::size_t>(vertex - first) * width, width), joints, tolerance, owner);
        }
    }
}

void DataValidator3D::validateVertex(std::uint64_t vertex, std::span<const float> influences, std::uint64_t joints, double tolerance, const std::string& owner) {
    weighedBy.resize(std::max(weighedBy.size(), static_cast<std::size_t>(joints)), 0);
    ++weighed;
    float sum = 0.0F;
    double threshold = tolerance;
    for (std::size_t component = 0; component < 4; ++component) {
        for (std::size_t set = 0; set < influences.size(); set += 8) {
            const auto joint = static_cast<std::uint32_t>(influences[set + component]);
            const float weight = influences[set + 4 + component];
            if (joint >= joints) {
                diagnostics.invalid(Problem::InvalidJoint, "vertex " + std::to_string(vertex) + " of " + owner + " names joint " + std::to_string(joint) + " of a skin with " + std::to_string(joints) + " joints");
            }

            if (weight == 0.0F) {
                continue;
            }

            if (weight < 0.0F) {
                diagnostics.invalid(Problem::InvalidWeights, "vertex " + std::to_string(vertex) + " of " + owner + " has a negative weight");
            }

            if (weighedBy[joint] == weighed) {
                diagnostics.invalid(Problem::InvalidJoint, "vertex " + std::to_string(vertex) + " of " + owner + " names joint " + std::to_string(joint) + " twice with weights");
            }

            weighedBy[joint] = weighed;
            sum += weight;
            threshold += 2e-7;
        }
    }

    if (std::abs(static_cast<double>(sum) - 1.0) > threshold) {
        diagnostics.invalid(Problem::InvalidWeights, "the weights of vertex " + std::to_string(vertex) + " of " + owner + " add up to " + core::Json(sum).dump() + " and not to 1");
    }
}

} // namespace haylen::gltf
