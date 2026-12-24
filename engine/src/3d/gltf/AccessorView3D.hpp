#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfReadError3D.hpp"

namespace haylen::gltf {

// Walks the elements of an accessor in order, with the values of its sparse part in place, and hands each one as the numbers it stores, so integers stay exact and normalized integers can be turned into floats by `normalize`. It checks at construction that the accessor and its buffer views lie inside the loaded buffers, and while it walks that the sparse indices grow and stay below the count, so a document that code changed never reads outside its bytes, and reports what it finds wrong as the `GltfReadError3D` of the file.
class AccessorView3D final {
  public:
    static constexpr std::size_t kMaxComponents = 16;

    // Throws `std::out_of_range` for an accessor that the document lacks, and `GltfReadError3D` for one that names a buffer view or a buffer that the document lacks, whose bytes lie outside its buffers or whose sparse part replaces more elements than it holds or has indices that are not integers. A walk throws `GltfReadError3D` too for sparse indices that do not grow or pass the count.
    AccessorView3D(const GltfDocument3D& document, std::size_t accessor);

    [[nodiscard]] const GltfAccessor3D& getAccessor() const noexcept {
        return *accessor;
    }
    [[nodiscard]] std::uint64_t getCount() const noexcept {
        return accessor->count;
    }
    [[nodiscard]] std::size_t getComponents() const noexcept {
        return components;
    }

    // The index of the element that the sparse entry at a position replaces.
    [[nodiscard]] std::uint64_t getSparseIndex(std::uint64_t position) const noexcept;

    // The float that a stored number of the component type stands for: the number itself, or for a normalized integer its value scaled into `-1` to `1` or `0` to `1`.
    [[nodiscard]] static double normalize(GltfAccessor3D::ComponentType componentType, double stored) noexcept;

    // Calls `visit(element, values)` for every element, with `values` holding its components as stored.
    template <typename Visit> void forEach(Visit&& visit) const {
        forEach(0, accessor->count, visit);
    }

    // Calls `visit` as above for the elements from `first` to before `end`, which is at most the count.
    template <typename Visit> void forEach(std::uint64_t first, std::uint64_t end, Visit&& visit) const {
        switch (accessor->componentType) {
        case GltfAccessor3D::ComponentType::Byte:
            walk<std::int8_t>(first, end, visit);
            break;
        case GltfAccessor3D::ComponentType::UnsignedByte:
            walk<std::uint8_t>(first, end, visit);
            break;
        case GltfAccessor3D::ComponentType::Short:
            walk<std::int16_t>(first, end, visit);
            break;
        case GltfAccessor3D::ComponentType::UnsignedShort:
            walk<std::uint16_t>(first, end, visit);
            break;
        case GltfAccessor3D::ComponentType::UnsignedInt:
            walk<std::uint32_t>(first, end, visit);
            break;
        case GltfAccessor3D::ComponentType::Float:
            walk<float>(first, end, visit);
            break;
        case GltfAccessor3D::ComponentType::Double:
            walk<double>(first, end, visit);
            break;
        }
    }

  private:
    // Checks that `count` items of `size` bytes, `stride` bytes apart, from an offset fit in a range of a length.
    [[nodiscard]] static bool fits(std::uint64_t offset, std::uint64_t count, std::uint64_t stride, std::uint64_t size, std::uint64_t length) noexcept;
    [[nodiscard]] const std::uint8_t* locateView(const GltfDocument3D& document, std::size_t view, std::uint64_t offset, std::uint64_t count, std::uint64_t stride, std::uint64_t size) const;

    // Throws the read error of the file with a sentence that names the accessor and what it does wrong.
    [[noreturn]] void fail(GltfReadError3D::Problem problem, std::string_view reason) const;

    template <typename T> void read(const std::uint8_t* element, std::array<double, kMaxComponents>& values) const {
        for (std::size_t component = 0; component < components; ++component) {
            T value{};
            std::memcpy(&value, element + componentOffsets[component], sizeof(T));
            values[component] = static_cast<double>(value);
        }
    }

    // The position of the first sparse entry that replaces an element from the given one on.
    [[nodiscard]] std::uint64_t findSparse(std::uint64_t element) const noexcept;

    template <typename T, typename Visit> void walk(std::uint64_t first, std::uint64_t end, Visit& visit) const {
        std::array<double, kMaxComponents> values{};
        std::uint64_t position = findSparse(first);
        std::uint64_t replaced = position < sparseCount ? getSparseIndex(position) : accessor->count;
        std::uint64_t previous = 0;
        for (std::uint64_t element = first; element < end; ++element) {
            if (element == replaced) {
                read<T>(sparseValues + position * elementSize, values);
                previous = replaced;
                ++position;
                replaced = position < sparseCount ? getSparseIndex(position) : accessor->count;
                if (replaced <= previous) {
                    fail(GltfReadError3D::Problem::InvalidSparseIndices, "has sparse indices that do not grow from one to the next");
                }
            } else if (base != nullptr) {
                read<T>(base + element * stride, values);
            } else {
                values.fill(0.0);
            }

            visit(element, std::as_const(values));
        }

        if (end == accessor->count && position < sparseCount) {
            fail(GltfReadError3D::Problem::InvalidSparseIndices, "has a sparse index past its count");
        }
    }

    const std::string* file;
    std::size_t index;
    const GltfAccessor3D* accessor;
    std::size_t components;
    std::size_t elementSize;
    std::array<std::size_t, kMaxComponents> componentOffsets{};
    const std::uint8_t* base = nullptr;
    std::uint64_t stride = 0;
    std::uint64_t sparseCount = 0;
    const std::uint8_t* sparseIndices = nullptr;
    std::size_t sparseIndexSize = 0;
    const std::uint8_t* sparseValues = nullptr;
};

} // namespace haylen::gltf
