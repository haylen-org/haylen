#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The copies of a mesh that one batch draws: the matrix of each copy in the space of its instance, and lists that each hold one entry for every copy or nothing: the tint of each copy in sRGB, which multiplies the tint of the instance, the custom data of each copy, which takes the place of that of the instance, the attributes that the surface shader of each copy reads with `haylen_instance_attribute`, the same count of them for every copy one copy after another, which take the place of those of the instance, the place of each copy in the light map of its material, which takes that of the instance, and 0 for each copy that draws nothing.
struct Copies3D {
    // The most copies of one batch, and the most attributes of an instance or of a copy.
    static constexpr std::size_t kMaxCount = 65536;
    static constexpr std::size_t kMaxAttributes = 8;

    // The place of an instance in the light map of its material: the corner of its part of the map and the size of that part, in shares of the map, which the second texture coordinates of its mesh spread over. The whole map is the place of an instance that asks for none, and a size of 0 leaves an instance without baked light.
    static constexpr math::Vec4 kWholeLightMap{0.0F, 0.0F, 1.0F, 1.0F};

    // The lists besides the matrices as float buffers shared with Lua hold them: 4 floats for each tint, custom data, attribute and place in the light map, and 1 float for each copy that tells whether it draws.
    struct Floats {
        std::span<const float> tints{};
        std::span<const float> customData{};
        std::span<const float> attributes{};
        std::span<const float> lightMapPlaces{};
        std::span<const float> visible{};
    };

    std::vector<math::Mat4> transforms{};
    std::vector<math::Color> tints{};
    std::vector<math::Vec4> customData{};
    std::vector<math::Vec4> attributes{};
    std::vector<math::Vec4> lightMapPlaces{};
    std::vector<std::uint8_t> visible{};

    // Throws `std::invalid_argument` for more than `kMaxCount` copies, for a list whose count fits neither the copies nor nothing, for more than `kMaxAttributes` attributes of a copy, for a place in the light map whose size is negative and for numbers that are not finite.
    void check() const;

    // Reads the copies from floats, 16 for each matrix by columns, into the lists, whose storage it reuses. Throws as `check` does and leaves the copies as they are then.
    void read(std::span<const float> matrices, const Floats& floats);
    void clear() noexcept;

    [[nodiscard]] bool isVisible(std::size_t copy) const noexcept {
        return visible.empty() || visible[copy] != 0;
    }

    // How many attributes each copy holds.
    [[nodiscard]] std::size_t getAttributeCount() const noexcept {
        return transforms.empty() ? 0 : attributes.size() / transforms.size();
    }

    // Throws `std::invalid_argument` for more than `kMaxAttributes` attributes of one instance or for one with a number that is not finite.
    static void checkAttributes(std::span<const math::Vec4> values);

    // Throws `std::invalid_argument` for a place in the light map with a number that is not finite or a negative size.
    static void checkLightMapPlace(math::Vec4 value);

    friend bool operator==(const Copies3D&, const Copies3D&) = default;

  private:
    static void checkCount(std::size_t count);
    static void checkList(std::size_t size, std::size_t count, std::string_view name);
    static void checkFloats(std::size_t size, std::size_t count, std::size_t floats, std::string_view name);
    static void checkAttributeCount(std::size_t size, std::size_t count);
    static void readVectors(std::span<const float> values, std::vector<math::Vec4>& vectors);
    [[nodiscard]] static bool isFinite(math::Vec4 value) noexcept;
    [[nodiscard]] static bool isFinite(std::span<const float> values) noexcept;
};

} // namespace haylen::graphics3d
