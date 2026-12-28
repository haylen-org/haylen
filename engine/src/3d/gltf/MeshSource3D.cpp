#include "3d/gltf/MeshSource3D.hpp"

#include <algorithm>
#include <iterator>
#include <map>
#include <string>
#include <utility>

#include "3d/gltf/DataValidator3D.hpp"
#include "3d/gltf/Diagnostics3D.hpp"
#include "3d/gltf/DracoDecoder3D.hpp"
#include "3d/gltf/MeshoptDecoder3D.hpp"
#include "3d/gltf/ValueMeter3D.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::gltf {

MeshSource3D::MeshSource3D(const GltfDocument3D& document, std::span<const std::size_t> meshes, std::vector<File> bufferFiles, const GltfLimits3D& value) : file(extract(document, meshes)), files(std::move(bufferFiles)), limits(value) {}

// A mesh stays in the file only when every node that draws it draws it as a level that can wait, so the levels of a node that cannot take theirs with them.
MeshSource3D::Finer MeshSource3D::findFiner(const GltfDocument3D& document) {
    const std::vector<Levels> levels = listLevels(document);
    if (levels.empty()) {
        return {};
    }

    const std::vector<std::optional<std::size_t>> kinds = listKinds(document, levels);
    std::vector<bool> needed = findDrawnAlone(document, levels);
    for (const Levels& entry : levels) {
        needed[entry.meshes.back()] = true;
        const std::optional<std::size_t> kind = kinds[entry.meshes.front()];
        if (!kind || std::ranges::any_of(entry.meshes, [&kinds, kind](std::size_t mesh) { return kinds[mesh] != kind; })) {
            needed[entry.meshes.front()] = true;
        }
    }

    // The levels that name each mesh as one that can wait, which load with it once something needs it.
    std::vector<std::vector<std::size_t>> naming(document.meshes.size());
    for (std::size_t entry = 0; entry < levels.size(); ++entry) {
        for (const std::size_t mesh : std::span(levels[entry].meshes).first(levels[entry].meshes.size() - 1)) {
            naming[mesh].push_back(entry);
        }
    }

    std::vector<std::size_t> waiting;
    for (std::size_t mesh = 0; mesh < needed.size(); ++mesh) {
        if (needed[mesh]) {
            waiting.push_back(mesh);
        }
    }

    std::vector<bool> loads(levels.size(), false);
    while (!waiting.empty()) {
        const std::size_t mesh = waiting.back();
        waiting.pop_back();
        for (const std::size_t entry : naming[mesh]) {
            if (loads[entry]) {
                continue;
            }

            loads[entry] = true;
            for (const std::size_t level : levels[entry].meshes) {
                if (!needed[level]) {
                    needed[level] = true;
                    waiting.push_back(level);
                }
            }
        }
    }

    Finer finer;
    std::vector<bool> taken(document.meshes.size(), false);
    for (std::size_t place = 0; place < levels.size(); ++place) {
        const Levels& entry = levels[place];
        if (loads[place]) {
            continue;
        }

        for (const std::size_t mesh : entry.meshes) {
            if (!taken[mesh]) {
                taken[mesh] = true;
                finer.levels.push_back(mesh);
                if (mesh != entry.meshes.back()) {
                    finer.meshes.push_back(mesh);
                }
            }
        }
    }

    return finer;
}

void MeshSource3D::release(GltfDocument3D& document) {
    const std::vector<bool> kept = findKept(document);
    // clang-format off
    const auto drop = [&document, &kept](std::size_t accessor) {
        if (!kept[accessor]) {
            document.accessors[accessor].bufferView.reset();
            document.accessors[accessor].sparse.reset();
            document.accessors[accessor].byteOffset = 0;
        }
    };
    const auto dropAll = [&drop](const std::vector<GltfMesh3D::Attribute>& attributes) {
        std::ranges::for_each(attributes, drop, &GltfMesh3D::Attribute::accessor);
    };
    // clang-format on
    for (GltfMesh3D& mesh : document.meshes) {
        for (GltfMesh3D::Primitive& primitive : mesh.primitives) {
            if (!staysInFile(mesh, primitive)) {
                continue;
            }

            dropAll(primitive.attributes);
            std::ranges::for_each(primitive.targets, dropAll);
            primitive.draco.reset();
            if (primitive.indices) {
                drop(*primitive.indices);
            }
        }
    }
}

