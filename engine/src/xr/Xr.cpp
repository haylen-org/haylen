#include "haylen/xr/Xr.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <format>
#include <iterator>
#include <ranges>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/ContractAnswer.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::xr {

void Xr::getSupport(Session::Mode mode, const core::Lifetime& owner, SupportDone done) {
    // clang-format off
    inquire(mode, owner, [done = std::move(done)](const platform::SystemAnswer& answer, std::optional<HaylenHandle>) {
        done(answer);
    });
    // clang-format on
}

void Xr::requestSession(Session::Options options, const core::Lifetime& owner, OpeningDone done) {
    checkRequest(options);

    const bool immersive = options.mode != Session::Mode::Inline;
    const Session::Space space = options.space.value_or(immersive ? Session::Space::Local : Session::Space::Viewer);
    // clang-format off
    inquire(options.mode, owner, [this, options = std::move(options), space, owner, done = std::move(done)](const platform::SystemAnswer& answer, std::optional<HaylenHandle> runtime) mutable {
        if (!runtime) {
            const Refusal refusal = answer.state == platform::SystemAnswer::State::Denied ? Refusal::Denied : Refusal::Unsupported;
            done({.session = nullptr, .refusal = refusal, .message = answer.message});
            return;
        }

        // Another request may have opened its session while the runtimes answered this one.
        if (options.mode != Session::Mode::Inline && hasImmersiveSession()) {
            done({.session = nullptr, .refusal = Refusal::Failed, .message = std::string(kSecondSession)});
            return;
        }

        open(options, space, *runtime, owner, std::move(done));
    });
    // clang-format on
}

void Xr::checkRequest(const Session::Options& options) const {
    if (options.mode != Session::Mode::Inline && hasImmersiveSession()) {
        throw std::invalid_argument(std::string(kSecondSession));
    }
}

bool Xr::hasImmersiveSession() const noexcept {
    return std::ranges::any_of(sessions, [](const std::shared_ptr<Session>& session) { return session->getMode() != Session::Mode::Inline && session->getState() != Session::State::Ended; });
}

HaylenHandle Xr::add(RuntimeClient runtime, HaylenOwner owner) {
    if (!runtimes) {
        throw std::logic_error("The XR plugin has not started.");
    }

    const HaylenHandle handle = runtimes->add(runtime, owner);
    order.push_back({.handle = handle, .presence = std::make_unique<core::LifetimeSource>()});
    return handle;
}

void Xr::remove(HaylenHandle runtime) {
    if (!runtimes) {
        throw std::logic_error("The XR plugin has not started.");
    }

    runtimes->remove(runtime);
}

void Xr::start(core::Engine& value, core::LifetimesClient lifetimes, input::DevicesClient inputDevices) {
    engine = &value;
    devices = inputDevices;
    owners = lifetimes;
    devicesOwner = owners.create({.parent = 0, .next = nullptr});
    alive = std::make_unique<core::LifetimeSource>();
    runtimes.emplace(RuntimesClient::kName, lifetimes);
    runtimes->setLeaving([this](HaylenHandle handle) { forget(handle); });
    // clang-format off
    extensions.start(lifetimes, [this](HaylenHandle handle) {
        const std::vector<std::shared_ptr<Session>> open = sessions;
        for (const std::shared_ptr<Session>& session : open) {
            session->detach(handle);
        }
    });
    // clang-format on
    value.getTypes().add<SessionStateChanged>();
    value.getTypes().add<BoundsChanged>();
    value.getTypes().add<BoundsCrossed>();
    value.getTypes().add<HandChanged>();
    value.getTypes().add<BodyChanged>();
    value.getTypes().add<FaceChanged>();
    value.getTypes().add<PlaneChanged>();
    value.getTypes().add<SceneMeshChanged>();
    value.getTypes().add<AnchorChanged>();
}

