#pragma once

#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::physics {

// The place of a contact filter of a plugin among the contact listeners of a world of either dimension. The world calls it on the threads of its step, through the code of the library that simulates the bodies, so a filter that fails keeps the material of its contact and leaves the failure for the frame to log.
template <typename Types> class ContactFilterListener final : public Types::ContactListener {
  public:
    explicit ContactFilterListener(typename Types::ContactFilter client) noexcept : filter(client) {}

    [[nodiscard]] bool validate(const typename Types::Body& first, const typename Types::Body& second) override {
        return filter.validate(first.getId(), second.getId());
    }

    // The points of the contact cross from storage on the stack, so a contact allocates nothing on the threads of the step.
    void adjust(const typename Types::ContactEvent& contact, typename Types::ContactListener::Settings& settings) override {
        // clang-format off
        platform::BoundaryGuard::runRealtime("ContactFilter.adjust", [&] {
            typename Types::Convert::ContactPoints points{};
            settings = Types::Convert::fromContract(filter.adjust(Types::toContact(contact, points), Types::Convert::toContract(settings)));
        });
        // clang-format on
    }

  private:
    typename Types::ContactFilter filter;
};

} // namespace haylen::physics