bool MeshSource3D::staysInFile(const GltfMesh3D& mesh, const GltfMesh3D::Primitive& primitive) noexcept {
    return mesh.source || (primitive.octree && primitive.octree->source);
}

std::vector<bool> MeshSource3D::findKept(const GltfDocument3D& document) {
    std::vector<bool> kept(document.accessors.size(), false);
    // clang-format off
    const auto keep = [&kept](const std::vector<GltfMesh3D::Attribute>& attributes) {
        std::ranges::for_each(attributes, [&kept](const GltfMesh3D::Attribute& attribute) { kept[attribute.accessor] = true; });
    };
    // clang-format on
    for (const GltfMesh3D& mesh : document.meshes) {
        for (const GltfMesh3D::Primitive& primitive : mesh.primitives) {
            if (staysInFile(mesh, primitive)) {
                continue;
            }

            keep(primitive.attributes);
            std::ranges::for_each(primitive.targets, keep);
            if (primitive.indices) {
                kept[*primitive.indices] = true;
            }
        }
    }

    for (const GltfNode3D& node : document.nodes) {
        keep(node.instanceAttributes);
        if (!node.lightProbes) {
            continue;
        }

        kept[node.lightProbes->harmonics] = true;
        if (node.lightProbes->weights) {
            kept[*node.lightProbes->weights] = true;
        }
    }

    for (const GltfSkin3D& skin : document.skins) {
        if (skin.inverseBindMatrices) {
            kept[*skin.inverseBindMatrices] = true;
        }
    }

    for (const GltfAnimation3D& animation : document.animations) {
        for (const GltfAnimation3D::Sampler& sampler : animation.samplers) {
            kept[sampler.input] = true;
            kept[sampler.output] = true;
        }
    }

    return kept;
}

std::vector<MeshSource3D::Levels> MeshSource3D::listLevels(const GltfDocument3D& document) {
    std::vector<Levels> levels;
    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        const GltfNode3D& source = document.nodes[node];
        const bool drawn = source.mesh && std::ranges::all_of(source.lods, [&document](std::size_t level) { return document.nodes[level].mesh.has_value(); });
        if (source.lodCoverages.empty() || source.lods.empty() || !drawn) {
            continue;
        }

        Levels entry{.node = node, .meshes = {*source.mesh}};
        for (const std::size_t level : source.lods) {
            entry.meshes.push_back(*document.nodes[level].mesh);
        }

        levels.push_back(std::move(entry));
    }

    return levels;
}

std::vector<bool> MeshSource3D::findLevelMeshes(const GltfDocument3D& document) {
    const std::vector<Levels> levels = listLevels(document);
    const std::vector<bool> alone = findDrawnAlone(document, levels);
    std::vector<bool> brought(document.meshes.size(), false);
    for (const Levels& entry : levels) {
        for (const std::size_t mesh : entry.meshes) {
            brought[mesh] = !alone[mesh];
        }
    }

    return brought;
}

// The meshes that a node draws as they are. The node of a lower level only names its mesh, unless a scene or another node places it too.
std::vector<bool> MeshSource3D::findDrawnAlone(const GltfDocument3D& document, std::span<const Levels> levels) {
    std::vector<bool> placed(document.nodes.size(), true);
    for (const GltfNode3D& node : document.nodes) {
        for (const std::size_t level : node.lods) {
            placed[level] = document.nodes[level].parent.has_value();
        }
    }

    for (const GltfScene3D& scene : document.scenes) {
        for (const std::size_t node : scene.nodes) {
            placed[node] = true;
        }
    }

    for (const Levels& entry : levels) {
        placed[entry.node] = false;
    }

    std::vector<bool> drawn(document.meshes.size(), false);
    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        if (placed[node] && document.nodes[node].mesh) {
            drawn[*document.nodes[node].mesh] = true;
        }
    }

    return drawn;
}