// A runtime leaves while its object still lives, so the sessions that it opened end here and nothing reaches it later. The app hears the end of each one and may open another session from a listener, so the sessions are read from a copy.
void Xr::forget(HaylenHandle runtime) {
    std::erase_if(order, [runtime](const Listed& listed) { return listed.handle == runtime; });
    const std::vector<std::shared_ptr<Session>> open = sessions;
    for (const std::shared_ptr<Session>& session : open) {
        if (session->getRuntimeHandle() == runtime) {
            session->dismiss();
        }
    }
}

// The sessions end without reporting anything more, so no listener of the app runs while the engine stops.
void Xr::stop() noexcept {
    alive.reset();
    pending.clear();
    for (const std::shared_ptr<Session>& session : sessions) {
        session->release();
    }

    sessions.clear();
    owners.end(std::exchange(devicesOwner, 0));
    extensions.stop();
    order.clear();
    runtimes.reset();
    engine = nullptr;
}

// Every running session reads the frame of its runtime and its extensions before the app updates, so the app updates and draws with the poses that the runtime predicts for the moment this frame shows, and the crossings of the bounds and the changes of what the sessions track reach the listeners once every session began its frame, since a listener may open or close sessions. A runtime or an extension may open another one while its frame begins, which begins its own with the next frame.
void Xr::beginFrames() {
    crossings.clear();
    trackingChanges.clear();
    const std::size_t count = sessions.size();
    for (std::size_t index = 0; index < count; ++index) {
        const std::shared_ptr<Session> session = sessions[index];
        if (session->isRunning()) {
            session->beginFrame();
        }

        const std::optional<bool> crossing = session->takeBoundsCrossing();
        if (crossing) {
            crossings.push_back({.inside = *crossing});
        }

        std::vector<Session::TrackingChange>& changes = session->getTrackingChanges();
        trackingChanges.insert(trackingChanges.end(), changes.begin(), changes.end());
        changes.clear();
    }

    for (const BoundsCrossed& crossed : crossings) {
        engine->getEvents().emit(crossed);
    }

    publishTracking();
}

void Xr::publishTracking() {
    for (const Session::TrackingChange& change : trackingChanges) {
        switch (change.kind) {
        case Session::TrackingChange::Kind::Hand:
            engine->getEvents().emit(HandChanged{.handedness = change.handedness, .tracked = change.change != Session::Change::Removed});
            break;
        case Session::TrackingChange::Kind::Body:
            engine->getEvents().emit(BodyChanged{.tracked = change.change != Session::Change::Removed});
            break;
        case Session::TrackingChange::Kind::Face:
            engine->getEvents().emit(FaceChanged{.tracked = change.change != Session::Change::Removed});
            break;
        case Session::TrackingChange::Kind::Plane:
            engine->getEvents().emit(PlaneChanged{.id = change.id, .change = change.change});
            break;
        case Session::TrackingChange::Kind::SceneMesh:
            engine->getEvents().emit(SceneMeshChanged{.id = change.id, .change = change.change});
            break;
        case Session::TrackingChange::Kind::Anchor:
            engine->getEvents().emit(AnchorChanged{.id = change.id, .change = change.change});
            break;
        }
    }
}

void Xr::endFrames() {
    const std::size_t count = sessions.size();
    for (std::size_t index = 0; index < count; ++index) {
        const std::shared_ptr<Session> session = sessions[index];
        session->endFrame();
    }
}

// A session whose owner ended and a session that its runtime ended let the runtime go here, outside the callbacks of the runtime, and leave the list, so nothing of either stays with the engine.
void Xr::collect() {
    const std::size_t count = sessions.size();
    for (std::size_t index = 0; index < count; ++index) {
        const std::shared_ptr<Session> session = sessions[index];
        if (session->getOwner().isEnded() || session->getState() == Session::State::Ended) {
            session->release();
        } else {
            session->collectLayers();
            session->collectAnchors();
            session->collectHitTests();
        }
    }

    std::erase_if(pending, [](const Pending& entry) { return entry.session->getOwner().isEnded() || entry.session->getState() == Session::State::Ended; });
    std::erase_if(sessions, [](const std::shared_ptr<Session>& session) { return session->getState() == Session::State::Ended; });
}

