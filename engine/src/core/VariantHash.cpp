#include "haylen/core/VariantHash.hpp"

#include <bit>
#include <cstddef>
#include <span>
#include <string>

namespace haylen::core {

void VariantHash::mix(Fnv1a<std::uint64_t>& hash, const Variant& value) {
    hash.mix(static_cast<std::uint64_t>(value.getKind()));
    switch (value.getKind()) {
    case Variant::Kind::Null:
    case Variant::Kind::Object:
        break;
    case Variant::Kind::Boolean:
        hash.mix(value.getBool() ? 1U : 0U);
        break;
    case Variant::Kind::Integer:
        hash.mix(static_cast<std::uint64_t>(value.getInteger()));
        break;
    case Variant::Kind::Number:
        hash.mix(std::bit_cast<std::uint64_t>(value.getNumber()));
        break;
    case Variant::Kind::String:
        hash.mix(static_cast<std::uint64_t>(value.getString().size()));
        hash.mix(value.getString());
        break;
    case Variant::Kind::Vec2:
        hash.mix(std::bit_cast<std::uint32_t>(value.getVec2().x));
        hash.mix(std::bit_cast<std::uint32_t>(value.getVec2().y));
        break;
    case Variant::Kind::Vec3:
        hash.mix(std::bit_cast<std::uint32_t>(value.getVec3().x));
        hash.mix(std::bit_cast<std::uint32_t>(value.getVec3().y));
        hash.mix(std::bit_cast<std::uint32_t>(value.getVec3().z));
        break;
    case Variant::Kind::Vec4:
        hash.mix(std::bit_cast<std::uint32_t>(value.getVec4().x));
        hash.mix(std::bit_cast<std::uint32_t>(value.getVec4().y));
        hash.mix(std::bit_cast<std::uint32_t>(value.getVec4().z));
        hash.mix(std::bit_cast<std::uint32_t>(value.getVec4().w));
        break;
    case Variant::Kind::Quat:
        hash.mix(std::bit_cast<std::uint32_t>(value.getQuat().x));
        hash.mix(std::bit_cast<std::uint32_t>(value.getQuat().y));
        hash.mix(std::bit_cast<std::uint32_t>(value.getQuat().z));
        hash.mix(std::bit_cast<std::uint32_t>(value.getQuat().w));
        break;
    case Variant::Kind::Color:
        hash.mix(std::bit_cast<std::uint32_t>(value.getColor().r));
        hash.mix(std::bit_cast<std::uint32_t>(value.getColor().g));
        hash.mix(std::bit_cast<std::uint32_t>(value.getColor().b));
        hash.mix(std::bit_cast<std::uint32_t>(value.getColor().a));
        break;
    case Variant::Kind::List: {
        const std::span<const Variant> items = value.getList();
        hash.mix(static_cast<std::uint64_t>(items.size()));
        for (const Variant& item : items) {
            mix(hash, item);
        }

        break;
    }
    case Variant::Kind::Map: {
        const std::span<const std::string> keys = value.getKeys();
        const std::span<const Variant> values = value.getValues();
        hash.mix(static_cast<std::uint64_t>(keys.size()));
        for (std::size_t place = 0; place < keys.size(); ++place) {
            hash.mix(static_cast<std::uint64_t>(keys[place].size()));
            hash.mix(keys[place]);
            mix(hash, values[place]);
        }

        break;
    }
    case Variant::Kind::Dvec3:
        hash.mix(std::bit_cast<std::uint64_t>(value.getDVec3().x));
        hash.mix(std::bit_cast<std::uint64_t>(value.getDVec3().y));
        hash.mix(std::bit_cast<std::uint64_t>(value.getDVec3().z));
        break;
    }
}

} // namespace haylen::core
