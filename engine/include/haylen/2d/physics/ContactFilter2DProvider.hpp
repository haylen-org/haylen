// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `81ba610b51f430f8359158f240f62ac363d89dd07c71007107d560f9c71d6d2a`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/physics/ContactFilter2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics2d {

// The base of an implementation of `haylen.physics2d.ContactFilter2D`, whose object fills the table of the contract with the functions of the class.
class ContactFilter2DProvider {
  public:
    virtual ~ContactFilter2DProvider() = default;

    ContactFilter2DProvider(const ContactFilter2DProvider&) = delete;
    ContactFilter2DProvider& operator=(const ContactFilter2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ContactFilter2DClient getClient() noexcept {
        return ContactFilter2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ContactFilter2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ContactFilter2DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool validate(HaylenHandle first, HaylenHandle second) noexcept = 0;
    [[nodiscard]] virtual ContactFilter2DClient::ContactMaterial adjust(const ContactFilter2DClient::Contact& contact, const ContactFilter2DClient::ContactMaterial& material) = 0;

  protected:
    ContactFilter2DProvider() = default;

  private:
    static bool validateEntry(void* self, HaylenHandle first, HaylenHandle second) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<ContactFilter2DProvider*>(self)->validate(first, second); });
    }

    static HaylenResult adjustEntry(void* self, const HaylenPhysics2DContactFilter2DContact* contact, const HaylenPhysics2DContactFilter2DContactMaterial* material, HaylenPhysics2DContactFilter2DContactMaterial* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, ContactFilter2DClient::kName, "adjust", {{contact == nullptr ? nullptr : &contact->header, HAYLEN_PHYSICS2D_CONTACT_FILTER2D_CONTACT_TYPE, "haylen.physics2d.ContactFilter2D.Contact"}, {material == nullptr ? nullptr : &material->header, HAYLEN_PHYSICS2D_CONTACT_FILTER2D_CONTACT_MATERIAL_TYPE, "haylen.physics2d.ContactFilter2D.ContactMaterial"}}}, [&] {
            haylen::core::ContractChain::requireKnown(contact->header.next, static_cast<ContactFilter2DProvider*>(self)->getKnownChains(), ContactFilter2DClient::kName, "adjust");
            haylen::core::ContractChain::requireKnown(material->header.next, static_cast<ContactFilter2DProvider*>(self)->getKnownChains(), ContactFilter2DClient::kName, "adjust");
            *result = ContactFilter2DClient::ContactMaterial::toC(static_cast<ContactFilter2DProvider*>(self)->adjust(ContactFilter2DClient::Contact::fromC(*contact), ContactFilter2DClient::ContactMaterial::fromC(*material)));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPhysics2DContactFilter2DTable& getTable() noexcept {
        static constexpr HaylenPhysics2DContactFilter2DTable table{.validate = &ContactFilter2DProvider::validateEntry, .adjust = &ContactFilter2DProvider::adjustEntry};
        return table;
    }
};

} // namespace haylen::physics2d
