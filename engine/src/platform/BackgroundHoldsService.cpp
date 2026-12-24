#include "platform/BackgroundHoldsService.hpp"

#include <exception>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::platform {

// The record holds the expiry before anything can fail, so a refused hold releases it too, and the owner hears of the hold only once the hold lasts, so an owner that ends at once ends it.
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

    const core::Lifetime owner = functions.lifetimes().toLifetime(options.owner);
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
        throw core::ContractError(HAYLEN_RESULT_FAILED, "The system gives the app no more time in the background, so what it started there may halt until the app comes back.");
    }

    core::Connection ending = owner.onEnd([this, record] { finish(record); });
    {
        const std::scoped_lock lock(mutex);
        record->ending = std::move(ending);
    }

    auto* made = new Hold(*this, record);
    return made->getClient();
}

void BackgroundHoldsService::Hold::release() noexcept {
    service.finish(record);
    delete this;
}

// A hold that ends on another thread goes to the frame thread with the task that holds it, so its expiry goes there too.
void BackgroundHoldsService::finish(const std::shared_ptr<Record>& record) noexcept {
    bool onFrameThread = false;
    {
        const std::scoped_lock lock(mutex);
        if (!record->ended) {
            record->ended = true;
            std::erase(active, record);
            if (active.empty() && begun && !expiring) {
                functions.end();
                begun = false;
            }
        }

        onFrameThread = std::this_thread::get_id() == frameThread;
        if (onFrameThread) {
            record->ending.disconnect();
        }
    }

    if (!onFrameThread) {
        functions.post([this, held = std::vector{record}] { retire(held); });
    }
}

// Every hold ends before its expiry runs, so a hold that the expiry releases ends nothing twice, and the task ends once the expiries returned, as the system requires. The holds that ended keep their expiries alive while they run.
void BackgroundHoldsService::expire() noexcept {
    std::vector<std::shared_ptr<Record>> ended;
    {
        const std::scoped_lock lock(mutex);
        expiring = true;
        ended.swap(active);
        for (const std::shared_ptr<Record>& record : ended) {
            record->ended = true;
        }
    }

    for (const std::shared_ptr<Record>& record : ended) {
        const HaylenPlatformBackgroundHoldsExpired form = BackgroundHoldsClient::Expired::toC({.reason = record->reason});
        try {
            record->expired.invoke(form.header);
        } catch (const std::exception& error) {
            core::Log::error("The hold of the time in the background for \"{}\" failed to hear that the system ended that time: {}", record->reason, core::ExceptionText::describe(error));
        }
    }

    bool onFrameThread = false;
    {
        const std::scoped_lock lock(mutex);
        onFrameThread = std::this_thread::get_id() == frameThread;
        if (onFrameThread) {
            for (const std::shared_ptr<Record>& record : ended) {
                record->ending.disconnect();
            }
        }

        if (begun) {
            functions.end();
            begun = false;
        }

        expiring = false;
    }

    if (!onFrameThread) {
        functions.post([this, held = std::move(ended)] { retire(held); });
    }
}

void BackgroundHoldsService::retire(const std::vector<std::shared_ptr<Record>>& records) noexcept {
    const std::scoped_lock lock(mutex);
    for (const std::shared_ptr<Record>& record : records) {
        record->ending.disconnect();
    }
}

} // namespace haylen::platform
