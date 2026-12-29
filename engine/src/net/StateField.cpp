#include "net/StateField.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>

#include "haylen/math/Quat.hpp"

namespace haylen::net {

StateField::StateField(const StateSchema::Field& field, const std::string& type) : name(field.name), typeName(type), kind(field.kind), snapDistance(field.snapDistance) {
    wordCount = countComponents(kind);
    switch (kind) {
    case Kind::Boolean:
        setRange(0.0, 1.0, 1.0);
        break;
    case Kind::Integer:
        setRange(field.min.value_or(std::numeric_limits<std::int32_t>::min()), field.max.value_or(std::numeric_limits<std::int32_t>::max()), 1.0);
        break;
    case Kind::Quat:
        setRange(-kRotationLimit, kRotationLimit, field.precision.value_or(kRotationPrecision) * kRotationStep);
        break;
    case Kind::Color:
        setRange(field.min.value_or(0.0), field.max.value_or(1.0), field.precision.value_or((field.max.value_or(1.0) - field.min.value_or(0.0)) / 255.0));
        break;
    case Kind::String:
        maxSize = field.maxSize;
        wordCount = 1 + ((maxSize + 3) / 4);
        break;
    default:
        if (field.min) {
            setRange(*field.min, *field.max, field.precision.value_or((*field.max - *field.min) / 65534.0));
        } else {
            form = field.precision ? Form::Grid : Form::Float;
            step = field.precision.value_or(1.0);
            maximum = field.precision ? static_cast<double>(std::numeric_limits<std::int32_t>::max()) * step : static_cast<double>(std::numeric_limits<float>::max());
            minimum = -maximum;
        }

        break;
    }

    if (field.initial) {
        initial = *field.initial;
        return;
    }

    // A range without zero starts at its end closest to zero.
    const double start = form == Form::Range ? std::clamp(0.0, minimum, maximum) : 0.0;
    initial = kind == Kind::Color ? core::Variant::fromColor(math::Color::white()) : toVariant({start, start, start, 1.0});
    if (kind == Kind::Color && (minimum > 1.0 || maximum < 1.0)) {
        initial = toVariant({maximum, maximum, maximum, maximum});
    }
}

std::size_t StateField::countComponents(Kind kind) noexcept {
    switch (kind) {
    case Kind::Vec2:
        return 2;
    case Kind::Vec3:
        return 3;
    case Kind::Quat:
    case Kind::Color:
        return 4;
    default:
        return 1;
    }
}

void StateField::setRange(double smallest, double top, double precision) {
    form = Form::Range;
    minimum = smallest;
    maximum = top;

    // The step shrinks a little so both ends of the range are exact.
    double count = std::max(1.0, std::ceil(((top - smallest) / precision) - 1e-9));

    // A range that lies evenly around zero takes an even count, so it holds zero itself, such as the speed of an object that stopped.
    if (smallest == -top) {
        count = 2.0 * std::ceil(count / 2.0);
    }

    step = (top - smallest) / count;
    largest = static_cast<std::uint32_t>(count);
    bits = static_cast<unsigned>(std::bit_width(largest));
}

std::size_t StateField::getMaxBits() const noexcept {
    if (kind == Kind::String) {
        return kTextSizeBits + (maxSize * 8);
    }

    const std::size_t word = bits <= kWholeBits ? bits : bits + 2;
    return kind == Kind::Quat ? 2 + (3 * word) : wordCount * word;
}

void StateField::refuse(const std::string& reason) const {
    throw std::invalid_argument(std::format("The field \"{}\" of the type \"{}\" {}", name, typeName, reason));
}

StateField::Numbers StateField::toNumbers(const core::Variant& value, Kind kind) {
    switch (kind) {
    case Kind::Boolean:
        return {value.getBool() ? 1.0 : 0.0, 0.0, 0.0, 0.0};
    case Kind::Integer:
        return {static_cast<double>(value.getInteger()), 0.0, 0.0, 0.0};
    case Kind::Vec2: {
        const math::Vec2 vector = value.getVec2();
        return {vector.x, vector.y, 0.0, 0.0};
    }
    case Kind::Vec3: {
        const math::Vec3 vector = value.getVec3();
        return {vector.x, vector.y, vector.z, 0.0};
    }
    case Kind::Color: {
        const math::Color color = value.getColor();
        return {color.r, color.g, color.b, color.a};
    }
    default:
        return {value.getNumber(), 0.0, 0.0, 0.0};
    }
}

core::Variant StateField::toVariant(const Numbers& numbers) const {
    const auto x = static_cast<float>(numbers[0]);
    const auto y = static_cast<float>(numbers[1]);
    const auto z = static_cast<float>(numbers[2]);
    const auto w = static_cast<float>(numbers[3]);
    switch (kind) {
    case Kind::Boolean:
        return core::Variant::fromBool(numbers[0] != 0.0);
    case Kind::Integer:
        return core::Variant::fromInteger(static_cast<std::int64_t>(numbers[0]));
    case Kind::Number:
        return core::Variant::fromNumber(numbers[0]);
    case Kind::Vec2:
        return core::Variant::fromVec2({x, y});
    case Kind::Vec3:
        return core::Variant::fromVec3({x, y, z});
    case Kind::Quat:
        return core::Variant::fromQuat({0.0F, 0.0F, 0.0F, 1.0F});
    case Kind::Color:
        return core::Variant::fromColor({x, y, z, w});
    case Kind::String:
        break;
    }

    return core::Variant::fromString({});
}

std::uint32_t StateField::quantizeNumber(double number) const {
    if (!std::isfinite(number)) {
        refuse("takes finite values.");
    }

    constexpr double limit = std::numeric_limits<float>::max();
    const auto single = static_cast<float>(std::clamp(number, -limit, limit));
    if (form == Form::Float) {
        if (std::abs(number) > limit) {
            refuse(std::format("travels as a float of 32 bits, which cannot hold {}.", number));
        }

        // Both zeros are one value, so a change of the sign of zero never travels.
        return std::bit_cast<std::uint32_t>(single == 0.0F ? 0.0F : single);
    }

    if (form == Form::Grid) {
        const double steps = std::round(number / step);
        if (std::abs(steps) > static_cast<double>(std::numeric_limits<std::int32_t>::max())) {
            refuse(std::format("cannot hold {} with its precision of {}.", number, step));
        }

        return static_cast<std::uint32_t>(static_cast<std::int32_t>(steps));
    }

    // The floats of a vector round the ends of a range, so a value past an end that is the same float is that end.
    const bool rounded = kind != Kind::Integer && ((number < minimum && single == static_cast<float>(minimum)) || (number > maximum && single == static_cast<float>(maximum)));
    const double steps = std::round(((rounded ? std::clamp(number, minimum, maximum) : number) - minimum) / step);
    if (steps < 0.0 || steps > static_cast<double>(largest)) {
        refuse(std::format("takes values from {} to {}, and {} is not.", minimum, maximum, number));
    }

    return static_cast<std::uint32_t>(steps);
}

double StateField::restoreNumber(std::uint32_t word) const noexcept {
    switch (form) {
    case Form::Float:
        return std::bit_cast<float>(word);
    case Form::Grid:
        return static_cast<double>(static_cast<std::int32_t>(word)) * step;
    case Form::Range:
        break;
    }

    if (word == largest) {
        return maximum;
    }

    return largest % 2 == 0 && word == largest / 2 ? (minimum + maximum) / 2.0 : minimum + (static_cast<double>(word) * step);
}

// A rotation travels as the index of its largest component and the other three, since the four squares add up to one and a rotation and its opposite are the same turn.
void StateField::quantizeRotation(math::Quat rotation, std::span<std::uint32_t> words) const {
    const math::Quat unit = rotation.getNormalized();
    const std::array<double, 4> parts{unit.x, unit.y, unit.z, unit.w};
    std::size_t top = 0;
    for (std::size_t index = 1; index < parts.size(); ++index) {
        if (std::abs(parts[index]) > std::abs(parts[top])) {
            top = index;
        }
    }

    words[0] = static_cast<std::uint32_t>(top);
    const double sign = parts[top] < 0.0 ? -1.0 : 1.0;
    std::size_t next = 1;
    for (std::size_t index = 0; index < parts.size(); ++index) {
        if (index != top) {
            const double part = std::clamp(parts[index] * sign, minimum, maximum);
            words[next++] = quantizeNumber(part);
        }
    }
}

math::Quat StateField::restoreRotation(std::span<const std::uint32_t> words) const {
    std::array<double, 4> parts{};
    double squares = 0.0;
    std::size_t next = 1;
    for (std::size_t index = 0; index < parts.size(); ++index) {
        if (index != words[0]) {
            parts[index] = restoreNumber(words[next++]);
            squares += parts[index] * parts[index];
        }
    }

    parts[words[0]] = std::sqrt(std::max(0.0, 1.0 - squares));
    return math::Quat{static_cast<float>(parts[0]), static_cast<float>(parts[1]), static_cast<float>(parts[2]), static_cast<float>(parts[3])}.getNormalized();
}

void StateField::quantizeText(const std::string& text, std::span<std::uint32_t> words) const {
    if (text.size() > maxSize) {
        refuse(std::format("takes strings of up to {} bytes, and one of {} bytes is longer.", maxSize, text.size()));
    }

    std::ranges::fill(words, 0U);
    words[0] = static_cast<std::uint32_t>(text.size());
    for (std::size_t index = 0; index < text.size(); ++index) {
        words[1 + (index / 4)] |= static_cast<std::uint32_t>(static_cast<unsigned char>(text[index])) << (8 * (index % 4));
    }
}

std::string StateField::restoreText(std::span<const std::uint32_t> words) const {
    std::string text(words[0], '\0');
    for (std::size_t index = 0; index < text.size(); ++index) {
        text[index] = static_cast<char>((words[1 + (index / 4)] >> (8 * (index % 4))) & 0xFFU);
    }

    return text;
}

void StateField::checkKind(const core::Variant& value) const {
    const core::Variant::Kind given = value.getKind();
    const std::string_view expected = core::EnumNames<Kind>::name(kind);
    const bool numeric = kind == Kind::Integer || kind == Kind::Number;
    const bool taken = numeric ? given == core::Variant::Kind::Integer || given == core::Variant::Kind::Number : core::EnumNames<core::Variant::Kind>::name(given) == expected;
    if (!taken) {
        refuse(std::format("takes a value of the kind \"{}\", and got one of the kind \"{}\".", expected, core::EnumNames<core::Variant::Kind>::name(given)));
    }

    if (kind == Kind::Integer && given == core::Variant::Kind::Number && value.getNumber() != std::trunc(value.getNumber())) {
        refuse(std::format("takes integers, and {} is not.", value.getNumber()));
    }
}

void StateField::quantize(const core::Variant& value, std::span<std::uint32_t> words) const {
    checkKind(value);
    if (kind == Kind::Quat) {
        quantizeRotation(value.getQuat(), words);
        return;
    }

    if (kind == Kind::String) {
        quantizeText(value.getString(), words);
        return;
    }

    const Numbers numbers = toNumbers(value, kind);
    std::array<std::uint32_t, 4> quantized{};
    for (std::size_t index = 0; index < wordCount; ++index) {
        quantized[index] = quantizeNumber(numbers[index]);
    }

    std::copy_n(quantized.begin(), wordCount, words.begin());
}

void StateField::quantizeInitial(std::span<std::uint32_t> words) const {
    quantize(initial, words);
}

StateField::Numbers StateField::restoreNumbers(std::span<const std::uint32_t> words) const {
    Numbers numbers{};
    for (std::size_t index = 0; index < wordCount; ++index) {
        numbers[index] = restoreNumber(words[index]);
    }

    return numbers;
}

core::Variant StateField::restore(std::span<const std::uint32_t> words) const {
    if (kind == Kind::Quat) {
        return core::Variant::fromQuat(restoreRotation(words));
    }

    return kind == Kind::String ? core::Variant::fromString(restoreText(words)) : toVariant(restoreNumbers(words));
}

math::Quat StateField::blendRotation(std::span<const std::uint32_t> from, std::span<const std::uint32_t> to, double share) const {
    return math::Quat::slerp(restoreRotation(from), restoreRotation(to), static_cast<float>(share));
}

StateField::Numbers StateField::blendNumbers(std::span<const std::uint32_t> from, std::span<const std::uint32_t> to, double share) const {
    const Numbers first = restoreNumbers(from);
    const Numbers second = restoreNumbers(to);
    Numbers blended{};
    for (std::size_t index = 0; index < wordCount; ++index) {
        blended[index] = std::clamp(first[index] + ((second[index] - first[index]) * share), minimum, maximum);
    }

    return blended;
}

core::Variant StateField::blend(std::span<const std::uint32_t> from, std::span<const std::uint32_t> to, double share) const {
    return kind == Kind::Quat ? core::Variant::fromQuat(blendRotation(from, to, share)) : toVariant(blendNumbers(from, to, share));
}

void StateField::blend(std::span<const std::uint32_t> from, std::span<const std::uint32_t> to, double share, std::span<std::uint32_t> words) const {
    if (kind == Kind::Quat) {
        quantizeRotation(blendRotation(from, to, share), words);
        return;
    }

    const Numbers blended = blendNumbers(from, to, share);
    for (std::size_t index = 0; index < wordCount; ++index) {
        words[index] = quantizeNumber(blended[index]);
    }
}

bool StateField::isSnap(std::span<const std::uint32_t> from, std::span<const std::uint32_t> to) const {
    if (snapDistance <= 0.0) {
        return false;
    }

    if (kind == Kind::Quat) {
        return math::Quat::angleBetween(restoreRotation(from), restoreRotation(to)) > snapDistance;
    }

    const Numbers first = restoreNumbers(from);
    const Numbers second = restoreNumbers(to);
    double squares = 0.0;
    for (std::size_t index = 0; index < wordCount; ++index) {
        const double change = second[index] - first[index];
        squares += change * change;
    }

    return squares > snapDistance * snapDistance;
}

math::Vec3 StateField::getPlace(std::span<const std::uint32_t> words) const {
    const Numbers numbers = restoreNumbers(words);
    return {static_cast<float>(numbers[0]), static_cast<float>(numbers[1]), static_cast<float>(numbers[2])};
}

void StateField::encodeWord(BitWriter& writer, std::uint32_t word, std::uint32_t base) const {
    if (bits <= kWholeBits) {
        writer.write(word, bits);
        return;
    }

    // The difference wraps around the bits of the word, and its sign moves to the lowest bit, so a small change in either direction has few bits.
    const std::uint32_t mask = getMask();
    const std::uint32_t difference = (word - base) & mask;
    const bool negative = difference > (mask >> 1U);
    const std::uint32_t folded = negative ? (((~difference) & mask) << 1U) | 1U : difference << 1U;
    const auto width = static_cast<unsigned>(std::bit_width(folded));
    const unsigned small = (bits + 3) / 4;
    const unsigned medium = (bits + 1) / 2;
    if (width == 0) {
        writer.write(0, 2);
    } else if (width <= small) {
        writer.write(1, 2);
        writer.write(folded, small);
    } else if (width <= medium) {
        writer.write(2, 2);
        writer.write(folded, medium);
    } else {
        writer.write(3, 2);
        writer.write(word, bits);
    }
}

std::uint32_t StateField::decodeWord(BitReader& reader, std::uint32_t base, bool known) const {
    std::uint32_t word = base;
    const std::uint32_t change = bits <= kWholeBits ? 3U : reader.read(2);
    if (change == 3) {
        word = reader.read(bits);
    } else if (change != 0) {
        const std::uint32_t folded = reader.read(change == 1 ? (bits + 3) / 4 : (bits + 1) / 2);
        const std::uint32_t difference = (folded & 1U) != 0 ? ~(folded >> 1U) : folded >> 1U;
        word = (base + difference) & getMask();
    }

    const bool valid = form == Form::Float ? std::isfinite(std::bit_cast<float>(word)) : form == Form::Grid || word <= largest;
    if (known && !valid) {
        BitReader::throwDamaged();
    }

    return word;
}

void StateField::encode(BitWriter& writer, std::span<const std::uint32_t> words, std::span<const std::uint32_t> baseline) const {
    if (kind == Kind::String) {
        writer.write(words[0], kTextSizeBits);
        for (std::size_t index = 0; index < words[0]; ++index) {
            writer.write((words[1 + (index / 4)] >> (8 * (index % 4))) & 0xFFU, 8);
        }

        return;
    }

    std::size_t first = 0;
    if (kind == Kind::Quat) {
        writer.write(words[0], 2);
        first = 1;
    }

    for (std::size_t index = first; index < wordCount; ++index) {
        encodeWord(writer, words[index], baseline[index]);
    }
}

void StateField::decode(BitReader& reader, std::span<const std::uint32_t> baseline, std::span<std::uint32_t> words, bool known) const {
    if (kind == Kind::String) {
        const std::uint32_t size = reader.read(kTextSizeBits);
        if (size > maxSize) {
            BitReader::throwDamaged();
        }

        std::ranges::fill(words, 0U);
        words[0] = size;
        for (std::size_t index = 0; index < size; ++index) {
            words[1 + (index / 4)] |= reader.read(8) << (8 * (index % 4));
        }

        return;
    }

    std::size_t first = 0;
    if (kind == Kind::Quat) {
        words[0] = reader.read(2);
        first = 1;
    }

    for (std::size_t index = first; index < wordCount; ++index) {
        words[index] = decodeWord(reader, baseline[index], known);
    }
}

} // namespace haylen::net
