#include "3d/graphics/Meshes3DService.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/DeviceCalls.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

void Meshes3DService::stop() {
    lifetime.end();
    merges.clear();
    meshes.clear();
}

const Mesh3D& Meshes3DService::get(HaylenHandle mesh) const {
    return change(mesh);
}

Mesh3D& Meshes3DService::change(HaylenHandle mesh) const {
    const std::shared_ptr<Mesh3D>* found = meshes.find(mesh);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The mesh {} of 3D was released or its owner ended.", mesh));
    }

    return **found;
}

HaylenHandle Meshes3DService::add(const Mesh3D& mesh, HaylenOwner owner) {
    return meshes.add(std::make_shared<Mesh3D>(mesh), core::Owners(engine->getKernel()).toLifetime(owner));
}

HaylenHandle Meshes3DService::create(HaylenOwner owner, const Meshes3DClient::Options& options) {
    Mesh3D::Options made{
        .dynamic = options.dynamic,
        .pickable = options.pickable,
        .motion = options.motion,
        .keepData = options.keepData,
        .shadowVolume = options.shadowVolume,
        .layout = core::ContractEnums::convert<Mesh3D::Layout>(options.layout, "layout of a mesh"),
        .keepContent = !options.discardContent,
        .label = options.label,
    };
    if (options.setsBounds) {
        made.bounds = options.bounds;
    }

    // clang-format off
    const Mesh3D mesh = graphics::DeviceCalls::run([&] {
        MeshData3D data;
        readAttributes(data, options.vertexCount, options.attributes);
        readIndices(data, options.indexType, options.indices);
        readSubmeshes(data, options);
        readMorphTargets(data, options);
        data.validate();
        if (options.generateNormals) {
            data.generateNormals(options.smoothingAngle);
        }

        if (options.generateTangents) {
            data.generateTangents();
        }

        data.recomputeBounds();
        return Mesh3D::create(engine->getGraphics(), data, made);
    });
    // clang-format on
    return add(mesh, owner);
}

void Meshes3DService::readAttributes(MeshData3D& data, std::uint32_t vertexCount, std::span<const HaylenGraphics3DMeshes3DAttribute> attributes) {
    for (const HaylenGraphics3DMeshes3DAttribute& attribute : attributes) {
        readAttribute(data, vertexCount, Meshes3DClient::Attribute::fromC(attribute));
    }
}

// Values without a gap between them read as they are, and others are drawn together first.
void Meshes3DService::readAttribute(MeshData3D& data, std::uint32_t vertexCount, const Meshes3DClient::Attribute& attribute) {
    const auto semantic = core::ContractEnums::convert<MeshData3D::Semantic>(attribute.semantic, "attribute of a mesh");
    const auto format = core::ContractEnums::convert<MeshData3D::Format>(attribute.format, "format of an attribute");
    const std::string_view name = core::EnumNames<MeshData3D::Semantic>::name(semantic);
    if (data.has(semantic)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The vertices of a mesh hold \"{}\" twice.", name));
    }

    const std::size_t size = MeshData3D::getValueSize(semantic, format);
    const std::size_t stride = attribute.stride == 0 ? size : attribute.stride;
    if (stride < size) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The values of \"{}\" of a mesh lie {} bytes apart and take {} bytes each.", name, stride, size));
    }

    // The numbers of the contract have 32 bits each, so their product fits 64 bits on every platform, while `std::size_t` has 32 on the web.
    const std::uint64_t reach = vertexCount == 0 ? 0 : attribute.offset + (std::uint64_t{vertexCount} - 1) * stride + size;
    if (reach > attribute.values.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The values of \"{}\" of {} vertices reach over {} bytes, and the memory holds {}.", name, vertexCount, reach, attribute.values.size()));
    }

    const std::span<const std::byte> values = attribute.values.subspan(vertexCount == 0 ? 0 : attribute.offset);
    const MeshData3D::VertexStream stream{.semantic = semantic, .offset = 0, .format = format};
    if (stride == size) {
        data.readVertices(values.first(vertexCount * size), size, std::span(&stream, 1));
        return;
    }

    std::vector<std::byte> tight(vertexCount * size);
    for (std::size_t vertex = 0; vertex < vertexCount; ++vertex) {
        std::ranges::copy(values.subspan(vertex * stride, size), tight.begin() + static_cast<std::ptrdiff_t>(vertex * size));
    }

    data.readVertices(tight, size, std::span(&stream, 1));
}

