// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `e94b466fb6b7657f8dbdb27d56eaec81785d217a31a19598bb09f28abe536f66`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/physics/ContactFilter3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics3d {

// The base of an implementation of `haylen.physics3d.ContactFilter3D`, whose object fills the table of the contract with the functions of the class.
class ContactFilter3DProvider {
  public:
    virtual ~ContactFilter3DProvider() = default;

    ContactFilter3DProvider(const ContactFilter3DProvider&) = delete;
    ContactFilter3DProvider& operator=(const ContactFilter3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ContactFilter3DClient getClient() noexcept {
        return ContactFilter3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ContactFilter3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ContactFilter3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool validate(HaylenHandle first, HaylenHandle second) noexcept = 0;
    [[nodiscard]] virtual ContactFilter3DClient::ContactMaterial adjust(const ContactFilter3DClient::Contact& contact, const ContactFilter3DClient::ContactMaterial& material) = 0;

  protected:
    ContactFilter3DProvider() = default;

  private:
    static bool validateEntry(void* self, HaylenHandle first, HaylenHandle second) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<ContactFilter3DProvider*>(self)->validate(first, second); });
    }

    static HaylenResult adjustEntry(void* self, const HaylenPhysics3DContactFilter3DContact* contact, const HaylenPhysics3DContactFilter3DContactMaterial* material, HaylenPhysics3DContactFilter3DContactMaterial* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, ContactFilter3DClient::kName, "adjust", {{contact == nullptr ? nullptr : &contact->header, HAYLEN_PHYSICS3D_CONTACT_FILTER3D_CONTACT_TYPE, "haylen.physics3d.ContactFilter3D.Contact"}, {material == nullptr ? nullptr : &material->header, HAYLEN_PHYSICS3D_CONTACT_FILTER3D_CONTACT_MATERIAL_TYPE, "haylen.physics3d.ContactFilter3D.ContactMaterial"}}}, [&] {
            haylen::core::ContractChain::requireKnown(contact->header.next, static_cast<ContactFilter3DProvider*>(self)->getKnownChains(), ContactFilter3DClient::kName, "adjust");
            haylen::core::ContractChain::requireKnown(material->header.next, static_cast<ContactFilter3DProvider*>(self)->getKnownChains(), ContactFilter3DClient::kName, "adjust");
            *result = ContactFilter3DClient::ContactMaterial::toC(static_cast<ContactFilter3DProvider*>(self)->adjust(ContactFilter3DClient::Contact::fromC(*contact), ContactFilter3DClient::ContactMaterial::fromC(*material)));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPhysics3DContactFilter3DTable& getTable() noexcept {
        static constexpr HaylenPhysics3DContactFilter3DTable table{.validate = &ContactFilter3DProvider::validateEntry, .adjust = &ContactFilter3DProvider::adjustEntry};
        return table;
    }
};

} // namespace haylen::physics3d
