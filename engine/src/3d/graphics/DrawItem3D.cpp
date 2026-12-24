#include "3d/graphics/DrawItem3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>

#include "3d/graphics/ClipCap3D.hpp"
#include "3d/graphics/ClipOwners3D.hpp"
#include "3d/graphics/ShadowPlanner3D.hpp"
#include "3d/graphics/SurfaceBits3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/ClipGroup3D.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics3d {

DrawItem3D::Queue DrawItem3D::getQueue(const Material3D& material) noexcept {
    if (Material3D::isTransmissive(material.getOptions())) {
        return DrawItem3D::Queue::Blend;
    }

    switch (material.getOptions().alphaMode) {
    case Material3D::AlphaMode::Opaque:
        return DrawItem3D::Queue::Opaque;
    case Material3D::AlphaMode::Mask:
    case Material3D::AlphaMode::Hashed:
        return DrawItem3D::Queue::Mask;
    case Material3D::AlphaMode::Blend:
        break;
    }

    return DrawItem3D::Queue::Blend;
}

DrawItem3D::Queue DrawItem3D::getDrawQueue(const Material3D& material) noexcept {
    return material.getOptions().overlay ? DrawItem3D::Queue::Overlay : getQueue(material);
}

DrawItem3D::Queue DrawItem3D::getDrawQueue(const DrawItem3D& draw) noexcept {
    return static_cast<DrawItem3D::Queue>(draw.key >> 62U);
}

// The material of the instance or of the pass whose part a draw shows.
const Material3D& DrawItem3D::getPartedMaterial(const ViewState3D& view, const RenderWorld3D::Instances& instances, const DrawItem3D& draw) noexcept {
    if (isCap(draw)) {
        return getCapMaterial(view, instances, draw);
    }

    const std::uint32_t slot = instances.meshes[draw.place].getSubmeshes(draw.level)[draw.submesh].material;
    return draw.pass != 0 ? view.passes[draw.pass - 1].material : getMaterial(instances.materials[draw.place], slot);
}

const Material3D& DrawItem3D::getDrawMaterial(const ViewState3D& view, const RenderWorld3D::Instances& instances, const DrawItem3D& draw) noexcept {
    const Material3D& material = getPartedMaterial(view, instances, draw);
    if (draw.part == DrawItem3D::Part::Contour) {
        return material.getContour();
    }

    return draw.part == DrawItem3D::Part::Wireframe ? material.getWireframe() : material;
}

bool DrawItem3D::isCap(const DrawItem3D& draw) noexcept {
    return draw.part >= DrawItem3D::Part::CapMarks;
}

const Material3D& DrawItem3D::getCapMaterial(const ViewState3D& view, const RenderWorld3D::Instances& instances, const DrawItem3D& draw) noexcept {
    if (draw.part == DrawItem3D::Part::CapFace) {
        return view.caps[draw.cap].shape.getMaterial();
    }

    if (draw.part == DrawItem3D::Part::CapWipe) {
        return getMarksMaterial();
    }

    const std::uint32_t slot = instances.meshes[draw.place].getSubmeshes(draw.level)[draw.submesh].material;
    const Material3D& body = getMaterial(instances.materials[draw.place], slot);
    const bool moves = body.isDisplaced() || (body.hasShader() && body.getShells() == 0);
    return moves && getQueue(body) <= DrawItem3D::Queue::Mask ? body : getMarksMaterial();
}

const Material3D& DrawItem3D::getMarksMaterial() noexcept {
    static const Material3D* const material = new Material3D(Material3D::create({.model = Material3D::Model::Unlit, .doubleSided = true}));
    return *material;
}

