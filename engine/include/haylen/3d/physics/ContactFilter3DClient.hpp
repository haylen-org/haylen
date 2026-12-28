// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `d6750f75137e4195ab4707ee17ec452909ae05f62f7a77efb63782fc3172fc41`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The client of the interface `haylen.physics3d.ContactFilter3D`, which calls the table of its provider. Takes part in the contacts of a simulation on the threads of its step, many at once, as the contact listeners of a world do: it tells whether two bodies whose filters collide may touch and changes the material of a contact that begins or continues.
class ContactFilter3DClient final {
  public:
    // What happened to a contact or a body in a step.
    enum class ContactKind : std::uint32_t {
        ContactBegin,
        ContactPersist,
        ContactEnd,
        Hit,
        SensorBegin,
        SensorEnd,
        Wake,
        Sleep,
    };

    // A point where two bodies touch.
    struct ContactPoint {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_CONTACT_FILTER3D_CONTACT_POINT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.ContactFilter3D.ContactPoint";

        haylen::math::Vec3 point{};
        float separation{};
        float normalImpulse{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DContactFilter3DContactPoint toC(const ContactPoint& value) noexcept {
            HaylenPhysics3DContactFilter3DContactPoint result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.separation = value.separation;
            result.normalImpulse = value.normalImpulse;
            return result;
        }
        [[nodiscard]] static ContactPoint fromC(const HaylenPhysics3DContactFilter3DContactPoint& value) noexcept {
            ContactPoint result;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.separation = value.separation;
            result.normalImpulse = value.normalImpulse;
            result.next = value.header.next;
            return result;
        }
    };

    // A contact of two bodies, or an event of one body that names it first.
    struct Contact {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_CONTACT_FILTER3D_CONTACT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.ContactFilter3D.Contact";

        ContactFilter3DClient::ContactKind kind{};
        HaylenHandle first{};
        HaylenHandle second{};
        haylen::math::Vec3 normal{};
        float speed{};
        float tangentImpulse{};
        std::span<const HaylenPhysics3DContactFilter3DContactPoint> points{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DContactFilter3DContact toC(const Contact& value) noexcept {
            HaylenPhysics3DContactFilter3DContact result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.first = value.first;
            result.second = value.second;
            result.normal = haylen::core::ContractValues::toC(value.normal);
            result.speed = value.speed;
            result.tangentImpulse = value.tangentImpulse;
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            return result;
        }
        [[nodiscard]] static Contact fromC(const HaylenPhysics3DContactFilter3DContact& value) noexcept {
            Contact result;
            result.kind = static_cast<ContactFilter3DClient::ContactKind>(value.kind);
            result.first = value.first;
            result.second = value.second;
            result.normal = haylen::core::ContractValues::fromC(value.normal);
            result.speed = value.speed;
            result.tangentImpulse = value.tangentImpulse;
            result.points = value.pointsCount == 0 ? std::span<const HaylenPhysics3DContactFilter3DContactPoint>() : std::span<const HaylenPhysics3DContactFilter3DContactPoint>(value.points, value.pointsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // The friction and restitution of one contact.
    struct ContactMaterial {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_CONTACT_FILTER3D_CONTACT_MATERIAL_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.ContactFilter3D.ContactMaterial";

        float friction{};
        float restitution{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DContactFilter3DContactMaterial toC(const ContactMaterial& value) noexcept {
            HaylenPhysics3DContactFilter3DContactMaterial result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.friction = value.friction;
            result.restitution = value.restitution;
            return result;
        }
        [[nodiscard]] static ContactMaterial fromC(const HaylenPhysics3DContactFilter3DContactMaterial& value) noexcept {
            ContactMaterial result;
            result.friction = value.friction;
            result.restitution = value.restitution;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics3d.ContactFilter3D";

    ContactFilter3DClient() = default;
    explicit ContactFilter3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DContactFilter3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->validate == nullptr) {
            return "the function \"validate\"";
        }
        if (table->adjust == nullptr) {
            return "the function \"adjust\"";
        }
        return {};
    }

    [[nodiscard]] bool validate(HaylenHandle first, HaylenHandle second) const noexcept {
        return table->validate(self, first, second);
    }

    [[nodiscard]] ContactFilter3DClient::ContactMaterial adjust(const ContactFilter3DClient::Contact& contact, const ContactFilter3DClient::ContactMaterial& material) const {
        const HaylenPhysics3DContactFilter3DContact contactValue = ContactFilter3DClient::Contact::toC(contact);
        const HaylenPhysics3DContactFilter3DContactMaterial materialValue = ContactFilter3DClient::ContactMaterial::toC(material);
        HaylenPhysics3DContactFilter3DContactMaterial result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->adjust(self, &contactValue, &materialValue, &result, failure.getError());
        failure.check(code, kName, "adjust");
        return ContactFilter3DClient::ContactMaterial::fromC(result);
    }

  private:
    const HaylenPhysics3DContactFilter3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::ContactFilter3DClient::ContactKind> : EnumTable<haylen::physics3d::ContactFilter3DClient::ContactKind> {
    static constexpr std::array<Entry, 8> kNames{{{"contactBegin", Value::ContactBegin}, {"contactPersist", Value::ContactPersist}, {"contactEnd", Value::ContactEnd}, {"hit", Value::Hit}, {"sensorBegin", Value::SensorBegin}, {"sensorEnd", Value::SensorEnd}, {"wake", Value::Wake}, {"sleep", Value::Sleep}}};
};

} // namespace haylen::core
