#include "platform/BackgroundHoldsService.hpp"

#include <exception>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::platform {

// The owner ends the hold, and the service holds the expiry before anything can fail, so a refused hold releases it too.
BackgroundHoldClient BackgroundHoldsService::hold(HaylenCallback expired, const BackgroundHoldsClient::Options& options) {
    auto record = std::make_shared<Record>(Record{.reason = std::string(options.reason), .expired = core::ContractCallback(expired)});
    if (!record->expired.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A hold of the time in the background needs an expiry, which hears that the system ended that time.");
    }

    if (options.owner == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A hold of the time in the background needs an owner, whose end ends it. Make one with \"Lifetimes.create\".");
    }

    if (options.reason.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A hold of the time in the background needs a reason that says what it waits for.");
    }

    functions.lifetimes().onEnd(options.owner, [this, record] { finish(*record); });

    bool refused = false;
    {
        const std::scoped_lock lock(mutex);
        frameThread = std::this_thread::get_id();
        refused = expiring || (!begun && !functions.begin([this] { expire(); }));
        if (!refused) {
            begun = true;
            active.push_back(record);
        }
    }

    if (refused) {
        record->ended = true;
        record->expired.release();
        throw core::ContractError(HAYLEN_RESULT_FAILED, "The system gives the app no more time in the background, so what it started there may halt until the app comes back.");
    }

    auto* made = new Hold(*this, record);
    return made->getClient();
}

void BackgroundHoldsService::Hold::release() noexcept {
    service.finish(*record);
    delete this;
}

void BackgroundHoldsService::finish(Record& record) noexcept {
    core::ContractCallback freed;
    {
        const std::scoped_lock lock(mutex);
        if (!record.ended) {
            record.ended = true;
            std::erase_if(active, [&record](const std::shared_ptr<Record>& each) { return each.get() == &record; });
            if (active.empty() && begun && !expiring) {
                functions.end();
                begun = false;
            }
        }

        if (!record.expiring && std::this_thread::get_id() == frameThread) {
            freed = std::move(record.expired);
        }
    }
}

// Every hold ends before its expiry runs, so a hold that the expiry releases ends nothing twice, and the task ends once the expiries returned, as the system requires.
void BackgroundHoldsService::expire() noexcept {
    std::vector<std::shared_ptr<Record>> ended;
    {
        const std::scoped_lock lock(mutex);
        expiring = true;
        ended.swap(active);
        for (const std::shared_ptr<Record>& record : ended) {
            record->ended = true;
            record->expiring = true;
        }
    }

    for (const std::shared_ptr<Record>& record : ended) {
        const HaylenPlatformBackgroundHoldsExpired form = BackgroundHoldsClient::Expired::toC({.reason = record->reason});
        try {
            record->expired.invoke(form.header);
        } catch (const std::exception& error) {
            core::Log::error("The hold of the time in the background for \"{}\" failed to hear that the system ended that time: {}", record->reason, error.what());
        }
    }

    std::vector<core::ContractCallback> freed;
    {
        const std::scoped_lock lock(mutex);
        for (const std::shared_ptr<Record>& record : ended) {
            record->expiring = false;
            if (std::this_thread::get_id() == frameThread) {
                freed.push_back(std::move(record->expired));
            }
        }

        if (begun) {
            functions.end();
            begun = false;
        }

        expiring = false;
    }
}

} // namespace haylen::platform
