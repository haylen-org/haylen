#include "platform/MainThreadService.hpp"

#include <exception>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ExceptionText.hpp"

namespace haylen::platform {

MainThreadService::MainThreadService(Functions value) noexcept : functions(std::move(value)) {}

// The record holds the work before anything can fail, so a refused work is released too.
void MainThreadService::run(HaylenCallback work, const MainThreadClient::Options& options) {
    auto record = std::make_shared<Record>(Record{.work = core::ContractCallback(work), .owner = {}, .failure = nullptr});
    if (!record->work.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A work for the main thread needs the callback that runs it.");
    }

    record->owner = functions.lifetimes().toLifetime(options.owner);
    functions.dispatch([this, record] { perform(record); });
}

// A work whose owner ended before it starts is dropped, and a work that started runs to its end, as a job does.
void MainThreadService::perform(const std::shared_ptr<Record>& record) {
    if (!record->owner.isEnded()) {
        try {
            const HaylenPlatformMainThreadRun arguments = MainThreadClient::Run::toC({.frameThread = functions.frameOnMain, .next = nullptr});
            record->work.invoke(arguments.header);
        } catch (...) {
            record->failure = std::current_exception();
        }
    }

    if (functions.frameOnMain) {
        finish(record);
        return;
    }

    functions.post([record] { finish(record); });
}

void MainThreadService::finish(const std::shared_ptr<Record>& record) {
    record->work.release();
    if (record->failure == nullptr) {
        return;
    }

    try {
        std::rethrow_exception(record->failure);
    } catch (const std::exception& error) {
        throw std::runtime_error(std::string("A work that a plugin ran on the main thread failed: ") + core::ExceptionText::describe(error));
    }
}

} // namespace haylen::platform