void Xr::loseDevice() {
    const std::vector<std::shared_ptr<Session>> open = sessions;
    for (const std::shared_ptr<Session>& session : open) {
        if (session->getMode() != Session::Mode::Inline) {
            session->apply({.kind = SessionClient::EventKind::StateChanged, .state = Session::State::Ended});
        }
    }

    collect();
}

void Xr::inquire(Session::Mode mode, const core::Lifetime& owner, std::function<void(const platform::SystemAnswer& answer, std::optional<HaylenHandle> runtime)> done) {
    if (!alive) {
        throw std::logic_error("The XR plugin has not started.");
    }

    auto inquiry = std::make_shared<Inquiry>();
    inquiry->mode = mode;
    std::ranges::copy(order | std::views::reverse | std::views::transform(&Listed::handle), std::back_inserter(inquiry->runtimes));
    inquiry->owner = owner;
    inquiry->done = std::move(done);
    ask(inquiry);
}

// The runtime added last answers first, so a plugin serves its modes before the runtimes of the engine. Each runtime answers at once or later, an answer that comes once the owner or the engine ended goes nowhere, and a runtime that refuses the question, leaves meanwhile or lets it go is passed over.
void Xr::ask(const std::shared_ptr<Inquiry>& inquiry) {
    auto listed = order.end();
    while (listed == order.end() && inquiry->next < inquiry->runtimes.size()) {
        listed = std::ranges::find(order, inquiry->runtimes[inquiry->next++], &Listed::handle);
    }

    if (listed == order.end()) {
        finish(inquiry);
        return;
    }

    const HaylenHandle handle = listed->handle;
    const RuntimeClient runtime = runtimes->get(handle);
    // clang-format off
    core::ContractAnswer<RuntimeClient::Support>::ask(engine->getJobs(), {.name = std::format("The runtime \"{}\" of XR", runtime.getName()), .lifetime = listed->presence->getLifetime()}, inquiry->owner, [this, inquiry, handle, lifetime = alive->getLifetime()](const core::Result<const RuntimeClient::Support*>& answer) {
        if (!lifetime.isEnded()) {
            hearSupport(inquiry, handle, answer);
        }
    }, [&runtime, &inquiry](HaylenCallback heard) { runtime.getSupport(inquiry->mode, heard); });
    // clang-format on
}

void Xr::hearSupport(const std::shared_ptr<Inquiry>& inquiry, HaylenHandle runtime, const core::Result<const RuntimeClient::Support*>& answer) {
    if (!answer.isOk()) {
        inquiry->reasons.append(" ").append(answer.getFailure().message);
        ask(inquiry);
        return;
    }

    const RuntimeClient::Support& support = *answer.getValue();
    if (support.state == RuntimeClient::SupportState::Granted || support.state == RuntimeClient::SupportState::Prompt) {
        const auto state = support.state == RuntimeClient::SupportState::Granted ? platform::SystemAnswer::State::Granted : platform::SystemAnswer::State::Prompt;
        inquiry->done({.state = state, .message = std::string(support.reason)}, runtime);
        return;
    }

    inquiry->denied = inquiry->denied || support.state == RuntimeClient::SupportState::Denied;
    if (!support.reason.empty()) {
        inquiry->reasons.append(" ").append(support.reason);
    }

    ask(inquiry);
}

void Xr::finish(const std::shared_ptr<Inquiry>& inquiry) {
    const auto state = inquiry->denied ? platform::SystemAnswer::State::Denied : platform::SystemAnswer::State::Unsupported;
    const std::string_view mode = core::EnumNames<Session::Mode>::name(inquiry->mode);
    std::string message = std::format("No runtime of XR of this platform or of a plugin of the app runs \"{}\" sessions.", mode);
    message.append(inquiry->reasons);
    inquiry->done({.state = state, .message = std::move(message)}, std::nullopt);
}

