#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/nodes/BehaviorTarget3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"

namespace haylen::test {

// A target of behavior graphs with the nodes, the properties and the animations that a test gives it, which keeps what the graph did to it in the order of the calls.
class RecordingBehaviorTarget final : public nodes3d::BehaviorTarget3D {
  public:
    struct Entry {
        std::string pointer;
        nodes3d::BehaviorValue3D value;
        bool writable = true;
        bool rotation = false;
    };

    struct Sent {
        std::size_t event = 0;
        std::vector<nodes3d::BehaviorValue3D> values;
    };

    [[nodiscard]] std::optional<Property> findProperty(std::string_view pointer) override {
        for (std::size_t index = 0; index < properties.size(); ++index) {
            const Entry& entry = properties[index];
            if (entry.pointer == pointer) {
                return Property{.id = index, .type = entry.value.type, .writable = entry.writable, .rotation = entry.rotation};
            }
        }

        return std::nullopt;
    }
    [[nodiscard]] nodes3d::BehaviorValue3D getProperty(const Property& property) override {
        return properties.at(static_cast<std::size_t>(property.id)).value;
    }
    void setProperty(const Property& property, const nodes3d::BehaviorValue3D& value) override {
        properties.at(static_cast<std::size_t>(property.id)).value = value;
    }

    [[nodiscard]] std::size_t getNodeCount() const override {
        return parents.size();
    }
    [[nodiscard]] std::optional<std::size_t> getParent(std::size_t node) const override {
        return parents.at(node);
    }

    [[nodiscard]] std::size_t getAnimationCount() const override {
        return animations.size();
    }
    [[nodiscard]] AnimationRange getAnimationRange(std::size_t animation) const override {
        return animations.at(animation);
    }
    // Refuses what the clip of a model refuses.
    void applyAnimation(std::size_t animation, double time) override {
        if (!std::isfinite(time)) {
            throw std::invalid_argument("The time of an animation is not a finite number.");
        }

        applied.emplace_back(animation, time);
    }

    void sendEvent(std::size_t event, std::span<const nodes3d::BehaviorValue3D> values) override {
        if (keepsEvents) {
            sent.push_back({.event = event, .values = {values.begin(), values.end()}});
        }
    }
    void logMessage(std::int32_t severity, std::string_view message) override {
        messages.emplace_back(severity, message);
    }

    // The indices of the events in the order that the graph sent them, which the call forgets with their values.
    [[nodiscard]] std::vector<std::size_t> takeEvents() {
        std::vector<std::size_t> events;
        for (const Sent& entry : sent) {
            events.push_back(entry.event);
        }

        sent.clear();
        return events;
    }

    std::vector<Entry> properties;
    std::vector<std::optional<std::size_t>> parents;
    std::vector<AnimationRange> animations;
    std::vector<Sent> sent;
    std::vector<std::pair<std::int32_t, std::string>> messages;
    std::vector<std::pair<std::size_t, double>> applied;
    bool keepsEvents = true;
};

} // namespace haylen::test