void Meshes3DService::readIndices(MeshData3D& data, gpu::IndexType indexType, std::span<const std::byte> indices) {
    const auto type = core::ContractEnums::convert<gpu::Device::IndexType>(indexType, "type of the indices");
    if (type != gpu::Device::IndexType::None) {
        data.readIndices(indices, type);
        return;
    }

    if (!indices.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The indices of a mesh need their type, \"uint16\" or \"uint32\".");
    }
}

void Meshes3DService::readSubmeshes(MeshData3D& data, const Meshes3DClient::Options& options) {
    if (!options.levelErrors.empty() && options.levelErrors.size() != options.screenSizes.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A mesh names the errors of {} levels and the screen sizes of {}. Give one of each for every level after the first one, or no errors.", options.levelErrors.size(), options.screenSizes.size()));
    }

    for (std::size_t level = 0; level < options.screenSizes.size(); ++level) {
        data.lods.push_back({.screenSize = options.screenSizes[level], .submeshes = {}, .error = options.levelErrors.empty() ? 0.0F : options.levelErrors[level]});
    }

    for (const HaylenGraphics3DMeshes3DSubmesh& given : options.submeshes) {
        const Meshes3DClient::Submesh submesh = Meshes3DClient::Submesh::fromC(given);
        if (submesh.level > data.lods.size()) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A range of a mesh belongs to the level {}, and the mesh names the screen sizes of {} levels after the first one.", submesh.level, data.lods.size()));
        }

        std::vector<MeshData3D::Submesh>& ranges = submesh.level == 0 ? data.submeshes : data.lods[submesh.level - 1].submeshes;
        ranges.push_back({.firstIndex = submesh.firstIndex, .indexCount = submesh.indexCount, .material = submesh.material});
    }
}

void Meshes3DService::readMorphTargets(MeshData3D& data, const Meshes3DClient::Options& options) {
    // clang-format off
    const auto read = [](std::span<const float> numbers, std::string_view name) {
        if (numbers.size() % 3 != 0) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The offsets of the morph target \"{}\" take three numbers for each vertex.", name));
        }

        std::vector<math::Vec3> offsets;
        offsets.reserve(numbers.size() / 3);
        for (std::size_t place = 0; place < numbers.size(); place += 3) {
            offsets.push_back({numbers[place], numbers[place + 1], numbers[place + 2]});
        }

        return offsets;
    };
    // clang-format on

    for (const HaylenGraphics3DMeshes3DMorphTarget& given : options.morphTargets) {
        const Meshes3DClient::MorphTarget target = Meshes3DClient::MorphTarget::fromC(given);
        data.morphTargets.push_back({.name = std::string(target.name), .positions = read(target.positions, target.name), .normals = read(target.normals, target.name), .tangents = read(target.tangents, target.name)});
    }
}

void Meshes3DService::updateVertices(HaylenHandle mesh, std::uint32_t firstVertex, std::uint32_t vertexCount, std::span<const HaylenGraphics3DMeshes3DAttribute> attributes) {
    Mesh3D& changed = change(mesh);
    // clang-format off
    graphics::DeviceCalls::run([&] {
        MeshData3D data;
        readAttributes(data, vertexCount, attributes);
        if (data.has(MeshData3D::Semantic::Joints) || data.has(MeshData3D::Semantic::Weights)) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, "The joints and the weights of a mesh stay as it was made. Make another mesh to change them.");
        }

        changed.updateVertices(engine->getGraphics(), data, firstVertex);
    });
    // clang-format on
}

void Meshes3DService::updateIndices(HaylenHandle mesh, std::uint32_t firstIndex, gpu::IndexType indexType, std::span<const std::byte> indices) {
    Mesh3D& changed = change(mesh);
    // clang-format off
    graphics::DeviceCalls::run([&] {
        MeshData3D data;
        readIndices(data, indexType, indices);
        changed.updateIndices(engine->getGraphics(), data.indices, firstIndex);
    });
    // clang-format on
}