// The levels of a node come and go under one mesh, whose vertices keep their attributes, so the programs that draw it stay the same.
std::vector<std::optional<std::size_t>> MeshSource3D::listKinds(const GltfDocument3D& document, std::span<const Levels> levels) {
    std::vector<std::optional<std::size_t>> kinds(document.meshes.size());
    std::vector<bool> read(document.meshes.size(), false);
    std::map<Names, std::size_t> numbers;
    for (const Levels& entry : levels) {
        for (const std::size_t mesh : entry.meshes) {
            if (read[mesh]) {
                continue;
            }

            read[mesh] = true;
            if (std::optional<Names> names = findNames(document, document.meshes[mesh])) {
                kinds[mesh] = numbers.try_emplace(std::move(*names), numbers.size()).first->second;
            }
        }
    }

    return kinds;
}

std::optional<MeshSource3D::Names> MeshSource3D::findNames(const GltfDocument3D& document, const GltfMesh3D& mesh) {
    if (mesh.manifold) {
        return std::nullopt;
    }

    // clang-format off
    const auto sameNames = [](const std::vector<GltfMesh3D::Attribute>& left, const std::vector<GltfMesh3D::Attribute>& right) {
        return std::ranges::equal(left, right, {}, &GltfMesh3D::Attribute::name, &GltfMesh3D::Attribute::name);
    };
    // clang-format on
    const GltfMesh3D::Primitive& first = mesh.primitives.front();
    for (const GltfMesh3D::Primitive& primitive : mesh.primitives) {
        const bool triangles = primitive.mode == GltfMesh3D::Primitive::Mode::Triangles || primitive.mode == GltfMesh3D::Primitive::Mode::TriangleStrip || primitive.mode == GltfMesh3D::Primitive::Mode::TriangleFan;
        const bool alike = sameNames(primitive.attributes, first.attributes) && std::ranges::equal(primitive.targets, first.targets, sameNames);
        if (!triangles || !alike || primitive.gaussianSplatting || !isInFile(document, primitive)) {
            return std::nullopt;
        }
    }

    Names names;
    // clang-format off
    const auto add = [&names](const std::vector<GltfMesh3D::Attribute>& attributes) {
        std::vector<std::string>& held = names.emplace_back();
        std::ranges::transform(attributes, std::back_inserter(held), &GltfMesh3D::Attribute::name);
    };
    // clang-format on
    add(first.attributes);
    std::ranges::for_each(first.targets, add);
    return names;
}

bool MeshSource3D::isInFile(const GltfDocument3D& document, const GltfMesh3D::Primitive& primitive) {
    // clang-format off
    const auto isStored = [&document](std::size_t accessor) {
        const GltfAccessor3D& entry = document.accessors[accessor];
        const bool sparse = !entry.sparse || (isInFile(document, entry.sparse->indicesBufferView) && isInFile(document, entry.sparse->valuesBufferView));
        return sparse && (!entry.bufferView || isInFile(document, *entry.bufferView));
    };
    const auto areStored = [&isStored](const std::vector<GltfMesh3D::Attribute>& attributes) {
        return std::ranges::all_of(attributes, isStored, &GltfMesh3D::Attribute::accessor);
    };
    // clang-format on
    const bool indices = !primitive.indices || isStored(*primitive.indices);
    const bool draco = !primitive.draco || isInFile(document, primitive.draco->bufferView);
    return indices && draco && areStored(primitive.attributes) && std::ranges::all_of(primitive.targets, areStored);
}

bool MeshSource3D::isInFile(const GltfDocument3D& document, std::size_t bufferView) {
    const GltfBufferView3D& view = document.bufferViews[bufferView];
    const GltfBuffer3D::Storage storage = document.buffers[view.compression ? view.compression->buffer : view.buffer].storage;
    return storage == GltfBuffer3D::Storage::Glb || storage == GltfBuffer3D::Storage::File;
}

