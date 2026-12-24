#pragma once

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/Lifetime.hpp"
#include "haylen/core/OwnedEntries.hpp"
#include "haylen/core/SnapshotPartClient.hpp"
#include "haylen/core/StatePart.hpp"

namespace haylen::core {

// The parts that a service of the contract makes of its objects for the snapshots of plugins, such as the worlds of 2D physics, whose class saves its state as `core::StatePart` asks for. Each part stays until its owner ends or the service stops.
template <typename Subject> class StateParts final {
  public:
    // The word names an object in the sentence of a part whose object is gone, such as `physics world`.
    explicit StateParts(std::string_view objectWord) noexcept : word(objectWord) {}

    // Makes the part of an object that lives elsewhere, which the part never keeps alive.
    [[nodiscard]] SnapshotPartClient watch(const std::shared_ptr<Subject>& subject, const Lifetime& owner) {
        return add(std::make_shared<Part>(word, subject, nullptr), owner);
    }

    // Makes the part of a handle that finds its object by itself, such as an animator, which the part keeps a copy of.
    [[nodiscard]] SnapshotPartClient keep(Subject handle, const Lifetime& owner) {
        const auto kept = std::make_shared<Subject>(std::move(handle));
        return add(std::make_shared<Part>(word, kept, kept), owner);
    }

    void clear() {
        parts.clear();
    }

  private:
    class Part final : public SnapshotPartProvider {
      public:
        Part(std::string_view objectWord, const std::shared_ptr<Subject>& object, std::shared_ptr<Subject> held) : word(objectWord), subject(object), kept(std::move(held)), states(*object) {}

        std::uint64_t save(std::uint64_t step) override {
            const std::shared_ptr<Subject> alive = require();
            return states.save(step);
        }

        void restore(std::uint64_t step) override {
            const std::shared_ptr<Subject> alive = require();
            states.restore(step);
        }

        void discard(std::uint64_t before) noexcept override {
            states.discard(before);
        }

      private:
        // Returns the object, which lives while its state is copied.
        [[nodiscard]] std::shared_ptr<Subject> require() const {
            std::shared_ptr<Subject> alive = subject.lock();
            if (alive == nullptr) {
                throw std::runtime_error("The " + std::string(word) + " of a part of the snapshots ended. Remove its part when it ends.");
            }

            return alive;
        }

        std::string_view word;
        std::weak_ptr<Subject> subject;
        std::shared_ptr<Subject> kept;
        StatePart<Subject> states;
    };

    [[nodiscard]] SnapshotPartClient add(std::shared_ptr<Part> part, const Lifetime& owner) {
        const SnapshotPartClient client = part->getClient();
        static_cast<void>(parts.add(std::move(part), owner));
        return client;
    }

    std::string_view word;
    OwnedEntries<std::shared_ptr<Part>> parts{[](const std::shared_ptr<Part>&) {}};
};

} // namespace haylen::core
