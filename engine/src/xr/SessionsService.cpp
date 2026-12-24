#include "xr/SessionsService.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "core/ContractEnums.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/xr/Session.hpp"
#include "haylen/xr/Xr.hpp"

namespace haylen::xr {

void SessionsService::start(Xr& owner, const core::LifetimesService& owners) noexcept {
    xr = &owner;
    lifetimes = &owners;
}

void SessionsService::stop() {
    callbacks.clear();
    handles.clear();
}

void SessionsService::getSupport(RuntimeClient::Mode mode, HaylenOwner owner, HaylenCallback answered) {
    // clang-format off
    callbacks.begin(answered, *lifetimes, owner, [&](HaylenHandle pending) {
        const auto done = [this, pending](const platform::SystemAnswer& answer) {
            const auto state = core::ContractEnums::convert<RuntimeClient::SupportState>(answer.state, "answer");
            callbacks.answer(pending, RuntimeClient::Support{.state = state, .reason = answer.message});
        };
        xr->getSupport(core::ContractEnums::check(mode, "mode"), lifetimes->toLifetime(owner), done);
    });
    // clang-format on
}

void SessionsService::open(const SessionsClient::Options& options, HaylenOwner owner, HaylenCallback opened) {
    const auto copy = [](HaylenString feature) { return std::string(core::ContractValues::fromC(feature)); };
    // clang-format off
    callbacks.begin(opened, *lifetimes, owner, [&](HaylenHandle pending) {
        Session::Options wanted{.mode = core::ContractEnums::check(options.mode, "mode")};
        if (options.hasSpace) {
            wanted.space = core::ContractEnums::check(options.space, "space");
        }

        std::ranges::transform(options.required, std::back_inserter(wanted.required), copy);
        std::ranges::transform(options.optional, std::back_inserter(wanted.optional), copy);
        const auto done = [this, pending](const Xr::Opening& opening) {
            const auto refusal = core::ContractEnums::convert<SessionsClient::Outcome>(opening.refusal.value_or(Xr::Refusal::Failed), "refusal");
            const SessionsClient::Outcome outcome = opening.session ? SessionsClient::Outcome::Opened : refusal;
            const HaylenHandle session = opening.session ? getHandle(opening.session) : 0;
            callbacks.answer(pending, SessionsClient::Opened{.outcome = outcome, .session = session, .message = opening.message});
        };
        core::ContractError::asInvalidResult([&] { xr->requestSession(std::move(wanted), lifetimes->toLifetime(owner), done); });
    });
    // clang-format on
}

// The plugin may open or close sessions while it receives them, so the list is read by index up to the count it had.
void SessionsService::list(HaylenSink sessions) noexcept {
    const std::size_t count = xr->getSessions().size();
    for (std::size_t index = 0; index < count; ++index) {
        const std::shared_ptr<Session> session = xr->getSessions()[index];
        if (session->getState() != Session::State::Ended) {
            const HaylenXrSessionsInfo info = SessionsClient::Info::toC(describe(getHandle(session), *session));
            sessions.write(sessions.user, &info);
        }
    }
}

SessionsClient::Info SessionsService::getInfo(HaylenHandle session) {
    return describe(session, *get(session));
}

SessionClient::Frame SessionsService::getFrame(HaylenHandle session) {
    const std::shared_ptr<Session> found = get(session);
    return {.displayTime = found->getDisplayTime(), .shouldRender = found->isShown(), .viewCount = static_cast<std::uint32_t>(found->getViews().size())};
}

SessionClient::View SessionsService::getView(HaylenHandle session, std::uint32_t index) {
    const std::shared_ptr<Session> found = get(session);
    const std::span<const Session::View> views = found->getViews();
    if (index >= views.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The frame of the session of XR has {} views, so it has none at the place {}.", views.size(), index));
    }

    return views[index];
}

SessionClient::Location SessionsService::locate(HaylenHandle session, SessionClient::Space space) {
    const std::shared_ptr<Session> found = get(session);
    if (!found->isRunning()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The session of XR does not run, so it locates no space. Locate spaces while its state is \"running\", \"visible\" or \"focused\".");
    }

    return found->locate(core::ContractEnums::check(space, "space"));
}

void SessionsService::close(HaylenHandle session) {
    get(session)->close();
}

std::shared_ptr<Session> SessionsService::get(HaylenHandle session) const {
    const std::weak_ptr<Session>* entry = handles.find(session);
    std::shared_ptr<Session> found = entry == nullptr ? nullptr : entry->lock();
    if (found == nullptr || found->getState() == Session::State::Ended) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The session {} of XR ended.", session));
    }

    return found;
}

HaylenHandle SessionsService::getHandle(const std::shared_ptr<Session>& session) {
    // clang-format off
    handles.removeIf([](const std::weak_ptr<Session>& entry) {
        const std::shared_ptr<Session> known = entry.lock();
        return known == nullptr || known->getState() == Session::State::Ended;
    });

    HaylenHandle found = 0;
    handles.forEach([&](HaylenHandle handle, const std::weak_ptr<Session>& entry) {
        if (entry.lock() == session) {
            found = handle;
        }
    });
    // clang-format on
    return found != 0 ? found : handles.add(session);
}

SessionsClient::Info SessionsService::describe(HaylenHandle handle, const Session& session) {
    return {.session = handle, .mode = session.getMode(), .space = session.getSpace(), .state = session.getState(), .runtime = session.getRuntime()};
}

} // namespace haylen::xr
