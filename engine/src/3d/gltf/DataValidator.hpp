#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "3d/gltf/Diagnostics.hpp"
#include "3d/gltf/ValueMeter.hpp"
#include "haylen/3d/gltf/Document.hpp"
#include "haylen/3d/gltf/Limits.hpp"
#include "haylen/3d/gltf/Reader.hpp"

namespace haylen::gltf {

// Checks the rules of glTF 2.0 about the data that accessors hold, in one pass over each accessor: finite floats, bounds that match the data, unit normals, tangents and rotations, colors within their range, indices that name a vertex and are never the value that restarts a strip, inverse bind matrices without projection, times that grow from zero, sparse indices that grow and stay below the count, and joints and weights that name joints of the skin, never twice for one vertex, with weights that sum to one, and the manifolds of `EXT_mesh_manifold`, whose edges pair up and whose merges join vertices at one position into their indices. The bounds of an accessor that decodes from compressed data tell of the values before the compression, which rounds them, orders the vertices anew and drops triangles without area, so they are not compared, while its weights sum to one and its colors stay in their range within the step that the decoder gives for it. The thresholds of the lengths and the sums are those of the official validator of glTF.
class DataValidator final {
  public:
    static void validate(const Document& document, const Limits& limits, ValueMeter& meter, const Diagnostics& diagnostics, std::span<const double> compressionSteps, Reader::Empty empty = Reader::Empty::Zeros);

    // Checks only the accessors that got their bytes after the document was checked, with the meshes that they belong to, while others may still wait for theirs.
    static void validateFilled(const Document& document, const Limits& limits, ValueMeter& meter, const Diagnostics& diagnostics, std::span<const std::size_t> accessors);

  private:
    // What one accessor must obey, with the use that asked for each rule, which its message names.
    struct Checks {
        std::string normals;
        std::string tangents;
        std::string colors;
        std::string times;
        std::string rotations;
        bool cubicSpline = false;
        std::string indices;
        std::uint64_t vertices = 0;
        std::string inverseBindMatrices;
        std::uint64_t joints = 0;

        // Whether the accessor only tells what a compressed file of splats holds, so its bounds measure values that the document lacks.
        bool described = false;
    };

    // The vertices whose influences are read at once.
    static constexpr std::uint64_t kVertexWindow = 1024;

    DataValidator(const Document& target, const Limits& readerLimits, ValueMeter& valueMeter, const Diagnostics& documentDiagnostics, std::span<const double> steps, Reader::Empty value);

    void collect();
    void describe(const Mesh::Primitive& primitive);
    void validateSparse(std::size_t accessor);
    [[nodiscard]] bool isCompressed(const Accessor& accessor) const noexcept;
    void validateAccessor(std::size_t accessor);
    void validateSkinning();

    // Tells whether an accessor waits for the values of an extension, or one of those that the vertices and the merges of a manifold read does.
    [[nodiscard]] bool isAwaited(std::size_t accessor) const noexcept;
    [[nodiscard]] bool isManifoldAwaited(const Mesh& mesh) const noexcept;
    void validateManifolds();
    void validateManifold(std::size_t mesh);
    void validateMerges(std::size_t mesh, const std::vector<std::uint32_t>& indices);
    [[nodiscard]] std::vector<std::uint32_t> readIntegers(std::size_t accessor);
    void validateInfluences(const Mesh::Primitive& primitive, std::uint64_t joints, const std::string& owner);

    // Checks the influences of one vertex, whose numbers are the four joints and the four weights of each set in turn, with the most that their sum may differ from one.
    void validateVertex(std::uint64_t vertex, std::span<const float> influences, std::uint64_t joints, double tolerance, const std::string& owner);

    [[noreturn]] void fail(ReadError::Problem problem, std::size_t accessor, std::uint64_t element, const std::string& use, std::string_view rule) const;

    const Document& document;
    const Limits& limits;
    ValueMeter& meter;
    const Diagnostics& diagnostics;
    std::vector<Checks> checks;
    std::span<const double> compressionSteps;
    Reader::Empty empty;

    // The fewest joints that the influences of the same accessors were checked against, since the primitives of a mesh share its vertices.
    std::map<std::vector<std::size_t>, std::uint64_t> checkedInfluences;

    // The last vertex checked that names each joint with a weight, counted from one over every primitive.
    std::vector<std::uint64_t> weighedBy;
    std::uint64_t weighed = 0;
};

} // namespace haylen::gltf
