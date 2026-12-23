#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "3d/procedural/TextureNoise3D.hpp"
#include "3d/procedural/TexturePatterns3D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::procedural3d {

// The operations that the nodes of a texture graph name, each with its inputs, their values when a node leaves them out and the function that computes a batch of texels.
class TextureOperations3D final {
  public:
    using Texel = TextureNoise3D::Texel;

    // The most octaves that a noise sums, since every further one is finer than a texel of any painting.
    static constexpr int kMaxOctaves = 32;

    // The values of an input over a batch, or the one value that every texel shares.
    struct Argument {
        const Texel* values = nullptr;
        bool shared = false;
        std::size_t lanes = 1;

        [[nodiscard]] const Texel& at(std::size_t texel) const noexcept {
            return values[shared ? 0 : texel];
        }
    };

    // Fills the lanes of every texel of the result from the inputs in the order of the operation. A result of one lane fills all four, so an input of one number serves a node of any count.
    using Kernel = void (*)(std::span<const Argument> inputs, std::span<Texel> result, std::size_t lanes) noexcept;

    // What an input takes: as many numbers as the result, or one for all of them, any count, a fixed count, or something of the surface.
    enum class Kind : std::uint8_t {
        Same,
        Any,
        One,
        Two,
        Three,
        Four,
        Octaves,
        Coordinates,
        Position,
        Normal,
        Text,
        File,
    };

    // How a graph runs an operation: through its kernel, or as one of the nodes that the program of a graph resolves itself. An image runs the kernel of its operation, when it has one, to find where it reads.
    enum class Role : std::uint8_t {
        Compute,
        Compare,
        Value,
        Separate,
        Coordinates,
        Image,
    };

    struct Input {
        std::string_view name;
        Kind kind = Kind::Same;

        // The value of an input that a node leaves out, where an input of one number holds it in every lane.
        Texel value{};
    };

    struct Operation {
        std::string_view name;
        std::span<const Input> inputs;
        Kernel kernel = nullptr;

        // The work of one texel, where 1 is the sum of two numbers, and the work of each octave of a noise.
        std::uint32_t work = 1;
        std::uint32_t octaveWork = 0;
        Role role = Role::Compute;
    };

    // The operation of a name, or null for one that Haylen does not paint.
    [[nodiscard]] static const Operation* find(std::string_view name) noexcept;

    // What a node of an operation without a kernel does that a painted texture cannot, such as `reads the position of the surface`.
    [[nodiscard]] static std::string_view explain(std::string_view name) noexcept;

  private:
    // The inputs of one texel.
    class Texels final {
      public:
        Texels(std::span<const Argument> arguments, std::size_t place) noexcept : inputs(arguments), texel(place) {}

        [[nodiscard]] const Texel& operator[](std::size_t input) const noexcept {
            return inputs[input].at(texel);
        }
        [[nodiscard]] float number(std::size_t input) const noexcept {
            return (*this)[input][0];
        }
        [[nodiscard]] bool holds(std::size_t input) const noexcept {
            return number(input) != 0.0F;
        }
        [[nodiscard]] math::Vec2 vector(std::size_t input) const noexcept {
            return {(*this)[input][0], (*this)[input][1]};
        }
        [[nodiscard]] std::size_t lanes(std::size_t input) const noexcept {
            return inputs[input].lanes;
        }

        // The whole number under a value, or 0 for one that no list or enum holds.
        [[nodiscard]] int whole(std::size_t input) const noexcept;

      private:
        std::span<const Argument> inputs;
        std::size_t texel;
    };

    struct Table;

    // The kernels that run a function of numbers for each lane, and a function of texels for each texel.
    template <std::size_t Count, typename Function> [[nodiscard]] static constexpr Kernel perLane(Function function) noexcept;
    template <std::size_t Count, typename Function> static void runLanes(std::span<const Argument> inputs, std::span<Texel> result, std::size_t lanes) noexcept;
    template <typename Function> [[nodiscard]] static constexpr Kernel perTexel(Function function) noexcept;
    template <typename Function> static void runTexels(std::span<const Argument> inputs, std::span<Texel> result, std::size_t lanes) noexcept;

