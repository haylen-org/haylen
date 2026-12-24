#include "3d/gltf/DataValidator.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <set>

#include "3d/gltf/AccessorView.hpp"
#include "3d/gltf/FormatNames.hpp"
#include "haylen/3d/gltf/AccessorReader.hpp"
#include "haylen/3d/gltf/AnimationPointer.hpp"

namespace haylen::gltf {

using Problem = ReadError::Problem;

DataValidator::DataValidator(const Document& target, const Diagnostics& documentDiagnostics, std::span<const double> steps, Reader::Empty value) : document(target), diagnostics(documentDiagnostics), checks(target.accessors.size()), compressionSteps(steps), empty(value) {}

void DataValidator::validate(const Document& document, const Diagnostics& diagnostics, std::span<const double> compressionSteps, Reader::Empty empty) {
    DataValidator validator(document, diagnostics, compressionSteps, empty);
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

void DataValidator::validateFilled(const Document& document, const Diagnostics& diagnostics, std::span<const std::size_t> accessors) {
    const std::vector<double> steps(document.accessors.size(), 0.0);
    DataValidator validator(document, diagnostics, steps, Reader::Empty::Awaited);
    validator.collect();
    for (const std::size_t accessor : accessors) {
        validator.validateSparse(accessor);
        validator.validateAccessor(accessor);
    }

    validator.validateSkinning();
    validator.validateManifolds();
}

void DataValidator::collect() {
    for (std::size_t meshIndex = 0; meshIndex < document.meshes.size(); ++meshIndex) {
        const Mesh& mesh = document.meshes[meshIndex];
        if (mesh.source) {
            std::ranges::for_each(mesh.primitives, [this](const Mesh::Primitive& primitive) { describe(primitive); });
            continue;
        }

        for (std::size_t index = 0; index < mesh.primitives.size(); ++index) {
            const Mesh::Primitive& primitive = mesh.primitives[index];
            if (primitive.octree && primitive.octree->source) {
                describe(primitive);
                continue;
            }

            const std::string owner = Diagnostics::item("primitive", index, Diagnostics::item("mesh", meshIndex));
            const std::uint64_t vertices = document.accessors[primitive.attributes.front().accessor].count;
            const bool compressed = primitive.gaussianSplatting && primitive.gaussianSplatting->spzBufferView;
            for (const Mesh::Attribute& attribute : primitive.attributes) {
                const Accessor& accessor = document.accessors[attribute.accessor];
                checks[attribute.accessor].described |= compressed && !accessor.bufferView && !accessor.sparse;
            }

            // The integers of quantized normals and tangents round every component, so only floats follow the rules of a unit vector and of a handedness.
            const std::optional<std::size_t> normals = primitive.findAttribute("NORMAL");
            if (normals && FormatNames::isFloating(document.accessors[*normals].componentType)) {
                checks[*normals].normals = "the normals of " + owner;
            }

            const std::optional<std::size_t> tangents = primitive.findAttribute("TANGENT");
            if (tangents && FormatNames::isFloating(document.accessors[*tangents].componentType)) {
                checks[*tangents].tangents = "the tangents of " + owner;
            }

            const std::optional<std::size_t> colors = primitive.findAttribute("COLOR_0");
            if (colors && FormatNames::isFloating(document.accessors[*colors].componentType)) {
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
                    indices.indices = "the vertices of the manifold of " + Diagnostics::item("mesh", meshIndex);
                }
            }
        }
    }

    for (std::size_t index = 0; index < document.nodes.size(); ++index) {
        if (const std::optional<std::size_t> rotations = document.nodes[index].findInstanceAttribute("ROTATION")) {
            checks[*rotations].rotations = "the rotations of the copies of " + Diagnostics::item("node", index);
        }
    }

    for (std::size_t index = 0; index < document.skins.size(); ++index) {
        const Skin& skin = document.skins[index];
        if (skin.inverseBindMatrices) {
            Checks& matrices = checks[*skin.inverseBindMatrices];
            matrices.inverseBindMatrices = "the inverse bind matrices of " + Diagnostics::item("skin", index);
            matrices.joints = std::max<std::uint64_t>(matrices.joints, skin.joints.size());
        }
    }

    for (std::size_t index = 0; index < document.animations.size(); ++index) {
        const Animation& animation = document.animations[index];
        const std::string owner = Diagnostics::item("animation", index);
        for (std::size_t sampler = 0; sampler < animation.samplers.size(); ++sampler) {
            checks[animation.samplers[sampler].input].times = "the times of " + Diagnostics::item("sampler", sampler, owner);
        }

        for (const Animation::Channel& channel : animation.channels) {
            const std::optional<AnimationPointer> pointer = channel.path == Animation::Path::Pointer ? AnimationPointer::parse(channel.pointer) : std::nullopt;
            const bool pointedRotation = pointer && pointer->object == AnimationPointer::Object::Node && pointer->property == AnimationPointer::Property::Rotation;
            if ((channel.node && channel.path == Animation::Path::Rotation) || pointedRotation) {
                const Animation::Sampler& sampler = animation.samplers[channel.sampler];
                Checks& rotations = checks[sampler.output];
                rotations.rotations = "the rotations of " + Diagnostics::item("sampler", channel.sampler, owner);
                rotations.cubicSpline = sampler.interpolation == animation::Interpolation::CubicSpline;
            }
        }
    }
}

// The accessors of a primitive whose bytes stay in the file tell what the file holds, and `MeshSource` checks the data of meshes once it reads them.
void DataValidator::describe(const Mesh::Primitive& primitive) {
    // clang-format off
    const auto mark = [this](std::size_t accessor) {
        const Accessor& entry = document.accessors[accessor];
        checks[accessor].described |= !entry.bufferView && !entry.sparse;
    };
    const auto markAll = [&mark](const std::vector<Mesh::Attribute>& attributes) {
        std::ranges::for_each(attributes, mark, &Mesh::Attribute::accessor);
    };
    // clang-format on
    markAll(primitive.attributes);
    std::ranges::for_each(primitive.targets, markAll);
    if (primitive.indices) {
        mark(*primitive.indices);
    }
}

void DataValidator::validateSparse(std::size_t accessor) const {
    const Accessor& found = document.accessors[accessor];
    if (!found.sparse) {
        return;
    }

    const AccessorView view(document, accessor);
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

void DataValidator::fail(Problem problem, std::size_t accessor, std::uint64_t element, const std::string& use, std::string_view rule) const {
    const std::string subject = "element " + std::to_string(element) + " of accessor " + std::to_string(accessor) + (use.empty() ? "" : ", " + use + ",");
    diagnostics.invalid(problem, subject + " " + std::string(rule));
}

// A view of the codecs of meshoptimizer names its stream, and what Draco decoded and the readers of extensions unpacked lies in buffers of the reader.
bool DataValidator::isCompressed(const Accessor& accessor) const noexcept {
    if (!accessor.bufferView) {
        return false;
    }

    const BufferView& view = document.bufferViews[*accessor.bufferView];
    const Buffer::Storage storage = document.buffers[view.buffer].storage;
    return view.compression || storage == Buffer::Storage::Decoded || storage == Buffer::Storage::Extension;
}

void DataValidator::validateAccessor(std::size_t accessor) const {
    const Accessor& found = document.accessors[accessor];
    const Checks& check = checks[accessor];
    if (check.described || isAwaited(accessor)) {
        return;
    }

    const bool floats = FormatNames::isFloating(found.componentType);
    const bool bounded = !isCompressed(found) && (!found.min.empty() || !found.max.empty());
    const bool needed = floats || bounded || !check.indices.empty() || !check.times.empty() || !check.rotations.empty() || !check.inverseBindMatrices.empty();
    if (!needed) {
        return;
    }

    const std::size_t components = found.getComponentCount();
    std::array<double, AccessorView::kMaxComponents> lowest{};
    std::array<double, AccessorView::kMaxComponents> highest{};
    lowest.fill(std::numeric_limits<double>::infinity());
    highest.fill(-std::numeric_limits<double>::infinity());
    const double restart = FormatNames::getHighest(found.componentType);
    double previousTime = 0.0;

    // clang-format off
    const auto visit = [&](std::uint64_t element, const std::array<double, AccessorView::kMaxComponents>& values) {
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
            if (std::abs(length - 1.0) > FormatNames::kUnitLengthThresholdVec3 + compressionSteps[accessor]) {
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
                const double value = static_cast<float>(AccessorView::normalize(found.componentType, values[component]));
                squared += value * value;
            }

            if (std::abs(std::sqrt(squared) - 1.0) > FormatNames::kUnitLengthThresholdVec4) {
                fail(Problem::NotUnit, accessor, element, check.rotations, "is not a unit quaternion");
            }
        }

        if (!check.inverseBindMatrices.empty() && element < check.joints && (values[3] != 0.0 || values[7] != 0.0 || values[11] != 0.0 || values[15] != 1.0)) {
            fail(Problem::InvalidInverseBindMatrix, accessor, element, check.inverseBindMatrices, "has a last row other than 0, 0, 0, 1");
        }
    };
    // clang-format on

    const AccessorView view(document, accessor);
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

bool DataValidator::isAwaited(std::size_t accessor) const noexcept {
    const Accessor& found = document.accessors[accessor];
    return empty == Reader::Empty::Awaited && !found.bufferView && !found.sparse;
}

bool DataValidator::isManifoldAwaited(const Mesh& mesh) const noexcept {
    // clang-format off
    const auto awaits = [this](const Mesh::Primitive& primitive) {
        return (primitive.indices && isAwaited(*primitive.indices)) || std::ranges::any_of(primitive.attributes, [this](const Mesh::Attribute& attribute) { return isAwaited(attribute.accessor); });
    };
    // clang-format on
    const Mesh::Manifold& manifold = *mesh.manifold;
    const bool merges = manifold.mergeIndices && (isAwaited(*manifold.mergeIndices) || isAwaited(*manifold.mergeValues));
    return merges || awaits(manifold.primitive) || std::ranges::any_of(mesh.primitives, awaits);
}

void DataValidator::validateManifolds() const {
    for (std::size_t mesh = 0; mesh < document.meshes.size(); ++mesh) {
        if (document.meshes[mesh].manifold && !isManifoldAwaited(document.meshes[mesh])) {
            validateManifold(mesh);
        }
    }
}

// Every edge of a triangle of a manifold, from one vertex to the next, meets exactly one edge of another triangle that runs the other way, so the triangles close a solid.
void DataValidator::validateManifold(std::size_t mesh) const {
    const Mesh::Manifold& manifold = *document.meshes[mesh].manifold;
    const std::string owner = "the manifold of " + Diagnostics::item("mesh", mesh);
    const std::vector<std::uint64_t> indices = readIntegers(*manifold.primitive.indices);
    std::vector<std::uint64_t> edges;
    edges.reserve(indices.size() / 3 * 3);
    for (std::size_t corner = 0; corner + 2 < indices.size(); corner += 3) {
        for (std::size_t side = 0; side < 3; ++side) {
            edges.push_back(indices[corner + side] << 32U | indices[corner + (side + 1) % 3]);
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
void DataValidator::validateMerges(std::size_t mesh, const std::vector<std::uint64_t>& indices) const {
    const Mesh& found = document.meshes[mesh];
    const std::string owner = "the merges of the manifold of " + Diagnostics::item("mesh", mesh);
    std::vector<std::uint64_t> merged;
    for (const Mesh::Primitive& primitive : found.primitives) {
        const std::vector<std::uint64_t> part = readIntegers(*primitive.indices);
        merged.insert(merged.end(), part.begin(), part.end());
    }

    const std::vector<double> positions = AccessorReader::readDoubles(document, *found.manifold->primitive.findAttribute("POSITION"));
    const std::vector<std::uint64_t> places = readIntegers(*found.manifold->mergeIndices);
    const std::vector<std::uint64_t> vertices = readIntegers(*found.manifold->mergeValues);
    for (std::size_t merge = 0; merge < places.size(); ++merge) {
        const std::uint64_t place = places[merge];
        if (place >= merged.size() || (merge > 0 && place <= places[merge - 1])) {
            diagnostics.invalid(Problem::InvalidValue, owner + " name place " + std::to_string(place) + " of the " + std::to_string(merged.size()) + " indices of its primitives, which lies past their end or not after the place before it");
        }

        std::uint64_t& replaced = merged[static_cast<std::size_t>(place)];
        const auto from = positions.begin() + static_cast<std::ptrdiff_t>(replaced * 3);
        const auto to = positions.begin() + static_cast<std::ptrdiff_t>(vertices[merge] * 3);
        if (!std::equal(from, from + 3, to)) {
            diagnostics.invalid(Problem::InvalidValue, owner + " join vertex " + std::to_string(replaced) + " to vertex " + std::to_string(vertices[merge]) + " at another position");
        }

        replaced = vertices[merge];
    }

    if (merged != indices) {
        diagnostics.invalid(Problem::InvalidValue, owner + " turn the indices of its primitives into others than its own");
    }
}

std::vector<std::uint64_t> DataValidator::readIntegers(std::size_t accessor) const {
    std::vector<std::uint64_t> values;
    const AccessorView view(document, accessor);
    values.reserve(static_cast<std::size_t>(view.getCount()));
    // clang-format off
    view.forEach([&values](std::uint64_t, const std::array<double, AccessorView::kMaxComponents>& element) {
        values.push_back(static_cast<std::uint64_t>(element[0]));
    });
    // clang-format on
    return values;
}

void DataValidator::validateSkinning() const {
    // The joints of a mesh name joints of every skin that bends it, so the skin with the fewest joints bounds them.
    std::vector<std::optional<std::uint64_t>> joints(document.meshes.size());
    for (const Node& node : document.nodes) {
        if (node.mesh && node.skin) {
            const std::uint64_t count = document.skins[*node.skin].joints.size();
            joints[*node.mesh] = std::min(joints[*node.mesh].value_or(count), count);
        }
    }

    for (std::size_t meshIndex = 0; meshIndex < document.meshes.size(); ++meshIndex) {
        if (!joints[meshIndex] || document.meshes[meshIndex].source) {
            continue;
        }

        const Mesh& mesh = document.meshes[meshIndex];
        for (std::size_t index = 0; index < mesh.primitives.size(); ++index) {
            validateInfluences(mesh.primitives[index], *joints[meshIndex], Diagnostics::item("primitive", index, Diagnostics::item("mesh", meshIndex)));
        }
    }
}

void DataValidator::validateInfluences(const Mesh::Primitive& primitive, std::uint64_t joints, const std::string& owner) const {
    std::vector<std::vector<std::uint32_t>> jointSets;
    std::vector<std::vector<float>> weightSets;

    // The largest sum of what the compression of a mesh moves the weights of one vertex by.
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

        jointSets.push_back(AccessorReader::readUnsigned(document, *jointAccessor));
        weightSets.push_back(AccessorReader::readFloats(document, *weightAccessor));
        tolerance += compressionSteps[*weightAccessor] * 4.0;
    }

    if (jointSets.empty()) {
        return;
    }

    const std::size_t vertices = jointSets.front().size() / 4;
    std::vector<std::uint32_t> seen;
    for (std::size_t vertex = 0; vertex < vertices; ++vertex) {
        float sum = 0.0F;
        double threshold = tolerance;
        seen.clear();
        for (std::size_t component = 0; component < 4; ++component) {
            for (std::size_t set = 0; set < jointSets.size(); ++set) {
                const std::uint32_t joint = jointSets[set][vertex * 4 + component];
                const float weight = weightSets[set][vertex * 4 + component];
                if (joint >= joints) {
                    diagnostics.invalid(Problem::InvalidJoint, "vertex " + std::to_string(vertex) + " of " + owner + " names joint " + std::to_string(joint) + " of a skin with " + std::to_string(joints) + " joints");
                }

                if (weight == 0.0F) {
                    continue;
                }

                if (weight < 0.0F) {
                    diagnostics.invalid(Problem::InvalidWeights, "vertex " + std::to_string(vertex) + " of " + owner + " has a negative weight");
                }

                if (std::ranges::find(seen, joint) != seen.end()) {
                    diagnostics.invalid(Problem::InvalidJoint, "vertex " + std::to_string(vertex) + " of " + owner + " names joint " + std::to_string(joint) + " twice with weights");
                }

                seen.push_back(joint);
                sum += weight;
                threshold += 2e-7;
            }
        }

        if (std::abs(static_cast<double>(sum) - 1.0) > threshold) {
            diagnostics.invalid(Problem::InvalidWeights, "the weights of vertex " + std::to_string(vertex) + " of " + owner + " add up to " + core::Json(sum).dump() + " and not to 1");
        }
    }
}

} // namespace haylen::gltf
