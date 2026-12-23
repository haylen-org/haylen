#include "net/StateLayout.hpp"

#include <algorithm>
#include <numeric>

namespace haylen::net {

StateLayout::StateLayout(const StateSchema::Type& type) : definition(type) {
    fields.reserve(type.fields.size());
    offsets.reserve(type.fields.size());
    std::size_t words = 0;
    for (std::size_t index = 0; index < type.fields.size(); ++index) {
        const StateSchema::Field& field = type.fields[index];
        const Fields bit = Fields{1} << index;
        all |= bit;
        ownerWritten |= field.writer == StateSchema::Writer::Owner ? bit : 0;
        ownerOnly |= field.audience == StateSchema::Audience::Owner ? bit : 0;
        othersOnly |= field.audience == StateSchema::Audience::Others ? bit : 0;
        interpolated |= field.interpolate ? bit : 0;
        notified |= field.notify ? bit : 0;

        offsets.push_back(words);
        words += fields.emplace_back(field, type.name).getWordCount();
    }

    initial.resize(words);
    for (std::size_t index = 0; index < fields.size(); ++index) {
        fields[index].quantizeInitial(select(std::span(initial), index));
    }

    position = StateSchema::findField(definition, definition.position);
}

StateLayout::Fields StateLayout::getSent(bool owner, bool whole) const noexcept {
    if (!owner) {
        return all & ~ownerOnly;
    }

    return whole ? all & ~othersOnly : all & ~othersOnly & ~ownerWritten;
}

std::optional<math::Vec3> StateLayout::getPlace(std::span<const std::uint32_t> words) const {
    return position ? std::optional(fields[*position].getPlace(select(words, *position))) : std::nullopt;
}

bool StateLayout::isDifferent(std::span<const std::uint32_t> words, std::span<const std::uint32_t> baseline, Fields set) const noexcept {
    for (std::size_t index = 0; index < fields.size(); ++index) {
        if (holds(set, index) && !std::ranges::equal(select(words, index), select(baseline, index))) {
            return true;
        }
    }

    return false;
}

std::size_t StateLayout::getMaxBits() const noexcept {
    return std::accumulate(fields.begin(), fields.end(), fields.size(), [](std::size_t sum, const StateField& field) { return sum + field.getMaxBits(); });
}

void StateLayout::encode(BitWriter& writer, std::span<const std::uint32_t> words, std::span<const std::uint32_t> baseline, Fields set) const {
    for (std::size_t index = 0; index < fields.size(); ++index) {
        if (!holds(set, index)) {
            continue;
        }

        const std::span<const std::uint32_t> now = select(words, index);
        const std::span<const std::uint32_t> before = select(baseline, index);
        const bool changed = !std::ranges::equal(now, before);
        writer.writeFlag(changed);
        if (changed) {
            fields[index].encode(writer, now, before);
        }
    }
}

void StateLayout::decode(BitReader& reader, std::span<const std::uint32_t> baseline, std::span<std::uint32_t> words, Fields set, bool known) const {
    for (std::size_t index = 0; index < fields.size(); ++index) {
        if (holds(set, index) && reader.readFlag()) {
            fields[index].decode(reader, select(baseline, index), select(words, index), known);
        }
    }
}

} // namespace haylen::net