    template <TextureNoise3D::Space Space> static void runGradient(std::span<const Argument> inputs, std::span<Texel> result, std::size_t lanes) noexcept;
    template <TextureNoise3D::Space Space> static void runFractal(std::span<const Argument> inputs, std::span<Texel> result, std::size_t lanes) noexcept;
    template <TextureNoise3D::Space Space> static void runScatter(std::span<const Argument> inputs, std::span<Texel> result, std::size_t lanes) noexcept;
    template <TextureNoise3D::Space Space> static void runUnified(std::span<const Argument> inputs, std::span<Texel> result, std::size_t lanes) noexcept;
    template <TexturePatterns3D::Shape Shape> [[nodiscard]] static Texel drawShape(const Texels& in) noexcept;
    [[nodiscard]] static Texel tileShape(const Texels& in, TexturePatterns3D::Shape shape, float rowHeight) noexcept;
    [[nodiscard]] static TexturePatterns3D::Tiling readTiling(const Texels& in) noexcept;

    static void convert(std::span<const Argument> inputs, std::span<Texel> result, std::size_t lanes) noexcept;
    static void combinePair(std::span<const Argument> inputs, std::span<Texel> result, std::size_t lanes) noexcept;

    [[nodiscard]] static Texel fill(float value) noexcept;
    [[nodiscard]] static float mix(float from, float to, float share) noexcept;
    [[nodiscard]] static float clamp(float value, float low, float high) noexcept;
    [[nodiscard]] static float sign(float value) noexcept;
    [[nodiscard]] static float remap(float value, float inLow, float inHigh, float outLow, float outHigh) noexcept;
    [[nodiscard]] static float range(float value, float inLow, float inHigh, float gamma, float outLow, float outHigh, bool clamps) noexcept;
    [[nodiscard]] static float contrast(float value, float amount, float pivot) noexcept;
    [[nodiscard]] static float overlay(float over, float under) noexcept;
    [[nodiscard]] static float dot(const Texel& first, const Texel& second, std::size_t lanes) noexcept;
    [[nodiscard]] static Texel blend(const Texel& made, const Texel& under, float share) noexcept;
    [[nodiscard]] static Texel toHsv(const Texel& color) noexcept;
    [[nodiscard]] static Texel fromHsv(const Texel& color) noexcept;
    [[nodiscard]] static Texel adjustHsv(const Texel& color, float hue, float saturation, float value) noexcept;
    [[nodiscard]] static Texel saturate(const Texel& color, float amount, const Texel& weights) noexcept;
    [[nodiscard]] static Texel correctColor(const Texels& in) noexcept;
    [[nodiscard]] static Texel coverDisjoint(const Texel& over, const Texel& under) noexcept;
    [[nodiscard]] static Texel pickRamp(const Texels& in) noexcept;
    [[nodiscard]] static Texel pickRampPart(const Texels& in) noexcept;
    [[nodiscard]] static Texel place(const Texels& in) noexcept;
    [[nodiscard]] static math::Vec2 rotate(math::Vec2 point, float degrees) noexcept;
    [[nodiscard]] static Texel rotate(const Texel& point, float degrees, const Texel& axis) noexcept;
    [[nodiscard]] static Texel refract(const Texels& in) noexcept;
    [[nodiscard]] static float randomize(float value, float seed) noexcept;
    [[nodiscard]] static Texel randomizeColor(const Texels& in) noexcept;

    // The weights of the red, the green and the blue in the light of a color, which the nodes read by default.
    static constexpr Texel kLightWeights{0.2722287F, 0.6740818F, 0.0536895F, 0.0F};
};

} // namespace haylen::procedural3d