// The features that the extensions need join those of the app, each once, and a feature that one of them requires is required.
void Xr::open(const Session::Options& options, Session::Space space, HaylenHandle handle, const core::Lifetime& owner, OpeningDone done) {
    const RuntimeClient runtime = runtimes->get(handle);
    const std::string_view name = runtime.getName();
    std::vector<Feature> features;
    for (const std::string& feature : options.required) {
        features.push_back({.name = feature, .required = true});
    }

    for (const std::string& feature : options.optional) {
        features.push_back({.name = feature, .required = false});
    }

    for (const Extensions::Entry& extension : extensions.getOrder()) {
        extension.client.listFeatures(name, options.mode, HaylenSink{.write = &Xr::collectFeature, .user = &features});
    }

    std::vector<HaylenString> required;
    std::vector<HaylenString> optional;
    for (std::size_t index = 0; index < features.size(); ++index) {
        const Feature& feature = features[index];
        const auto same = [&feature](const Feature& other) { return other.name == feature.name; };
        const bool first = std::ranges::find_if(features, same) == features.begin() + static_cast<std::ptrdiff_t>(index);
        if (!first) {
            continue;
        }

        const bool needed = std::ranges::any_of(features, [&same](const Feature& other) { return same(other) && other.required; });
        (needed ? required : optional).push_back(core::ContractValues::toC(std::string_view(feature.name)));
    }

    const input::ActionMaps* maps = engine->findService<input::ActionMaps>();
    const std::vector<RuntimeClient::ActionBinding> bindings = maps != nullptr ? listActions(*maps->getDefault()) : std::vector<RuntimeClient::ActionBinding>{};
    std::vector<HaylenXrRuntimeActionBinding> actions;
    for (const RuntimeClient::ActionBinding& binding : bindings) {
        actions.push_back(RuntimeClient::ActionBinding::toC(binding));
    }

    input::Input* input = engine->findService<input::Input>();
    input::ActionSources* sources = input != nullptr ? &input->getActionSources() : nullptr;
    const RuntimeClient::Request request{.mode = options.mode, .space = space, .required = required, .optional = optional, .actions = actions};
    std::shared_ptr<Session> session(new Session(options.mode, space, handle, std::string(name), owner, engine->getGraphics(), {.registry = devices, .owner = devicesOwner}, sources));
    sessions.push_back(session);
    pending.push_back({.session = session, .done = std::move(done)});
    try {
        Session::open(session, runtime, request, [this](Session& target, const SessionClient::Event& event) { hear(target, event); }, [this](const std::string& message) { engine->reportError(message); });
    } catch (const core::ContractError& error) {
        const auto kind = error.getResult() == HAYLEN_RESULT_FAILED ? SessionClient::EventKind::Failed : SessionClient::EventKind::Unsupported;
        session->apply({.kind = kind, .state = Session::State::Ended, .message = error.what()});
        return;
    }

    attachExtensions(*session);
}

// An extension that fails to start leaves the session, and its failure reaches the app as an error of the engine, while the session opens with the other extensions.
void Xr::attachExtensions(Session& session) {
    for (const Extensions::Entry& extension : extensions.getOrder()) {
        if (session.getState() == Session::State::Ended) {
            return;
        }

        try {
            session.attach(extension.handle, extension.client);
        } catch (const core::ContractError& error) {
            engine->reportError(std::format("The extension \"{}\" of XR failed to start with a session. {}", extension.client.getName(), error.what()));
        }
    }
}

// The runtime reads an action of the app itself, so the person can move it to another button in the screens of the runtime, when every binding of the action to the controls of the hands is a control of its list of bindings without modifiers that fits its type. Any other action reads the controls of the hands through the standard action set of the session.
std::vector<RuntimeClient::ActionBinding> Xr::listActions(const input::ActionMap& map) {
    std::vector<RuntimeClient::ActionBinding> result;
    for (const std::string& name : map.getNames()) {
        const input::ActionMap::Action* action = map.findAction(name);
        if (action == nullptr) {
            continue;
        }

        std::vector<RuntimeClient::ActionBinding> found;
        bool fits = true;
        for (const std::vector<input::ActionMap::Binding>* list : action->getLists()) {
            for (const input::ActionMap::Binding& binding : *list) {
                const std::optional<RuntimeClient::ActionBinding> read = readActionBinding(*action, binding);
                const bool ofHands = binding.source == input::ActionMap::Binding::Source::Control && (binding.name.starts_with("<xrLeftHand>/") || binding.name.starts_with("<xrRightHand>/"));
                if (read && list == &action->bindings) {
                    found.push_back(*read);
                } else if (ofHands) {
                    fits = false;
                }
            }
        }

        if (fits) {
            result.insert(result.end(), found.begin(), found.end());
        }
    }

    return result;
}

