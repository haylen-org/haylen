#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"

namespace haylen::gltf {

// Reads the elements of an accessor of a document as the numbers they stand for: across the stride of its buffer view, with the padding of the columns of matrices left out, with the values of its sparse part in place and, for normalized integers, as the floats they encode.
class AccessorReader3D final {
  public:
    // Returns `count` times the components of the type, as floats, with each matrix by columns. Throws `std::out_of_range` for an accessor the document lacks, and `GltfReadError3D` of the file for an accessor that names a buffer view or a buffer the document lacks (`InvalidIndex`), whose data lies outside its buffer view (`AccessorOutOfRange`) or whose buffer view lies outside its buffer (`BufferViewOutOfRange`), whose sparse part breaks the rules (`InvalidSparseIndices` or `AccessorFormat`), that would give more values than the limit of a buffer (`LimitExceeded`) or that holds a double beyond the range of a float (`InvalidValue`).
    [[nodiscard]] static std::vector<float> readFloats(const GltfDocument3D& document, std::size_t accessor);

    // Returns the same values as `readFloats` in double precision, so the doubles of `KHR_accessor_float64`, such as the positions of a large world, keep every digit. Throws as `readFloats` does, without the range of a float.
    [[nodiscard]] static std::vector<double> readDoubles(const GltfDocument3D& document, std::size_t accessor);

    // Returns the values of an accessor of unsigned integers that are not normalized, such as indices and joints. Throws as `readFloats` does, and `std::invalid_argument` for an accessor of another kind.
    [[nodiscard]] static std::vector<std::uint32_t> readUnsigned(const GltfDocument3D& document, std::size_t accessor);

  private:
    template <typename T> [[nodiscard]] static std::vector<T> readNumbers(const GltfDocument3D& document, std::size_t accessor);
    [[noreturn]] static void tooMany(const GltfDocument3D& document, std::size_t accessor);
};

} // namespace haylen::gltf