GltfDocument3D MeshSource3D::extract(const GltfDocument3D& document, std::span<const std::size_t> meshes) {
    GltfDocument3D into;
    into.file = document.file;
    into.meshes.resize(document.meshes.size());
    for (const GltfBuffer3D& buffer : document.buffers) {
        GltfBuffer3D& empty = into.buffers.emplace_back();
        empty.storage = buffer.storage;
        empty.path = buffer.path;
        empty.byteLength = buffer.byteLength;
    }

    std::vector<std::optional<std::size_t>> accessors(document.accessors.size());
    std::vector<std::optional<std::size_t>> views(document.bufferViews.size());
    // clang-format off
    const auto take = [&document, &accessors, &views, &into](std::vector<GltfMesh3D::Attribute>& attributes) {
        for (GltfMesh3D::Attribute& attribute : attributes) {
            takeAccessor(document, attribute.accessor, accessors, views, into);
        }
    };
    // clang-format on
    for (const std::size_t mesh : meshes) {
        into.meshes[mesh] = document.meshes[mesh];
        into.meshes[mesh].source.reset();
        for (GltfMesh3D::Primitive& primitive : into.meshes[mesh].primitives) {
            take(primitive.attributes);
            std::ranges::for_each(primitive.targets, take);
            if (primitive.indices) {
                takeAccessor(document, *primitive.indices, accessors, views, into);
            }

            if (primitive.draco) {
                takeView(document, primitive.draco->bufferView, views, into);
            }
        }
    }

    return into;
}

void MeshSource3D::takeAccessor(const GltfDocument3D& document, std::size_t& accessor, std::vector<std::optional<std::size_t>>& accessors, std::vector<std::optional<std::size_t>>& views, GltfDocument3D& into) {
    std::optional<std::size_t>& taken = accessors[accessor];
    if (!taken) {
        GltfAccessor3D copy = document.accessors[accessor];
        if (copy.bufferView) {
            takeView(document, *copy.bufferView, views, into);
        }

        if (copy.sparse) {
            takeView(document, copy.sparse->indicesBufferView, views, into);
            takeView(document, copy.sparse->valuesBufferView, views, into);
        }

        taken = into.accessors.size();
        into.accessors.push_back(std::move(copy));
    }

    accessor = *taken;
}

void MeshSource3D::takeView(const GltfDocument3D& document, std::size_t& view, std::vector<std::optional<std::size_t>>& views, GltfDocument3D& into) {
    std::optional<std::size_t>& taken = views[view];
    if (!taken) {
        taken = into.bufferViews.size();
        into.bufferViews.push_back(document.bufferViews[view]);
    }

    view = *taken;
}

GltfDocument3D MeshSource3D::read(std::span<const std::size_t> meshes) const {
    GltfDocument3D document = extract(file, meshes);
    const std::vector<std::vector<BufferTrimmer3D::Range>> ranges = BufferTrimmer3D::trim(document);
    for (std::size_t buffer = 0; buffer < document.buffers.size(); ++buffer) {
        readRanges(files[buffer], ranges[buffer], document.buffers[buffer]);
    }

    return document;
}

void MeshSource3D::readRanges(const File& file, std::span<const BufferTrimmer3D::Range> ranges, GltfBuffer3D& buffer) {
    buffer.data.resize(static_cast<std::size_t>(buffer.byteLength));
    for (const BufferTrimmer3D::Range& range : ranges) {
        file.reader->readOrWait(file.offset + range.source, std::span(buffer.data).subspan(static_cast<std::size_t>(range.target), static_cast<std::size_t>(range.length)));
    }
}

void MeshSource3D::finish(GltfDocument3D& document) const {
    const Diagnostics3D diagnostics(document.file);
    ValueMeter3D meter(limits, diagnostics);
    MeshoptDecoder3D::decode(document, meter, diagnostics);
    const std::vector<double> compressionSteps = DracoDecoder3D::decode(document, limits, meter, diagnostics);
    DataValidator3D::validate(document, limits, meter, diagnostics, compressionSteps);
}

bool MeshSource3D::isWaiting(std::uint64_t offset) const noexcept {
    return std::ranges::any_of(files, [offset](const File& entry) { return entry.reader && offset < entry.reader->getSize() && entry.reader->isWaiting(offset); });
}

} // namespace haylen::gltf