// The front faces add 1 and the back faces take 1 away, whatever lies before them, so the pixels where the ray of the eye enters the body before the plane hold another value than 0. The numbers wrap, so bodies that lie in one another keep their count in any order. The face draws where the count is not 0 and sets it back to 0 even where another surface hides it.
RenderState3D DrawItem3D::getCapState(const DrawItem3D& draw) noexcept {
    using Compare = gpu::Device::CompareFunction;
    using Operation = gpu::Device::StencilOperation;
    if (draw.part == DrawItem3D::Part::CapFace) {
        return {.stencil = Material3D::Stencil{.front = {.compare = Compare::NotEqual, .depthFail = Operation::Zero, .pass = Operation::Zero}}};
    }

    if (draw.part == DrawItem3D::Part::CapWipe) {
        return {.depthTest = Material3D::DepthTest::Always, .stencil = Material3D::Stencil{.front = {.pass = Operation::Zero}}, .marks = true};
    }

    return {.depthTest = Material3D::DepthTest::Always, .stencil = Material3D::Stencil{.front = {.pass = Operation::IncrementWrap}, .back = gpu::Device::StencilFace{.pass = Operation::DecrementWrap}}, .marks = true};
}

RenderState3D DrawItem3D::getDrawState(const DrawItem3D& draw, const Material3D& material) noexcept {
    if (!isCap(draw)) {
        return RenderState3D::of(material.getOptions());
    }

    const RenderState3D cap = getCapState(draw);
    if (cap.marks) {
        return cap;
    }

    RenderState3D face = RenderState3D::of(material.getOptions());
    face.stencil = cap.stencil;
    return face;
}

// The masks of outlines and effects take each surface of an instance once, without the passes that draw it again, its contour and the wireframe over it, while a wireframe that draws alone stands for the surface that it leaves out.
bool DrawItem3D::coversMask(const ViewState3D& view, const RenderWorld3D::Instances& instances, const DrawItem3D& draw) noexcept {
    if (draw.pass != 0 || draw.part == DrawItem3D::Part::Contour) {
        return false;
    }

    return draw.part == DrawItem3D::Part::Surface || !getPartedMaterial(view, instances, draw).drawsSurface();
}

std::uint32_t DrawItem3D::getDeformBits(const Mesh3D& mesh) noexcept {
    return (mesh.isSkinned() ? SurfaceBits3D::kSkinBit : 0U) | (mesh.hasMorphTargets() ? SurfaceBits3D::kMorphBit : 0U);
}

std::optional<DrawItem3D::IndexRange> DrawItem3D::getIndexRange(const Mesh3D& mesh, const MeshData3D::Submesh& submesh) noexcept {
    std::uint32_t first = submesh.firstIndex;
    std::uint32_t end = submesh.firstIndex + submesh.indexCount;
    if (const std::optional<Mesh3D::DrawRange>& range = mesh.getDrawRange()) {
        first = std::max(first, range->firstIndex);
        end = std::min(end, range->firstIndex + range->indexCount);
    }

    if (end <= first) {
        return std::nullopt;
    }

    const graphics::Buffer& arguments = mesh.getDrawArguments();
    const bool counted = arguments.isValid() && arguments.getUsage().indirect && end - first == mesh.getIndexCount();
    return DrawItem3D::IndexRange{.first = mesh.getFirstIndex() + first, .count = end - first, .arguments = counted ? arguments.getGpuBuffer() : gpu::Device::Buffer{}};
}

bool DrawItem3D::isMirrored(const DrawItem3D& draw) noexcept {
    return (draw.key & ShadowPlanner3D::kMirroredKey) != 0;
}

// A contour draws the back faces of its mesh, which are the front faces of the mesh turned around, as those of a mirrored copy are, so a mirrored copy turns them twice. Its normals come from their own buffer where the mesh keeps one.
std::uint64_t DrawItem3D::getDrawBits(const DrawItem3D& draw, const Mesh3D& mesh) noexcept {
    const bool contour = draw.part == DrawItem3D::Part::Contour;
    const std::uint64_t turned = isMirrored(draw) != contour ? SurfaceBits3D::kMirroredBit : 0U;
    return turned | (contour && mesh.getContourNormals().isValid() ? SurfaceBits3D::kNormalBit | SurfaceBits3D::kContourNormalsBit : 0U);
}

