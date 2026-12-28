#pragma once

#include <cstdint>

namespace haylen::graphics3d {

// The bits by which the 3D renderer names a variant of the program of a surface, its pipelines and the place of a draw in its queue.
class SurfaceBits3D final {
    SurfaceBits3D() = delete;

  public:
    // The bits of the variants of the mesh program: texture coordinates that read a base color texture, colors of the vertices, an alpha mask, the lights of the view, normals of the mesh, the other textures of a lit material, which need texture coordinates, tangents of the mesh, which only those textures read, and the shadows of the view, which only a lit surface reads.
    static constexpr std::uint32_t kTextureBit = 1;
    static constexpr std::uint32_t kColorBit = 2;
    static constexpr std::uint32_t kMaskBit = 4;
    static constexpr std::uint32_t kLitBit = 8;
    static constexpr std::uint32_t kNormalBit = 16;
    static constexpr std::uint32_t kMapsBit = 32;
    static constexpr std::uint32_t kTangentBit = 64;
    static constexpr std::uint32_t kShadowBit = 128;
    static constexpr std::uint32_t kVariantBits = 255;

    // The logarithmic depth of a view, the light of the screen that its effects write, the transmission of a surface, and the motion of its G-buffer pick programs of their own too, at bits past those of the mesh and the material, since every draw of the view shares them and the sort keys of its draws leave them out.
    static constexpr std::uint32_t kLogDepthBit = 1U << 17U;
    static constexpr std::uint32_t kOcclusionBit = 1U << 18U;
    static constexpr std::uint32_t kTransmissionBit = 1U << 19U;
    static constexpr std::uint32_t kMotionBit = 1U << 20U;

    // A soft surface, which reads the depth of the G-buffer, takes a bit past those that the count of samples of a pipeline key fills.
    static constexpr std::uint32_t kSoftBit = 1U << 26U;

    // A transparent caster writes the transmittance map through a program of its own, at a bit that only the casters take.
    static constexpr std::uint32_t kTransmittanceBit = 1U << 27U;

    // A mesh that its skin bends and a mesh that its morph targets move pick programs of their own, at bits past those of the samples and the format in the keys of the pipelines, which the sort keys of the draws leave out, since the mesh of a draw is part of its key.
    static constexpr std::uint32_t kSkinBit = 1U << 28U;
    static constexpr std::uint32_t kMorphBit = 1U << 29U;
    static constexpr std::uint32_t kDeformBits = kSkinBit | kMorphBit;

    // The filters of the shadows of a view pick programs of their own too, which only the lit surfaces of a view whose lights take the percentage-closer soft shadows or the moments of a variance filter read. Their bits lie past those of the skin and the morph targets, below the format in the keys of the pipelines.
    static constexpr std::uint32_t kPcssBit = 1U << 30U;
    static constexpr std::uint32_t kMomentsBit = 1U << 31U;

    // The extensions of a material pick programs of their own at a bit past every key of the pipelines but their own, which the views and the passes that read only the alpha of a material ask for, while the sort keys of the draws leave it out, since the material of a draw is part of its key.
    static constexpr std::uint64_t kExtensionsBit = 1ULL << 54U;

    // A standard surface that projects its textures on a mesh without texture coordinates reads them along the projection through programs of their own, at a bit past the extensions, whose variants it always takes.
    static constexpr std::uint64_t kProjectedBit = 1ULL << 55U;

    // A transparent caster that focuses the light it lets through into caustics reads the depths of its tile through programs of their own, at a bit past the projection, which only the casters take.
    static constexpr std::uint64_t kCausticsBit = 1ULL << 56U;

    // The two eyes of a view that one pass of two views draws pick programs of their own, whose vertex stages place every vertex for each eye, at a bit past the caustics, which the sort keys of the draws leave out, since every draw of the view shares it.
    static constexpr std::uint64_t kStereoBit = 1ULL << 57U;

    // A skinned or morphed caster whose positions a compute program bent reads them through programs of its own, at a bit past the two eyes, which only the casters take.
    static constexpr std::uint64_t kPreskinnedBit = 1ULL << 58U;

    // A standard surface whose displacement map moves its vertices, which every pass draws through variants of their own.
    static constexpr std::uint64_t kDisplacedBit = 1ULL << 60U;

    // The cheap models of the lights, and the standard surfaces that show a value or the sky in place of the lights, which the views draw through variants of their own. The surface of a matcap reads its picture in the slot of the metallic and roughness texture, which it never reads.
    static constexpr std::uint64_t kSimpleBit = 1ULL << 61U;
    static constexpr std::uint64_t kDisplayBit = 1ULL << 62U;

    // A surface that the fog of its view, a decal, a probe, an area light, a cookie or a light profile reaches draws its color through programs that hold them, at the bit of the caustics, since no caster shows its color.
    static constexpr std::uint64_t kWorldEffectsBit = kCausticsBit;

    // A surface of a view where a point or spot light casts a shadow reads the shadows of those lights through programs of its own, at the bit of the preskinned casters, unless its program holds the effects of the world, which reads them too.
    static constexpr std::uint64_t kLampShadowsBit = kPreskinnedBit;

    // The bits that pick the program of the color of a surface.
    static constexpr std::uint64_t kMeshVariantBits = kVariantBits | kLogDepthBit | kOcclusionBit | kTransmissionBit | kSoftBit | kPcssBit | kMomentsBit | kDeformBits | kExtensionsBit | kProjectedBit | kStereoBit | kDisplacedBit | kSimpleBit | kDisplayBit | kWorldEffectsBit | kLampShadowsBit;

    // A caster of a variance filter writes the moments of its depth through programs of their own, at the bit of the keys of the render states, which name no variant.
    static constexpr std::uint64_t kDepthMomentsBit = 1ULL << 63U;

    // The mirrored copies draw through pipelines of their own at a bit past the preskinned casters, whose front faces run clockwise, since their matrix turns the corners of each triangle the other way around on the screen. The programs are the same, so no variant takes the bit.
    static constexpr std::uint64_t kMirroredBit = 1ULL << 59U;

    // A contour whose mesh keeps the normals of its hard edges apart takes them from a vertex buffer of their own, at the bit of the transparent casters, since no contour casts a shadow. The programs are the same, so no variant takes the bit.
    static constexpr std::uint32_t kContourNormalsBit = kTransmittanceBit;

    // The bits of the pipeline bits past the variant of the program: whether back faces draw, how the mesh lays out its vertices, which attributes it has and the size of its indices.
    static constexpr std::uint64_t kLayoutBits = 0x1FF00U;

    // The bit of the sort key of a blended draw that lies before the clouds with a body, which every blended draw holds without such clouds and every overlay does, and no draw of a view.
    static constexpr std::uint64_t kBeforeClouds = 1ULL << 61U;

    // The place of the pipeline bits in the sort key of an opaque or a masked draw.
    static constexpr std::uint32_t kPipelineShift = 37;
};

} // namespace haylen::graphics3d
