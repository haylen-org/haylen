#include "haylen/net/StateReplicator.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "net/StateArrivals.hpp"
#include "net/StateLayout.hpp"
#include "net/StateLink.hpp"
#include "net/StateObjects.hpp"

namespace haylen::net {

class StateReplicator::PropertySubject final : public Subject {
  public:
    PropertySubject(const core::TypeDescriptor& descriptor, std::shared_ptr<void> object, std::size_t fieldCount) : type(descriptor), target(std::move(object)), properties(fieldCount) {}

    void add(std::size_t field, const core::TypeDescriptor::Property& property) {
        properties[field] = &property;
    }

    [[nodiscard]] core::Variant read(std::size_t field) override {
        return type.read(target.get(), *properties[field]);
    }

    void write(std::size_t field, const core::Variant& value) override {
        type.write(target.get(), *properties[field], value);
    }

  private:
    const core::TypeDescriptor& type;
    std::shared_ptr<void> target;
    std::vector<const core::TypeDescriptor::Property*> properties;
};

StateReplicator::StateReplicator(Options value) : options(std::move(value)), objects(std::make_unique<StateObjects>()) {
    validate();
    layouts.reserve(options.schema.getTypes().size());
    for (const StateSchema::Type& type : options.schema.getTypes()) {
        const StateLayout& layout = layouts.emplace_back(type);
        const std::size_t bytes = (StateLink::kOverheadBits + layout.getMaxBits() + 7) / 8;
        if (bytes > options.packetSize) {
            throw std::invalid_argument(std::format("The whole state of an object of the type \"{}\" takes up to {} bytes, and a packet holds {}. Give its fields fewer bits, split the type or raise \"packetSize\".", type.name, bytes, options.packetSize));
        }
    }
}

StateReplicator::~StateReplicator() = default;
StateReplicator::StateReplicator(StateReplicator&& other) noexcept = default;
StateReplicator& StateReplicator::operator=(StateReplicator&& other) noexcept = default;

void StateReplicator::validate() const {
    if (options.schema.getTypes().empty()) {
        throw std::invalid_argument("A state replicator needs at least one type of object.");
    }

    if (options.packetSize > kMaxPacketSize) {
        throw std::invalid_argument(std::format("A packet of a state replicator holds up to {} bytes, and {} is more.", kMaxPacketSize, options.packetSize));
    }

    if (options.history < kMinHistory || options.history > kMaxHistory) {
        throw std::invalid_argument(std::format("A state replicator keeps from {} to {} states of an object, and {} is not.", kMinHistory, kMaxHistory, options.history));
    }

    if (!std::isfinite(options.extrapolation) || options.extrapolation < 0.0) {
        throw std::invalid_argument("The extrapolation of a state replicator is a finite count of steps of 0 or more.");
    }

    if (options.maxObjects == 0 || options.maxObjects > kMaxObjects) {
        throw std::invalid_argument(std::format("A state replicator takes from 1 to {} objects, and {} is not.", kMaxObjects, options.maxObjects));
    }

    if (!options.authority && !options.localPlayer) {
        throw std::invalid_argument("A state replicator that is not the authority needs its \"localPlayer\", by which it knows the objects that it owns.");
    }
}

const StateSchema& StateReplicator::getSchema() const noexcept {
    return options.schema;
}

bool StateReplicator::isAuthority() const noexcept {
    return options.authority;
}

void StateReplicator::requireAuthority() const {
    if (!options.authority) {
        throw std::logic_error("Only the authority of the state adds and removes objects and changes their owner and groups. Ask it with a message.");
    }
}

StateLink& StateReplicator::getLink(std::uint32_t player) const {
    const auto found = std::ranges::find(players, player, &Player::id);
    if (found == players.end()) {
        throw std::invalid_argument(std::format("The state replicator has no player {}.", player));
    }

    return *found->link;
}

StateObject& StateReplicator::getObject(std::uint32_t object) const {
    StateObject* found = objects->find(object);
    if (found == nullptr) {
        throw std::invalid_argument(std::format("The state replicator has no object {}.", object));
    }

    return *found;
}

void StateReplicator::checkField(const StateObject& object, std::size_t field) const {
    if (field >= object.layout->getFieldCount()) {
        throw std::invalid_argument(std::format("The type \"{}\" has {} fields, so it has no field {}.", object.layout->getType().name, object.layout->getFieldCount(), field));
    }
}

void StateReplicator::checkBytesPerStep(double bytes) {
    if (!std::isfinite(bytes) || bytes < 0.0) {
        throw std::invalid_argument("The bytes in a step of a player are finite and 0 or more.");
    }
}

void StateReplicator::addPlayer(std::uint32_t player) {
    addPlayer(player, PlayerOptions{});
}

void StateReplicator::addPlayer(std::uint32_t player, const PlayerOptions& settings) {
    if (hasPlayer(player) || player == options.localPlayer) {
        throw std::invalid_argument(std::format("The state replicator already has the player {}.", player));
    }

    if (!options.authority && !players.empty()) {
        throw std::logic_error("A state replicator that is not the authority takes one player, the authority.");
    }

    checkBytesPerStep(settings.bytesPerStep);
    if (settings.objects.size() > options.maxObjects * 2 || std::ranges::find(settings.objects, 0U) != settings.objects.end()) {
        throw std::invalid_argument(std::format("The objects that a player shows already are up to {} identifiers above 0.", options.maxObjects * 2));
    }

    const StateLink::Context context{.layouts = layouts, .objects = *objects, .schemaHash = options.schema.getHash(), .localPlayer = options.localPlayer, .authority = options.authority, .packetSize = options.packetSize, .maxObjects = options.maxObjects};
    players.push_back({.id = player, .link = std::make_unique<StateLink>(context, player, settings)});
}

void StateReplicator::removePlayer(std::uint32_t player) {
    static_cast<void>(getLink(player));
    std::erase_if(players, [player](const Player& entry) { return entry.id == player; });
    if (!options.authority) {
        return;
    }

    for (std::size_t slot = 0; slot < objects->getSlotCount(); ++slot) {
        StateObject* object = objects->getSlot(slot);
        if (object != nullptr && object->owner == player) {
            giveObject(*object, std::nullopt);
        }
    }
}

void StateReplicator::changeAuthority(std::uint32_t player) {
    if (options.authority) {
        throw std::logic_error("This player is the authority of the state, and only a player whose authority left goes on with another one.");
    }

    events.clear();
    removeLeft();
    objects->forgetRemoved();
    const std::optional<std::uint32_t> earlier = players.empty() ? std::nullopt : std::optional(players.front().id);
    const bool local = player == options.localPlayer;
    players.clear();
    for (std::size_t slot = 0; slot < objects->getSlotCount(); ++slot) {
        if (StateObject* object = objects->getSlot(slot); object != nullptr) {
            inherit(*object, local);
        }
    }

    if (!local) {
        addPlayer(player);
        return;
    }

    // Another player may have seen objects that never reached this one, whose identifiers lie right after the highest that it knows.
    nextObject = objects->getHighest() + static_cast<std::uint32_t>(kMaxObjects) + 1;
    capturedStep.reset();
    options.authority = true;
    for (std::size_t slot = 0; slot < objects->getSlotCount(); ++slot) {
        if (StateObject* object = objects->getSlot(slot); object != nullptr && !object->left) {
            takeOver(*object, earlier);
        }
    }

    // The subjects are app code that may fail, so they follow once every object is taken over.
    for (std::size_t slot = 0; slot < objects->getSlotCount(); ++slot) {
        if (StateObject* object = objects->getSlot(slot); object != nullptr && !object->left) {
            writeSubjects(*object, getTaken(*object));
        }
    }
}

std::uint64_t StateReplicator::getTaken(const StateObject& object) const noexcept {
    const StateLayout::Fields all = object.layout->getAll();
    return object.owner == options.localPlayer ? all & ~object.layout->getOwnerWritten() : all;
}

// An object that the app never heard of goes on only with an authority that knows it, which is this player or tells it again.
void StateReplicator::inherit(StateObject& object, bool local) {
    if (object.removal || (!object.shown && !local)) {
        if (object.shown) {
            events.push_back({.kind = EventKind::Removed, .object = object.id, .destroyed = object.removal->destroyed});
        }

        object.removal = StateObject::Removal{};
        object.left = true;
        left.push_back(object.id);
        return;
    }

    if (!object.shown) {
        object.shown = true;
        object.arriving = true;
        events.push_back({.kind = EventKind::Created, .object = object.id});
    }

    object.inherited = true;
}

// The earlier authority may still have been moving the object, so the simulation goes on from the newest state and not from the one that shows.
void StateReplicator::takeOver(StateObject& object, std::optional<std::uint32_t> earlier) {
    const StateLayout& layout = *object.layout;
    const StateLayout::Fields taken = getTaken(object);
    for (std::size_t field = 0; field < layout.getFieldCount(); ++field) {
        if (StateLayout::holds(taken, field)) {
            std::ranges::copy(layout.select(object.received.getNewestWords(), field), layout.select(std::span(object.words), field).begin());
        }
    }

    const bool abandoned = earlier && object.owner == earlier;
    if (abandoned || object.ownerChanged) {
        events.push_back({.kind = EventKind::OwnerChanged, .object = object.id});
    }

    if (abandoned) {
        giveObject(object, std::nullopt);
    }

    object.received.clear();
    object.viewed.clear();
    object.viewedStep = StateObject::kNothingViewed;
    object.captured.clear();
    object.unchanged = 0;
    object.ownerChanged = false;
    object.inherited = false;
    object.settled = false;
}

bool StateReplicator::hasPlayer(std::uint32_t player) const noexcept {
    return std::ranges::find(players, player, &Player::id) != players.end();
}

void StateReplicator::setViewpoint(std::uint32_t player, std::optional<math::Vec3> place) {
    if (place && (!std::isfinite(place->x) || !std::isfinite(place->y) || !std::isfinite(place->z))) {
        throw std::invalid_argument("The viewpoint of a player is finite.");
    }

    getLink(player).setViewpoint(place);
}

void StateReplicator::setPlayerGroups(std::uint32_t player, std::uint32_t groups) {
    getLink(player).setGroups(groups);
}

void StateReplicator::setBytesPerStep(std::uint32_t player, double bytes) {
    checkBytesPerStep(bytes);
    getLink(player).setBytesPerStep(bytes);
}

StateReplicator::Stats StateReplicator::getStats(std::uint32_t player) const {
    return getLink(player).getStats();
}

std::uint32_t StateReplicator::addObject(std::size_t type) {
    return addObject(type, ObjectOptions{});
}

std::uint32_t StateReplicator::addObject(std::size_t type, const ObjectOptions& settings) {
    requireAuthority();
    if (type >= layouts.size()) {
        throw std::invalid_argument(std::format("The state replicator has {} types of objects, so it has no type {}.", layouts.size(), type));
    }

    const StateSchema::Type& definition = layouts[type].getType();
    const double priority = settings.priority.value_or(definition.priority);
    const double radius = settings.radius.value_or(definition.radius);
    if (!std::isfinite(priority) || priority <= 0.0) {
        throw std::invalid_argument("The priority of an object is finite and above 0.");
    }

    if (!std::isfinite(radius) || radius < 0.0 || (radius > 0.0 && definition.position.empty())) {
        throw std::invalid_argument(std::format("The radius of an object is finite and 0 or more, and needs a type with a \"position\", which \"{}\" may lack.", definition.name));
    }

    if (objects->size() == options.maxObjects) {
        throw std::invalid_argument(std::format("The state replicator holds {} objects, the most that it takes. Raise \"maxObjects\" for every player.", options.maxObjects));
    }

    // The identifiers of an earlier authority may lie anywhere, so the next one is the next that names nothing.
    while (nextObject == 0 || objects->find(nextObject) != nullptr) {
        ++nextObject;
    }

    StateObject& object = objects->add(nextObject, type, layouts[type], options.history);
    object.owner = settings.owner;
    object.groups = settings.groups;
    object.priority = priority;
    object.radius = radius;
    return nextObject++;
}

void StateReplicator::removeObject(std::uint32_t object) {
    requireAuthority();
    static_cast<void>(getObject(object));
    objects->remove(object, capturedStep.value_or(0));
}

// The states of the earlier owner say nothing about the ones of the next, so the authority drops them.
void StateReplicator::giveObject(StateObject& object, std::optional<std::uint32_t> player) {
    object.changeOwner(player, static_cast<std::uint8_t>(object.ownership + 1));
    object.received.clear();
    object.viewed.clear();
}

void StateReplicator::setOwner(std::uint32_t object, std::optional<std::uint32_t> player) {
    requireAuthority();
    StateObject& target = getObject(object);
    if (target.owner != player) {
        giveObject(target, player);
    }
}

void StateReplicator::setGroups(std::uint32_t object, std::uint32_t groups) {
    requireAuthority();
    getObject(object).groups = groups;
}

bool StateReplicator::hasObject(std::uint32_t object) const noexcept {
    const StateObject* found = objects->find(object);
    return found != nullptr && (options.authority || found->shown);
}

bool StateReplicator::isRelevant(std::uint32_t object, std::uint32_t player) const {
    return getLink(player).isSending(getObject(object).id);
}

bool StateReplicator::isConfirmed(std::uint32_t object, std::uint32_t player) const {
    return getLink(player).isConfirmed(getObject(object));
}

std::vector<std::uint32_t> StateReplicator::getObjects() const {
    std::vector<std::uint32_t> result;
    result.reserve(objects->size());
    for (std::size_t slot = 0; slot < objects->getSlotCount(); ++slot) {
        const StateObject* object = objects->getSlot(slot);
        if (object != nullptr && hasObject(object->id)) {
            result.push_back(object->id);
        }
    }

    std::ranges::sort(result);
    return result;
}

std::size_t StateReplicator::getType(std::uint32_t object) const {
    return getObject(object).type;
}

std::optional<std::uint32_t> StateReplicator::getOwner(std::uint32_t object) const {
    return getObject(object).owner;
}

std::uint64_t StateReplicator::getWritten(const StateObject& object) const noexcept {
    const StateLayout::Fields ownerWritten = object.layout->getOwnerWritten();
    const bool local = object.owner == options.localPlayer;
    if (!options.authority) {
        return local ? ownerWritten : 0;
    }

    return !object.owner || local ? object.layout->getAll() : object.layout->getAll() & ~ownerWritten;
}

bool StateReplicator::isWritable(std::uint32_t object, std::size_t field) const {
    const StateObject& target = getObject(object);
    checkField(target, field);
    return StateLayout::holds(getWritten(target), field);
}

void StateReplicator::setValue(std::uint32_t object, std::size_t field, const core::Variant& value) {
    StateObject& target = getObject(object);
    checkField(target, field);
    const StateLayout& layout = *target.layout;
    if (!StateLayout::holds(getWritten(target), field)) {
        const StateSchema::Field& definition = layout.getType().fields[field];
        throw std::logic_error(std::format("The field \"{}\" of the type \"{}\" belongs to {}, so this player only reads it.", definition.name, layout.getType().name, definition.writer == StateSchema::Writer::Owner ? "the owner of the object" : "the authority"));
    }

    layout.getField(field).quantize(value, layout.select(std::span(target.words), field));
}

core::Variant StateReplicator::getValue(std::uint32_t object, std::size_t field) const {
    const StateObject& target = getObject(object);
    checkField(target, field);
    if (!options.authority && !StateLayout::holds(getWritten(target), field)) {
        return getValueAt(object, field, viewStep);
    }

    const StateLayout& layout = *target.layout;
    return layout.getField(field).restore(layout.select(std::span<const std::uint32_t>(target.words), field));
}

core::Variant StateReplicator::getNewestValue(std::uint32_t object, std::size_t field) const {
    const StateObject& target = getObject(object);
    checkField(target, field);
    if (target.received.empty() || StateLayout::holds(getWritten(target), field)) {
        return getValue(object, field);
    }

    const StateLayout& layout = *target.layout;
    return layout.getField(field).restore(layout.select(target.received.getNewestWords(), field));
}

std::optional<std::uint64_t> StateReplicator::getNewestStep(std::uint32_t object) const {
    const StateTimeline& received = getObject(object).received;
    return received.empty() ? std::nullopt : std::optional(received.getNewest().step);
}

core::Variant StateReplicator::getValueAt(std::uint32_t object, std::size_t field, double step) const {
    if (!std::isfinite(step)) {
        throw std::invalid_argument("The step of a value in the past is finite.");
    }

    const StateObject& target = getObject(object);
    checkField(target, field);
    const StateLayout& layout = *target.layout;
    const StateTimeline& timeline = options.authority || StateLayout::holds(getWritten(target), field) ? target.captured : target.received;
    if (timeline.empty()) {
        return layout.getField(field).restore(layout.select(std::span<const std::uint32_t>(target.words), field));
    }

    const StateTimeline::View view = timeline.view(step, options.authority ? 0.0 : options.extrapolation);
    const std::span<const std::uint32_t> held = layout.select(timeline.getWords(view.held), field);
    if (view.share == 0.0 || !StateLayout::holds(layout.getInterpolated(), field)) {
        return layout.getField(field).restore(held);
    }

    const std::span<const std::uint32_t> from = layout.select(timeline.getWords(view.from), field);
    const std::span<const std::uint32_t> to = layout.select(timeline.getWords(view.to), field);
    return layout.getField(field).isSnap(from, to) ? layout.getField(field).restore(held) : layout.getField(field).blend(from, to, view.share);
}

void StateReplicator::bind(std::uint32_t object, std::unique_ptr<Subject> subject, std::span<const std::size_t> fields) {
    StateObject& target = getObject(object);
    StateLayout::Fields bound = 0;
    for (const std::size_t field : fields) {
        checkField(target, field);
        bound |= StateLayout::Fields{1} << field;
    }

    // The subject takes the values that the object shows now, so an app that draws it in the frame of the bind never shows it without them, and an owner goes on from there. The authority reads its subject instead, unless it just became the authority and its subject holds nothing yet.
    const StateLayout::Fields shown = options.authority && !target.arriving ? 0 : bound;
    for (std::size_t field = 0; field < target.layout->getFieldCount(); ++field) {
        if (StateLayout::holds(shown, field)) {
            subject->write(field, getValue(object, field));
        }
    }

    for (StateObject::Binding& binding : target.bindings) {
        binding.fields &= ~bound;
    }

    std::erase_if(target.bindings, [](const StateObject::Binding& binding) { return binding.fields == 0; });
    target.bindings.push_back({.subject = std::move(subject), .fields = bound});

    // The next update hands the subject every value, since it holds none of them yet.
    target.settled = false;
    target.viewedStep = StateObject::kNothingViewed;
}

bool StateReplicator::canHold(const core::TypeDescriptor& type, const StateSchema::Field& field) noexcept {
    const core::TypeDescriptor::Property* property = type.findProperty(field.name);
    return property != nullptr && !property->isReadOnly() && core::EnumNames<core::Variant::Kind>::name(property->getKind()) == core::EnumNames<StateSchema::FieldKind>::name(field.kind);
}

void StateReplicator::bind(std::uint32_t object, const core::TypeDescriptor& type, std::shared_ptr<void> target, std::span<const std::size_t> fields) {
    const StateObject& bound = getObject(object);
    const StateSchema::Type& definition = bound.layout->getType();
    std::unique_ptr<PropertySubject> subject = std::make_unique<PropertySubject>(type, std::move(target), definition.fields.size());
    for (const std::size_t field : fields) {
        checkField(bound, field);
        const StateSchema::Field& described = definition.fields[field];
        if (!canHold(type, described)) {
            throw std::invalid_argument(std::format("An object of the type \"{}\" cannot hold the field \"{}\" of the type \"{}\", since it has no property with that name and the kind \"{}\" that can be written.", type.getName(), described.name, definition.name, core::EnumNames<StateSchema::FieldKind>::name(described.kind)));
        }

        subject->add(field, *type.findProperty(described.name));
    }

    bind(object, std::move(subject), fields);
}

void StateReplicator::unbind(std::uint32_t object) {
    getObject(object).bindings.clear();
}

void StateReplicator::readSubjects(StateObject& object) {
    const StateLayout& layout = *object.layout;
    const StateLayout::Fields written = getWritten(object);
    for (const StateObject::Binding& binding : object.bindings) {
        const StateLayout::Fields fields = binding.fields & written;
        for (std::size_t field = 0; field < layout.getFieldCount(); ++field) {
            if (StateLayout::holds(fields, field)) {
                layout.getField(field).quantize(binding.subject->read(field), layout.select(std::span(object.words), field));
            }
        }
    }
}

void StateReplicator::captureObject(StateObject& object, std::uint64_t step) {
    readSubjects(object);
    object.arriving = false;
    StateTimeline& captured = object.captured;
    const std::uint64_t before = capturedStep.value_or(step);
    if (captured.empty() || !std::ranges::equal(object.words, captured.getNewestWords())) {
        if (captured.empty() || captured.getNewest().resting) {
            object.restedUntil = before;
        }

        captured.add({.step = step, .heldUntil = before}, object.words);
        object.unchanged = 0;
        ++object.version;
        return;
    }

    // An object that stopped says so once, so a player never carries it past the place where it rests.
    constexpr unsigned restSteps = 3;
    if (object.layout->getInterpolated() != 0 && !captured.getNewest().resting && ++object.unchanged >= restSteps) {
        captured.add({.step = step, .heldUntil = before, .resting = true}, object.words);
        ++object.version;
    }
}

void StateReplicator::capture(std::uint64_t step) {
    if ((capturedStep && step <= *capturedStep) || step > std::numeric_limits<std::uint32_t>::max()) {
        throw std::invalid_argument(std::format("The state captures its steps in ascending order up to {}, and {} does not come after {}.", std::numeric_limits<std::uint32_t>::max(), step, capturedStep.value_or(0)));
    }

    for (std::size_t slot = 0; slot < objects->getSlotCount(); ++slot) {
        StateObject* object = objects->getSlot(slot);
        if (object != nullptr && !object->left && (options.authority || getWritten(*object) != 0)) {
            captureObject(*object, step);
        }
    }

    capturedStep = step;
}

std::span<const std::byte> StateReplicator::write(std::uint32_t player) {
    StateLink& link = getLink(player);
    if (!capturedStep) {
        throw std::logic_error("The state replicator writes the packets of a step that it captured. Call \"capture\" first.");
    }

    return link.write(*capturedStep);
}

void StateReplicator::read(std::uint32_t player, std::span<const std::byte> packet) {
    if (const StateLink::Received* received = getLink(player).read(packet)) {
        StateArrivals::apply(*received, *objects, layouts, options.history, options.authority);
    }
}

void StateReplicator::writeSubjects(StateObject& object, std::uint64_t fields) {
    for (const StateObject::Binding& binding : object.bindings) {
        const StateLayout::Fields bound = binding.fields & fields;
        for (std::size_t field = 0; field < object.layout->getFieldCount(); ++field) {
            if (StateLayout::holds(bound, field)) {
                binding.subject->write(field, getValue(object.id, field));
            }
        }
    }
}

void StateReplicator::notifyChanges(StateObject& object, std::span<const std::uint32_t> held, std::uint64_t fields) {
    const StateLayout& layout = *object.layout;
    const StateLayout::Fields notified = layout.getNotified() & fields;
    if (notified == 0) {
        return;
    }

    for (std::size_t field = 0; field < layout.getFieldCount(); ++field) {
        if (StateLayout::holds(notified, field) && !object.viewed.empty() && !std::ranges::equal(layout.select(held, field), layout.select(std::span<const std::uint32_t>(object.viewed), field))) {
            events.push_back({.kind = EventKind::Changed, .object = object.id, .field = field});
        }
    }

    object.viewed.assign(held.begin(), held.end());
}

bool StateReplicator::isSettled(StateObject& object, std::uint64_t step, bool settled) {
    const bool same = step == object.viewedStep && object.settled && settled;
    object.viewedStep = step;
    object.settled = settled;
    return same;
}

// The authority takes the fields that a player writes as the owner of an object from the time that the update shows.
void StateReplicator::updateOwned(StateObject& object) {
    const StateLayout& layout = *object.layout;
    const StateLayout::Fields taken = layout.getAll() & ~getWritten(object);
    if (taken == 0 || object.received.empty()) {
        return;
    }

    const StateTimeline& received = object.received;
    const StateTimeline::View view = received.view(viewStep, options.extrapolation);
    if (isSettled(object, received.getRecord(view.held).step, view.settled)) {
        return;
    }

    // The first state of an owner compares with what the authority held.
    if (object.viewed.empty()) {
        object.viewed = object.words;
    }

    const std::span<const std::uint32_t> held = received.getWords(view.held);
    for (std::size_t field = 0; field < layout.getFieldCount(); ++field) {
        if (!StateLayout::holds(taken, field)) {
            continue;
        }

        const StateField& codec = layout.getField(field);
        const std::span<const std::uint32_t> from = layout.select(received.getWords(view.from), field);
        const std::span<const std::uint32_t> to = layout.select(received.getWords(view.to), field);
        const std::span<std::uint32_t> target = layout.select(std::span(object.words), field);
        if (view.share == 0.0 || !StateLayout::holds(layout.getInterpolated(), field) || codec.isSnap(from, to)) {
            std::ranges::copy(layout.select(held, field), target.begin());
        } else {
            codec.blend(from, to, view.share, target);
        }
    }

    notifyChanges(object, held, taken);
    writeSubjects(object, taken);
}

void StateReplicator::updateShown(StateObject& object) {
    const StateTimeline& received = object.received;
    if (object.shown && object.removal && viewStep >= static_cast<double>(object.removal->step)) {
        events.push_back({.kind = EventKind::Removed, .object = object.id, .destroyed = object.removal->destroyed});
        object.left = true;
        left.push_back(object.id);
        return;
    }

    if (!object.shown) {
        if (viewStep < static_cast<double>(received.getRecord(0).step)) {
            return;
        }

        object.shown = true;
        events.push_back({.kind = EventKind::Created, .object = object.id});
    }

    if (object.ownerChanged) {
        object.ownerChanged = false;
        events.push_back({.kind = EventKind::OwnerChanged, .object = object.id});
    }

    // The subjects of an object that rests keep what they hold, and a value that does not interpolate changes only with the state that holds it.
    const StateTimeline::View view = received.view(viewStep, options.extrapolation);
    const bool sameState = received.getRecord(view.held).step == object.viewedStep;
    if (isSettled(object, received.getRecord(view.held).step, view.settled)) {
        return;
    }

    const StateLayout::Fields shown = object.layout->getAll() & ~getWritten(object);
    if (!sameState) {
        notifyChanges(object, received.getWords(view.held), shown);
    }

    writeSubjects(object, sameState ? shown & object.layout->getInterpolated() : shown);
}

void StateReplicator::removeLeft() {
    for (const std::uint32_t id : left) {
        // An object that came back since then is another one, which has not left.
        const StateObject* object = objects->find(id);
        if (object != nullptr && object->left) {
            objects->remove(id, object->removal->step);
        }
    }

    left.clear();
}

void StateReplicator::update(double step) {
    if (!std::isfinite(step)) {
        throw std::invalid_argument("The state shows a finite step.");
    }

    events.clear();
    removeLeft();
    viewStep = step;
    for (std::size_t slot = 0; slot < objects->getSlotCount(); ++slot) {
        StateObject* object = objects->getSlot(slot);
        if (object == nullptr) {
            continue;
        }

        if (options.authority) {
            updateOwned(*object);
        } else {
            updateShown(*object);
        }
    }
}

} // namespace haylen::net