// A surface that fades between two levels of detail or that clip planes cross leaves points out as a masked one does.
std::uint64_t DrawItem3D::getCutBits(const DrawItem3D& draw) noexcept {
    return draw.fade != 0 || draw.clips != 0 ? SurfaceBits3D::kMaskBit : 0U;
}

// An instance that takes no culling may reach past its bounds, so its planes count as crossing it.
ClipPlanes3D::Side DrawItem3D::getClipSide(const ClipPlanes3D& clip, const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept {
    return instances.culled[place] != 0 ? clip.classify(instances.bounds[place]) : ClipPlanes3D::Side::Crossed;
}

// The shadow of an instance stays whole unless its material or its clip group cuts its shadows too, and the planes of a camera cut no shadow.
ClipPlanes3D::Side DrawItem3D::getCasterSide(const RenderWorld3D::Instances& instances, std::uint32_t place, const Material3D& material) {
    const ClipOwners3D owners = ClipOwners3D::ofShadow(instances, place, material);
    return owners.cuts() ? getClipSide(owners.gather(), instances, place) : ClipPlanes3D::Side::Kept;
}

// The lit surfaces of a view read the light of the screen that its effects write and the shadows of its volumes and planes.
bool DrawItem3D::readsScreenLight(const ViewState3D& view) noexcept {
    return view.outputs.reflections || view.outputs.indirect || view.outputs.occlusion != gpu::Device::ColorMask::None || view.screenShadowCount > 0 || view.keptTraits.screen;
}

gpu::Device::FrontFace DrawItem3D::getFrontFace(std::uint64_t bits) noexcept {
    return (bits & SurfaceBits3D::kMirroredBit) != 0 ? gpu::Device::FrontFace::Clockwise : gpu::Device::FrontFace::CounterClockwise;
}

// The records of a batch hold its mirrored copies after the others, and a range that the stream lists starts among its places.
std::uint32_t DrawItem3D::getFirstCopy(const DrawItem3D& draw, const RenderWorld3D::Instances& instances) noexcept {
    if (draw.range.count > 0) {
        return draw.range.first;
    }

    return isMirrored(draw) ? instances.getCopyCount(draw.place, false) : 0U;
}

// How many records a draw covers: those of its run, or the copies of its batch that it takes.
std::uint32_t DrawItem3D::getDrawnCopies(const DrawItem3D& draw, const RenderWorld3D::Instances& instances) noexcept {
    if (!instances.batches[draw.place].batched) {
        return draw.copies;
    }

    return draw.range.count > 0 ? draw.range.count : instances.getCopyCount(draw.place, isMirrored(draw));
}

bool DrawItem3D::isMoments(lighting3d::Light3D::ShadowFilter filter) noexcept {
    return filter == lighting3d::Light3D::ShadowFilter::Vsm || filter == lighting3d::Light3D::ShadowFilter::Evsm;
}

// Every surface sorts first by the render order of its material within its queue, from the lowest. Opaque and masked surfaces then sort by pipeline, material and mesh, so the draws change state as seldom as they can, and then from front to back in coarse steps of distance, so near surfaces hide the work of far ones. Blended surfaces and those of the overlay queue sort from back to front by the distance of their instance alone, so every submesh of an instance draws together, in the order of its submeshes, and instances at the same distance draw in the order they joined the world. Transmissive surfaces draw first among the blended ones, over the copy of the light behind them, whatever their render order. The bits of a distance that is not negative leave the sign bit 0, so 31 bits hold it, and the low bits of the ids of a material and a mesh only group their draws, which `sharesDraw` tells apart by their ids.
std::uint64_t DrawItem3D::makeKey(DrawItem3D::Queue queue, std::uint64_t pipeline, const Mesh3D& mesh, const Material3D& material, float distance, bool clouded) noexcept {
    const Material3D::Options& options = material.getOptions();
    const auto queueBits = static_cast<std::uint64_t>(queue) << 62U;
    const auto order = static_cast<std::uint64_t>(options.renderOrder - Material3D::kMinRenderOrder);
    const std::uint64_t distanceBits = getOrderedBits(distance);
    if (queue == DrawItem3D::Queue::Blend || queue == DrawItem3D::Queue::Overlay) {
        const std::uint64_t before = clouded && queue == DrawItem3D::Queue::Blend ? 0U : SurfaceBits3D::kBeforeClouds;
        const std::uint64_t later = Material3D::isTransmissive(options) ? 0U : 1ULL << 60U;
        return queueBits | before | later | (order << 52U) | (((0x7FFFFFFFULL - distanceBits) >> 1U) << 22U);
    }

    return queueBits | (order << 54U) | (static_cast<std::uint64_t>(pipeline & 0x1FFFFU) << SurfaceBits3D::kPipelineShift) | (static_cast<std::uint64_t>(material.getId() & 0xFFFFU) << 21U) | (static_cast<std::uint64_t>(mesh.getId() & 0xFFFU) << 9U) | (distanceBits >> 23U);
}

// A blended surface with a soft distance fades into the depth of the G-buffer, and a transmissive one reads the light behind it instead.
bool DrawItem3D::isSoft(const Material3D& material) noexcept {
    const Material3D::Options& options = material.getOptions();
    return options.softDistance > 0.0F && getQueue(material) == DrawItem3D::Queue::Blend && !Material3D::isTransmissive(options);
}

// A material reads the time of the world only through a shader of its own whose programs read it, so a view of the standard surface and of shaders that never read the time holds still while the time goes on.
bool DrawItem3D::readsTime(const Material3D& material) {
    const graphics::Shader& shader = material.getOptions().shader;
    return shader.isValid() && std::ranges::any_of(kTimeUniforms, [&shader](std::string_view uniform) { return shader.readsUniform(uniform); });
}

// The alpha of a masked or a hashed material decides which points of its surface exist.
bool DrawItem3D::isMasked(const Material3D::Options& options) noexcept {
    return options.alphaMode == Material3D::AlphaMode::Mask || options.alphaMode == Material3D::AlphaMode::Hashed;
}

// A surface writes its depth by its policy, where `Auto` writes the depth of every surface but a blended one.
bool DrawItem3D::writesDepth(const Material3D::Options& options) noexcept {
    switch (options.depthWrite) {
    case Material3D::DepthWrite::Auto:
        return options.alphaMode != Material3D::AlphaMode::Blend;
    case Material3D::DepthWrite::Always:
    case Material3D::DepthWrite::Prepass:
        return true;
    case Material3D::DepthWrite::Never:
        break;
    }

    return false;
}

// A masked surface of a view with several samples in each pixel turns its alpha into the share of the samples it covers, so its cut edges smooth as the edges of its triangles do, as an opaque one that clip planes cross does, and with one sample it draws only where its alpha reaches the cutoff.
MeshState3D::AlphaDraw DrawItem3D::getAlphaDraw(const Material3D::Options& options, int samples, bool cuts) noexcept {
    if (options.alphaMode == Material3D::AlphaMode::Blend) {
        return MeshState3D::AlphaDraw::Blend;
    }

    if (options.alphaMode == Material3D::AlphaMode::Hashed) {
        return MeshState3D::AlphaDraw::Hashed;
    }

    return (options.alphaMode == Material3D::AlphaMode::Mask || cuts) && samples > 1 ? MeshState3D::AlphaDraw::Coverage : MeshState3D::AlphaDraw::Solid;
}

// The bits of a float that is not negative grow with its value, so they order distances as integers do.
std::uint32_t DrawItem3D::getOrderedBits(float distance) noexcept {
    return std::bit_cast<std::uint32_t>(std::isfinite(distance) ? std::max(distance, 0.0F) : 0.0F);
}

// The submesh slots past the list of materials take its last material.
const Material3D& DrawItem3D::getMaterial(const std::vector<Material3D>& materials, std::uint32_t slot) noexcept {
    return materials[std::min<std::size_t>(slot, materials.size() - 1)];
}

// How many copies of a draw the GPU may cull: those of a batch or of a run, but none of a draw in shells, of a contour, of a cloud, of the joined draws of a pool or of a mesh that bends, whose copies reach past the sphere of the mesh as it was made.
std::uint32_t DrawItem3D::getCullingCopies(const DrawItem3D& draw, const RenderWorld3D::Instances& instances) {
    if (draw.shells > 0 || draw.part == DrawItem3D::Part::Contour || draw.joined > 0 || draw.follows || instances.splats[draw.place] || getDeformBits(instances.meshes[draw.place]) != 0) {
        return 0;
    }

    return getDrawnCopies(draw, instances);
}

// The planes that cut a draw of a view, those of its sight, its clip groups and its material, or none for a draw that no plane crosses.
ClipPlanes3D DrawItem3D::getDrawClip(const ViewState3D& view, const RenderWorld3D::Instances& instances, const DrawItem3D& draw, const Material3D& material) {
    if (isCap(draw)) {
        const ClipCap3D& shape = view.caps[draw.cap].shape;
        return draw.part == DrawItem3D::Part::CapMarks ? shape.getPlane() : draw.part == DrawItem3D::Part::CapFace ? shape.getCut() : ClipPlanes3D{};
    }

    return draw.clips != 0 ? ClipOwners3D::ofSurface(&ViewState3D::getSightCamera(view), instances, draw.place, material).gather() : ClipPlanes3D{};
}

bool DrawItem3D::isCloud(const RenderWorld3D::Instances& instances, const DrawItem3D& draw) noexcept {
    return instances.splats[draw.place].has_value();
}

// The layers by which an instance takes the decals and the lights of a view are its own among those that some decals or lights ask for, and every other one, so the instances that take the same ones share one value.
AppliedState3D::Receiver DrawItem3D::getReceiver(const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t receiverLayers) noexcept {
    return {.layers = instances.layers[place] | ~receiverLayers, .shadows = instances.receivesShadows[place] != 0};
}

// A transparent caster focuses caustics where its material asks for them and its volume bends the light, which a thin wall or a thickness of 0 does not.
bool DrawItem3D::focusesCaustics(const Material3D& material) noexcept {
    const Material3D::Options& options = material.getOptions();
    return options.caustics && options.transmission > 0.0F && options.refraction != Material3D::Refraction::Thin && options.thickness > 0.0F;
}

// The draw of one instance of a run, with the shells of its material, which follow one another for each record that the draw covers.
DrawItem3D DrawItem3D::takeCopy(const DrawItem3D& draw, const RenderWorld3D::Instances& instances, std::uint32_t member, std::uint32_t place) {
    const std::uint32_t before = instances.batches[place].batched ? 0U : member;
    return {.key = draw.key, .place = place, .submesh = draw.submesh, .level = draw.level, .order = draw.order, .shells = draw.shells, .firstShell = draw.firstShell + before * draw.shells, .range = draw.range, .clips = draw.clips};
}

// A blended surface that writes no depth takes the weighted transparency of a view that weighs, while one that writes its depth, or whose alpha comes from the shadows that fall on it, which the revealage cannot read, needs its place in the order and draws sorted in the pass of the view, as wireframes do too, and as overlays do after the weighted surfaces.
bool DrawItem3D::isWeighted(const ViewState3D& view, const RenderWorld3D::Instances& instances, const DrawItem3D& draw, const Material3D& material) noexcept {
    const Material3D::Options& options = material.getOptions();
    return view.weighs && !ViewState3D::showsPaths(view, draw, material) && draw.part != DrawItem3D::Part::Wireframe && options.toneMapped && getQueue(material) == DrawItem3D::Queue::Blend && getDrawQueue(draw) != DrawItem3D::Queue::Overlay && !isCloud(instances, draw) && !writesDepth(options) && !Material3D::isTransmissive(options) && options.model != Material3D::Model::ShadowOnly && RenderState3D::of(options).isDefault();
}

// A pass that names tags draws the submeshes whose material holds one of them.
bool DrawItem3D::sharesTag(std::span<const std::string> tags, std::span<const std::string> wanted) noexcept {
    return std::ranges::any_of(tags, [wanted](const std::string& tag) { return std::ranges::find(wanted, tag) != wanted.end(); });
}

// The state that a surface draws with in the pass of the view, where one that drew its depth before draws only where that depth is its own, and an overlay draws over every surface.
MeshState3D DrawItem3D::getMeshState(const ViewState3D& view, const DrawItem3D& draw, const Material3D& material, bool adds) noexcept {
    const Material3D::Options& options = material.getOptions();
    if (isCap(draw)) {
        const bool faces = draw.part == DrawItem3D::Part::CapFace;
        return {.faces = faces ? MeshState3D::Faces::Front : MeshState3D::Faces::Both, .writesDepth = faces, .alpha = getAlphaDraw(options, view.samples, draw.clips != 0), .render = getDrawState(draw, material)};
    }

    const DrawItem3D::Queue queue = getDrawQueue(draw);
    MeshState3D meshState{.faces = options.doubleSided ? MeshState3D::Faces::Both : MeshState3D::Faces::Front, .writesDepth = writesDepth(options), .alpha = getAlphaDraw(options, view.samples, draw.clips != 0 && !adds), .adds = adds, .render = RenderState3D::of(options)};
    if (queue == DrawItem3D::Queue::Overlay) {
        meshState.depthTest = MeshState3D::DepthTest::Always;
        meshState.writesDepth = false;
    } else if (view.prepassed && queue == DrawItem3D::Queue::Opaque && meshState.writesDepth && !testsStencil(view, material)) {
        meshState.depthTest = MeshState3D::DepthTest::Equal;
        meshState.writesDepth = false;
    }

    return meshState;
}

// Every pipeline of a view that holds a stencil draws into its format, and a surface tests its stencil only there.
RenderState3D DrawItem3D::getViewState(const ViewState3D& view, const RenderState3D& render) noexcept {
    RenderState3D drawn = render;
    drawn.stencilDepth = view.stencilDepth;
    if (!view.stencilDepth) {
        drawn.stencil.reset();
    }

    return drawn;
}

bool DrawItem3D::testsStencil(const ViewState3D& view, const Material3D& material) noexcept {
    return view.stencilDepth && material.getOptions().stencil.has_value();
}

// The attributes, the custom data, the pose, the kind of its skin and whether shadows fall on the instance reach the same programs as values.
std::uint64_t DrawItem3D::getInstanceTraits(const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept {
    const ClipGroup3D group = instances.clipGroups[place];
    const bool clips = instances.clips->countPlanes(group, false) != 0;
    const Material3D* const cap = clips ? instances.clips->findCap(group) : nullptr;
    const std::array<bool, 7> traits{instances.castsShadows[place] != 0, instances.shadowOnly[place] != 0, instances.outlines[place].has_value(), instances.splats[place].has_value(), instances.getCopyCount(place, true) != 0, clips, instances.clips->countPlanes(group, true) != 0};
    std::uint64_t digest = 0;
    for (const bool trait : traits) {
        digest = (digest << 1U) | (trait ? 1U : 0U);
    }

    return ViewState3D::fold(ViewState3D::fold(ViewState3D::fold(digest, instances.layers[place]), instances.stencils[place]), cap != nullptr ? cap->getId() : 0U);
}

} // namespace haylen::graphics3d