std::optional<RuntimeClient::ActionBinding> Xr::readActionBinding(const input::ActionMap::Action& action, const input::ActionMap::Binding& binding) {
    if (binding.source != input::ActionMap::Binding::Source::Control || binding.hasModifiers()) {
        return std::nullopt;
    }

    for (const Session::Handedness handedness : {Session::Handedness::Left, Session::Handedness::Right}) {
        const std::string prefix = std::format("<{}>/", Session::getInputLayout(handedness));
        if (!binding.name.starts_with(prefix)) {
            continue;
        }

        const std::string_view control = std::string_view(binding.name).substr(prefix.size());
        const auto entry = std::ranges::find(Session::kControls, control, &Session::InputControl::name);
        const input::ControlKind kind = action.type == input::ActionMap::Action::Type::Vector ? input::ControlKind::Vector2 : input::ControlKind::Button;
        if (entry == Session::kControls.end() || entry->kind != kind) {
            return std::nullopt;
        }

        using Type = input::ActionMap::Action::Type;
        const RuntimeClient::ActionType type = action.type == Type::Vector ? RuntimeClient::ActionType::Vector : action.type == Type::Axis ? RuntimeClient::ActionType::Axis : RuntimeClient::ActionType::Button;
        return RuntimeClient::ActionBinding{.action = action.name, .type = type, .handedness = handedness, .control = control};
    }

    return std::nullopt;
}

void Xr::collectFeature(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const ExtensionClient::Feature feature = core::ContractStruct::read<ExtensionClient::Feature>(item);
        static_cast<std::vector<Feature>*>(user)->push_back({.name = std::string(feature.name), .required = feature.required});
    });
    // clang-format on
}

// Every state and every change of the bounds reaches the bus, and the first state that the session reports, or why it has none, answers the request that opened it.
void Xr::hear(Session& session, const SessionClient::Event& event) {
    switch (event.kind) {
    case SessionClient::EventKind::StateChanged: {
        const bool over = event.state == Session::State::Stopping || event.state == Session::State::Lost || event.state == Session::State::Ended;
        answer(session, over ? Opening{.session = nullptr, .refusal = Refusal::Failed, .message = "The runtime of XR ended the session before it began."} : Opening{});
        engine->getEvents().emit(SessionStateChanged{.state = event.state, .mode = session.getMode()});
        return;
    }
    case SessionClient::EventKind::Denied:
        answer(session, {.session = nullptr, .refusal = Refusal::Denied, .message = std::string(event.message)});
        return;
    case SessionClient::EventKind::Unsupported:
        answer(session, {.session = nullptr, .refusal = Refusal::Unsupported, .message = std::string(event.message)});
        return;
    case SessionClient::EventKind::Failed:
        answer(session, {.session = nullptr, .refusal = Refusal::Failed, .message = std::string(event.message)});
        return;
    case SessionClient::EventKind::BoundsChanged:
        engine->getEvents().emit(BoundsChanged{.area = std::abs(math::Geometry2D::signedArea(session.getBounds()))});
        return;
    }
}

// The first state or refusal of a session that the app asked for answers the request, with the session where nothing refused it.
void Xr::answer(Session& session, Opening opening) {
    const auto found = std::ranges::find_if(pending, [&session](const Pending& entry) { return entry.session.get() == &session; });
    if (found == pending.end()) {
        return;
    }

    Pending entry = std::move(*found);
    pending.erase(found);
    if (session.getOwner().isEnded()) {
        return;
    }

    if (!opening.refusal) {
        opening.session = entry.session;
    }

    entry.done(std::move(opening));
}

} // namespace haylen::xr