void Meshes3DService::setDrawRange(HaylenHandle mesh, std::uint32_t firstIndex, std::uint32_t indexCount) {
    Mesh3D& changed = change(mesh);
    // clang-format off
    graphics::DeviceCalls::run([&] { changed.setDrawRange(Mesh3D::DrawRange{.firstIndex = firstIndex, .indexCount = indexCount}); });
    // clang-format on
}

void Meshes3DService::clearDrawRange(HaylenHandle mesh) {
    Mesh3D& changed = change(mesh);
    if (changed.getDrawRange()) {
        changed.setDrawRange(std::nullopt);
    }
}

void Meshes3DService::setBounds(HaylenHandle mesh, math::Box3D bounds) {
    Mesh3D& changed = change(mesh);
    // clang-format off
    graphics::DeviceCalls::run([&] { changed.setBounds(bounds); });
    // clang-format on
}

Meshes3DClient::Description Meshes3DService::describe(HaylenHandle mesh) {
    const Mesh3D& described = get(mesh);
    return {
        .vertexCount = described.getVertexCount(),
        .indexCount = described.getIndexCount(),
        .submeshes = static_cast<std::uint32_t>(described.getSubmeshes().size()),
        .levels = static_cast<std::uint32_t>(described.getLods().size() + 1),
        .morphTargets = described.getDeformation().morphTargetCount,
        .bounds = described.getBox(),
        .dynamic = described.isDynamic(),
        .skinned = described.isSkinned(),
    };
}

HaylenInstance Meshes3DService::getInstance(HaylenHandle mesh) {
    return {.type = engine->getTypes().get<Mesh3D>().getId(), .pointer = &change(mesh)};
}

HaylenHandle Meshes3DService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    if (instance.pointer == nullptr || instance.type != engine->getTypes().get<Mesh3D>().getId() || !static_cast<const Mesh3D*>(instance.pointer)->isValid()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no mesh of 3D. Hand over an object of the registered type \"Mesh3D\".");
    }

    return add(*static_cast<const Mesh3D*>(instance.pointer), owner);
}

void Meshes3DService::release(HaylenHandle mesh) {
    meshes.remove(mesh, std::format("The mesh {} of 3D", mesh));
}

void Meshes3DService::merge(std::span<const HaylenGraphics3DMeshes3DMergePart> parts, const Meshes3DClient::MergeOptions& options, HaylenOwner owner, HaylenCallback merged) {
    // clang-format off
    merges.begin(merged, core::Owners(engine->getKernel()), owner, [&](HaylenHandle waiting) {
        core::PendingCallbacks::require(merged, "Meshes3D.merge");
        beginMerge(waiting, parts, options, owner);
    });
    // clang-format on
}

// The worker holds the data of the parts and the options, so the callback stays with the frame thread.
void Meshes3DService::beginMerge(HaylenHandle waiting, std::span<const HaylenGraphics3DMeshes3DMergePart> parts, const Meshes3DClient::MergeOptions& options, HaylenOwner owner) {
    if (parts.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A merge needs one mesh or more.");
    }

    const std::shared_ptr<Merge> merge = readMerge(options);
    merge->contours = !engine->getGraphics().leavesOut(Features3D::kContours);
    merge->parts.reserve(parts.size());
    for (const HaylenGraphics3DMeshes3DMergePart& given : parts) {
        merge->parts.push_back(readPart(Meshes3DClient::MergePart::fromC(given), merge->parts.size()));
    }

    // clang-format off
    static_cast<void>(engine->getJobs().run([merge] {
        run(*merge);
        return merge;
    }, [this, waiting, owner, alive = lifetime.getLifetime()](const core::Result<std::shared_ptr<Merge>>& result) {
        if (!alive.isEnded()) {
            finish(waiting, owner, result);
        }
    }, {.owner = core::Owners(engine->getKernel()).toLifetime(owner)}));
    // clang-format on
}

Meshes3DService::MergePart Meshes3DService::readPart(const Meshes3DClient::MergePart& part, std::size_t place) const {
    MergePart read{.kept = get(part.mesh).getKeptData(), .transform = part.transform, .slots = {part.slots.begin(), part.slots.end()}};
    if (!read.kept) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The mesh {} of a merge keeps no vertices in memory. Make it, or load its model, with \"keepData\".", part.mesh));
    }

    if (read.kept->skinWeights) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The mesh {} of a merge has a skin of more than 4 joints for each vertex, which a merge cannot join.", part.mesh));
    }

    const std::array<float, 16>& values = part.transform.values;
    if (std::ranges::all_of(values, [](float value) { return value == 0.0F; })) {
        read.transform = math::Mat4::identity();
    } else if (!part.transform.isAffine() || !std::ranges::all_of(values, [](float value) { return std::isfinite(value); })) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The matrix of the part {} of a merge, counted from 1, must hold finite numbers with 0, 0, 0 and 1 in its last row.", place + 1));
    }

    return read;
}

