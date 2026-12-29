// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `870d7f3758d57465a4b6eaa6a8cb14250591830865ceebff60562728a4ede016`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The client of the interface `haylen.physics2d.ContactFilter2D`, which calls the table of its provider. Takes part in the contacts of a simulation on the threads of its step, many at once, as the contact listeners of a world do: it tells whether two bodies whose filters collide may touch and changes the material of a contact that begins or continues.
class ContactFilter2DClient final {
  public:
    // A point where two bodies touch.
    struct ContactPoint {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_CONTACT_FILTER2D_CONTACT_POINT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.ContactFilter2D.ContactPoint";

        haylen::math::Vec2 point{};
        float separation{};
        float normalImpulse{};
        float tangentImpulse{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DContactFilter2DContactPoint toC(const ContactPoint& value) noexcept {
            HaylenPhysics2DContactFilter2DContactPoint result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.separation = value.separation;
            result.normalImpulse = value.normalImpulse;
            result.tangentImpulse = value.tangentImpulse;
            return result;
        }
        [[nodiscard]] static ContactPoint fromC(const HaylenPhysics2DContactFilter2DContactPoint& value) noexcept {
            ContactPoint result;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.separation = value.separation;
            result.normalImpulse = value.normalImpulse;
            result.tangentImpulse = value.tangentImpulse;
            result.next = value.header.next;
            return result;
        }
    };

    // A contact of two bodies, whose handles are 0 for a part that is gone. An event of a sensor names the sensor first and the visitor second, without points, and an event of one body names it first.
    struct Contact {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_CONTACT_FILTER2D_CONTACT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.ContactFilter2D.Contact";

        HaylenHandle first{};
        HaylenHandle second{};
        bool hasFirstChild{};
        std::uint32_t firstChild{};
        bool hasSecondChild{};
        std::uint32_t secondChild{};
        haylen::math::Vec2 normal{};
        float speed{};
        std::span<const HaylenPhysics2DContactFilter2DContactPoint> points{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DContactFilter2DContact toC(const Contact& value) noexcept {
            HaylenPhysics2DContactFilter2DContact result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.first = value.first;
            result.second = value.second;
            result.hasFirstChild = value.hasFirstChild;
            result.firstChild = value.firstChild;
            result.hasSecondChild = value.hasSecondChild;
            result.secondChild = value.secondChild;
            result.normal = haylen::core::ContractValues::toC(value.normal);
            result.speed = value.speed;
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            return result;
        }
        [[nodiscard]] static Contact fromC(const HaylenPhysics2DContactFilter2DContact& value) noexcept {
            Contact result;
            result.first = value.first;
            result.second = value.second;
            result.hasFirstChild = value.hasFirstChild;
            result.firstChild = value.firstChild;
            result.hasSecondChild = value.hasSecondChild;
            result.secondChild = value.secondChild;
            result.normal = haylen::core::ContractValues::fromC(value.normal);
            result.speed = value.speed;
            result.points = value.pointsCount == 0 ? std::span<const HaylenPhysics2DContactFilter2DContactPoint>() : std::span<const HaylenPhysics2DContactFilter2DContactPoint>(value.points, value.pointsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // The friction and restitution of one contact, which start as the bodies combine their own.
    struct ContactMaterial {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_CONTACT_FILTER2D_CONTACT_MATERIAL_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.ContactFilter2D.ContactMaterial";

        float friction{};
        float restitution{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DContactFilter2DContactMaterial toC(const ContactMaterial& value) noexcept {
            HaylenPhysics2DContactFilter2DContactMaterial result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.friction = value.friction;
            result.restitution = value.restitution;
            return result;
        }
        [[nodiscard]] static ContactMaterial fromC(const HaylenPhysics2DContactFilter2DContactMaterial& value) noexcept {
            ContactMaterial result;
            result.friction = value.friction;
            result.restitution = value.restitution;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics2d.ContactFilter2D";

    ContactFilter2DClient() = default;
    explicit ContactFilter2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics2DContactFilter2DTable*>(object.table)), self(object.self) {}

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

    [[nodiscard]] ContactFilter2DClient::ContactMaterial adjust(const ContactFilter2DClient::Contact& contact, const ContactFilter2DClient::ContactMaterial& material) const {
        const HaylenPhysics2DContactFilter2DContact contactValue = ContactFilter2DClient::Contact::toC(contact);
        const HaylenPhysics2DContactFilter2DContactMaterial materialValue = ContactFilter2DClient::ContactMaterial::toC(material);
        HaylenPhysics2DContactFilter2DContactMaterial result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->adjust(self, &contactValue, &materialValue, &result, failure.getError());
        failure.check(code, kName, "adjust");
        return ContactFilter2DClient::ContactMaterial::fromC(result);
    }

  private:
    const HaylenPhysics2DContactFilter2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics2d
