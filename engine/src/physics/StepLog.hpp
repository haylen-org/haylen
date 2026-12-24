#pragma once

#include <cstddef>
#include <span>
#include <vector>

namespace haylen::physics {

// The events of one step of a world of a dimension as the structs of C that a listener of a plugin receives in one list. The log keeps its memory from step to step.
template <typename Types> class StepLog final {
  public:
    using World = typename Types::World;
    using Kind = typename Types::Client::EventKind;

    // Takes the events of the last step in place of the ones it held.
    void read(const World& world) {
        events.clear();
        points.clear();
        points.reserve(countPoints(world));

        addContacts(Kind::ContactBegin, world.getContactBegins());
        if constexpr (requires { world.getContactPersists(); }) {
            addContacts(Kind::ContactPersist, world.getContactPersists());
        }

        addContacts(Kind::ContactEnd, world.getContactEnds());
        addContacts(Kind::Hit, world.getContactHits());
        addSensors(Kind::SensorBegin, world.getSensorBegins());
        addSensors(Kind::SensorEnd, world.getSensorEnds());
        if constexpr (requires { world.getWokenBodies(); }) {
            addBodies(Kind::BodyWake, world.getWokenBodies());
            addBodies(Kind::BodySleep, world.getSleepingBodies());
        }
        if constexpr (requires { Kind::JointBreak; }) {
            addBreaks(world.getJointBreaks());
        }
    }

    [[nodiscard]] bool isEmpty() const noexcept {
        return events.empty();
    }

    // The events, which stay valid until the next step is read.
    [[nodiscard]] std::span<const typename Types::EventOfC> getEvents() const noexcept {
        return events;
    }

  private:
    using Event = typename Types::Client::Event;

    // The events borrow their points, so the list of the points has its whole room before the first event takes a part of it.
    [[nodiscard]] static std::size_t countPoints(const World& world) {
        std::size_t count = countPoints(world.getContactBegins()) + countPoints(world.getContactEnds()) + countPoints(world.getContactHits());
        if constexpr (requires { world.getContactPersists(); }) {
            count += countPoints(world.getContactPersists());
        }

        return count;
    }

    template <typename Contact> [[nodiscard]] static std::size_t countPoints(const std::vector<Contact>& contacts) {
        std::size_t count = 0;
        for (const Contact& contact : contacts) {
            count += contact.pointCount;
        }

        return count;
    }

    template <typename Contact> void addContacts(Kind kind, const std::vector<Contact>& contacts) {
        for (const Contact& contact : contacts) {
            const std::size_t first = points.size();
            for (const auto& point : contact.getPoints()) {
                points.push_back(Types::toPoint(point));
            }

            Event event = Types::toEvent(contact);
            event.kind = kind;
            event.points = std::span<const typename Types::PointOfC>(points).subspan(first);
            events.push_back(Event::toC(event));
        }
    }

    template <typename Sensor> void addSensors(Kind kind, const std::vector<Sensor>& sensors) {
        for (const Sensor& sensor : sensors) {
            Event event = Types::toEvent(sensor);
            event.kind = kind;
            events.push_back(Event::toC(event));
        }
    }

    template <typename Body> void addBodies(Kind kind, const std::vector<Body>& bodies) {
        for (const Body& body : bodies) {
            events.push_back(Event::toC({.kind = kind, .first = body.getId()}));
        }
    }

    template <typename Break> void addBreaks(const std::vector<Break>& breaks) {
        for (const Break& broken : breaks) {
            events.push_back(Event::toC({.kind = Kind::JointBreak, .first = broken.first.getId(), .second = broken.second ? broken.second->getId() : 0, .joint = broken.joint.getId(), .load = Types::Convert::toContract(broken.load)}));
        }
    }

    std::vector<typename Types::EventOfC> events;
    std::vector<typename Types::PointOfC> points;
};

} // namespace haylen::physics