std::shared_ptr<Meshes3DService::Merge> Meshes3DService::readMerge(const Meshes3DClient::MergeOptions& options) {
    // clang-format off
    const auto valueOr = [](float value, float usual) { return value == 0.0F ? usual : value; };
    // clang-format on
    auto merge = std::make_shared<Merge>();
    merge->label = options.label;
    merge->made = {
        .pickable = options.pickable,
        .keepData = options.keepData,
        .shadowVolume = options.shadowVolume,
        .layout = core::ContractEnums::convert<Mesh3D::Layout>(options.layout, "layout of a mesh"),
        .keepContent = !options.discardContent,
    };
    if (options.weld) {
        const MeshTools3D::WeldOptions usual;
        merge->weld = {.tolerance = valueOr(options.weldTolerance, usual.tolerance), .attributeTolerance = valueOr(options.attributeTolerance, usual.attributeTolerance)};
    }

    if (options.ratio != 0.0F) {
        merge->simplify = {.ratio = options.ratio, .maxError = valueOr(options.maxError, MeshTools3D::SimplifyOptions{}.maxError), .absoluteError = options.absoluteError, .lockBorder = options.lockBorder};
    }

    if (options.levels != 0) {
        const MeshTools3D::LodOptions usual;
        const auto levels = static_cast<int>(std::min<std::uint32_t>(options.levels, std::numeric_limits<int>::max()));
        merge->levels = {.levels = levels, .ratio = valueOr(options.levelRatio, usual.ratio), .maxError = valueOr(options.levelMaxError, usual.maxError), .screenSize = valueOr(options.screenSize, usual.screenSize), .lockBorder = options.lockBorder};
    }

    return merge;
}

void Meshes3DService::run(Merge& merge) {
    std::vector<MeshTools3D::PlacedMesh> placed;
    placed.reserve(merge.parts.size());
    for (const MergePart& part : merge.parts) {
        placed.push_back({.mesh = &part.kept->data, .transform = part.transform, .slots = part.slots});
    }

    merge.data = MeshTools3D::merge(placed);
    if (merge.weld) {
        merge.data = MeshTools3D::weld(merge.data, *merge.weld);
    }

    if (merge.simplify) {
        MeshTools3D::Simplified simplified = MeshTools3D::simplify(merge.data, *merge.simplify);
        merge.data = std::move(simplified.mesh);
        merge.error = simplified.error;
    }

    if (merge.data.getIndexCount() == 0) {
        throw std::invalid_argument("The merged mesh keeps no triangle, so nothing of it draws. Weld with a smaller tolerance, or simplify with a larger ratio or a smaller error.");
    }

    if (merge.levels) {
        merge.data = MeshTools3D::generateLods(merge.data, *merge.levels);
    }

    merge.data.recomputeBounds();
    if (merge.contours) {
        merge.contourNormals = merge.data.makeContourNormals();
    }
}

void Meshes3DService::finish(HaylenHandle callback, HaylenOwner owner, const core::Result<std::shared_ptr<Merge>>& result) {
    if (!merges.isWaiting(callback)) {
        return;
    }

    std::string failure;
    Meshes3DClient::Merged merged{.outcome = Meshes3DClient::Outcome::Failed};
    if (result.isOk()) {
        Merge& merge = *result.getValue();
        merge.made.label = merge.label;
        merge.made.contourNormals = &merge.contourNormals;
        try {
            merged.mesh = add(Mesh3D::create(engine->getGraphics(), merge.data, merge.made), owner);
            merged.outcome = Meshes3DClient::Outcome::Completed;
            merged.reachedError = merge.error;
        } catch (const std::exception& refusal) {
            failure = core::ExceptionText::describe(refusal);
        }
    } else {
        failure = result.getFailure().message;
    }

    merged.message = failure;
    merges.answer(callback, merged);
}

} // namespace haylen::graphics3d
