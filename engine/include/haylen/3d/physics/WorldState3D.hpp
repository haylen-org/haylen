#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include "haylen/physics/StateBytes.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;

// The state of a 3D physics world at one moment, as `PhysicsWorld3D::save` writes it, which an app keeps in memory to step back for network rollback, to replay a run or to start tests from. It is a snapshot for rollback, exact to the bit, whose contents stay private to the worlds of the process, so it is never written to a file or sent: peers send their inputs and compare the state hashes of their worlds instead. Only a world that holds the same bodies, soft bodies, joints and helpers, made in the same order, takes it back.
class WorldState3D final {
  public:
    // Appends what the world and its helpers keep to a state: values as their bytes, and what never changes once it is made, such as a shape, as a share of it.
    class Writer final {
      public:
        explicit Writer(WorldState3D& target) noexcept : state(target) {}

        template <typename Value> void write(const Value& value) {
            physics::StateBytes::write(state.values, value);
        }
        template <typename Value> void writeList(std::span<const Value> list) {
            physics::StateBytes::writeList(state.values, list);
        }
        template <typename Object> void share(const std::shared_ptr<const Object>& object) {
            state.objects.push_back(object);
        }

      private:
        WorldState3D& state;
    };

    // Reads what a writer appended in the same order and types. Every read returns false once the state ends first.
    class Reader final {
      public:
        explicit Reader(const WorldState3D& source) noexcept : values(source.values), objects(source.objects) {}

        template <typename Value> [[nodiscard]] bool read(Value& value) {
            return physics::StateBytes::read(values, value);
        }
        template <typename Value> [[nodiscard]] bool readList(std::vector<Value>& list) {
            return physics::StateBytes::readList(values, list);
        }
        template <typename Object> [[nodiscard]] bool take(std::shared_ptr<const Object>& object) {
            if (objects.empty()) {
                return false;
            }

            object = std::static_pointer_cast<const Object>(objects.front());
            objects = objects.subspan(1);
            return true;
        }

        [[nodiscard]] bool isAtEnd() const noexcept {
            return values.empty() && objects.empty();
        }

      private:
        std::span<const std::byte> values;
        std::span<const std::shared_ptr<const void>> objects;
    };

    // Whether a world saved into the state.
    [[nodiscard]] bool isSaved() const noexcept {
        return saved;
    }

  private:
    friend class PhysicsWorld3D;

    bool saved = false;
    std::uint64_t layout = 0;

    // The bytes of the simulation, and what the world and its helpers keep beside it.
    std::vector<std::byte> simulation;
    std::vector<std::byte> values;
    std::vector<std::shared_ptr<const void>> objects;
};

} // namespace haylen::physics3d
