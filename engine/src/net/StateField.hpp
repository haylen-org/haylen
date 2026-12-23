#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

#include "haylen/core/Variant.hpp"
#include "haylen/net/StateSchema.hpp"
#include "net/BitReader.hpp"
#include "net/BitWriter.hpp"

namespace haylen::net {

// Turns the values of one field into the whole numbers that travel and back. A field always takes the same count of words of 32 bits, so the values of an object lie in one block that copies, compares and keeps a history without a type. A word that changed little travels as its small difference to the word that the other side has, in a quarter or a half of its bits.
class StateField final {
  public:
    // Takes a field that `StateSchema::add` accepted, and the name of its type for the messages.
    StateField(const StateSchema::Field& field, const std::string& type);

    [[nodiscard]] std::size_t getWordCount() const noexcept {
        return wordCount;
    }

    // The most bits that `encode` writes.
    [[nodiscard]] std::size_t getMaxBits() const noexcept;

    // Writes the words of a value, rounded to the precision. Throws `std::invalid_argument` for a value of another kind or out of the range.
    void quantize(const core::Variant& value, std::span<std::uint32_t> words) const;
    void quantizeInitial(std::span<std::uint32_t> words) const;

    [[nodiscard]] core::Variant restore(std::span<const std::uint32_t> words) const;

    // The value between two values, or past the second one for a share above 1, which stays in the range of the field.
    [[nodiscard]] core::Variant blend(std::span<const std::uint32_t> from, std::span<const std::uint32_t> to, double share) const;
    void blend(std::span<const std::uint32_t> from, std::span<const std::uint32_t> to, double share, std::span<std::uint32_t> words) const;

    // Whether the value jumps between the two instead of passing through what lies between them.
    [[nodiscard]] bool isSnap(std::span<const std::uint32_t> from, std::span<const std::uint32_t> to) const;

    void encode(BitWriter& writer, std::span<const std::uint32_t> words, std::span<const std::uint32_t> baseline) const;

    // Reads the words that `encode` wrote against the same baseline. Throws the failure `Failure::Code::BadData` for a word that no value of the field has, besides words that the caller only passes over because it does not know their baseline.
    void decode(BitReader& reader, std::span<const std::uint32_t> baseline, std::span<std::uint32_t> words, bool known) const;

    // The place of a vector field, whose `z` is 0 in 2D.
    [[nodiscard]] math::Vec3 getPlace(std::span<const std::uint32_t> words) const;

  private:
    using Kind = StateSchema::FieldKind;
    using Numbers = std::array<double, 4>;

    // How the words hold the numbers: as steps from the smallest value, as steps from zero with a sign, or as the bits of a float.
    enum class Form : std::uint8_t { Range, Grid, Float };

    // The most bits of a word that travels whole, without the two bits that tell how much of it changed.
    static constexpr unsigned kWholeBits = 4;
    static constexpr unsigned kTextSizeBits = 8;

    // The largest size of a component of a rotation that is not the largest one, half the square root of 2.
    static constexpr double kRotationLimit = 0.70710678118654757;
    static constexpr double kRotationPrecision = 0.002;

    // The step of a component for each radian of precision, which keeps the turn between a rotation and its rounded form within the precision when every component is rounded by half a step.
    static constexpr double kRotationStep = 0.28;

    [[nodiscard]] static std::size_t countComponents(Kind kind) noexcept;
    void setRange(double smallest, double largest, double precision);

    void checkKind(const core::Variant& value) const;
    [[nodiscard]] static Numbers toNumbers(const core::Variant& value, Kind kind);
    [[nodiscard]] core::Variant toVariant(const Numbers& numbers) const;
    [[nodiscard]] Numbers restoreNumbers(std::span<const std::uint32_t> words) const;
    [[nodiscard]] Numbers blendNumbers(std::span<const std::uint32_t> from, std::span<const std::uint32_t> to, double share) const;
    [[nodiscard]] math::Quat blendRotation(std::span<const std::uint32_t> from, std::span<const std::uint32_t> to, double share) const;

    [[nodiscard]] std::uint32_t quantizeNumber(double number) const;
    [[nodiscard]] double restoreNumber(std::uint32_t word) const noexcept;
    void quantizeRotation(math::Quat rotation, std::span<std::uint32_t> words) const;
    [[nodiscard]] math::Quat restoreRotation(std::span<const std::uint32_t> words) const;
    void quantizeText(const std::string& text, std::span<std::uint32_t> words) const;
    [[nodiscard]] std::string restoreText(std::span<const std::uint32_t> words) const;

    void encodeWord(BitWriter& writer, std::uint32_t word, std::uint32_t base) const;
    [[nodiscard]] std::uint32_t decodeWord(BitReader& reader, std::uint32_t base, bool known) const;
    [[nodiscard]] std::uint32_t getMask() const noexcept {
        return bits == 32 ? ~0U : (1U << bits) - 1U;
    }

    [[noreturn]] void refuse(const std::string& reason) const;

    std::string name;
    std::string typeName;
    Kind kind;
    Form form = Form::Range;
    std::size_t wordCount = 0;
    std::size_t maxSize = 0;
    unsigned bits = 32;
    double minimum = 0.0;
    double maximum = 0.0;
    double step = 1.0;
    std::uint32_t largest = 0;
    double snapDistance = 0.0;
    core::Variant initial;
};

} // namespace haylen::net
