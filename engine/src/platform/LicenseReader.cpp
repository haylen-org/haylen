#include "platform/LicenseReader.hpp"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <iterator>
#include <mutex>
#include <string>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::platform {

// One read of the licenses, which the callbacks of its files share, from whichever threads the platform answers on. Its first failure ends it, and what arrives later changes nothing.
class LicenseReader::Reading final : public std::enable_shared_from_this<Reading> {
  public:
    Reading(NoticesClient platformFiles, Callback value) : files(platformFiles), callback(std::move(value)) {}

    void start() {
        request(std::string(kIndex), [this](std::string_view text) { readTexts(text); });
    }

    [[nodiscard]] bool isDone() {
        const std::scoped_lock lock(mutex);
        return failure.has_value() || remaining == 0;
    }

    // Hands the licenses over once the read is done, when no callback of its files changes them any more.
    void finish() {
        std::unique_lock lock(mutex);
        std::vector<License> found = failure ? std::vector<License>() : std::move(licenses);
        std::optional<core::ContractError> reason = failure;
        lock.unlock();
        callback(std::move(found), std::move(reason));
    }

  private:
    // Asks the platform for a file. The callback keeps the reading alive until the platform lets it go.
    void request(const std::string& file, std::function<void(std::string_view text)> take) {
        // clang-format off
        run([&] {
            files.read(file, core::ContractCallback::make<NoticesClient::Contents>([self = shared_from_this(), take = std::move(take)](const NoticesClient::Contents& contents) {
                self->run([&] {
                    if (!contents.message.empty()) {
                        throw core::ContractError(HAYLEN_RESULT_FAILED, std::string(contents.message));
                    }

                    take(contents.text);
                });
            }));
        });
        // clang-format on
    }

    void readTexts(std::string_view text) {
        const core::Json document = core::JsonReader::parse(text, kIndex);
        const core::JsonReader index(document, kIndex);
        index.requireList();

        std::vector<std::string> names;
        std::vector<License> listed;
        for (std::size_t position = 0; position < index.size(); ++position) {
            const core::JsonReader entry = index.item(position);
            names.push_back(entry.at("file").readText());
            listed.push_back({.name = entry.at("name").readText(), .license = entry.at("license").readText(), .text = {}});
        }

        {
            const std::scoped_lock lock(mutex);
            licenses = std::move(listed);
            remaining = names.size();
        }
        for (std::size_t position = 0; position < names.size(); ++position) {
            request(names[position], [this, position](std::string_view content) { keep(position, content); });
        }
    }

    void keep(std::size_t position, std::string_view text) {
        const std::scoped_lock lock(mutex);
        if (failure) {
            return;
        }

        licenses[position].text = text;
        --remaining;
    }

    void run(const std::function<void()>& step) {
        try {
            step();
        } catch (const core::ContractError& error) {
            fail(error);
        } catch (const std::exception& error) {
            fail(core::ContractError(HAYLEN_RESULT_FAILED, core::ExceptionText::describe(error)));
        }
    }

    void fail(core::ContractError error) {
        const std::scoped_lock lock(mutex);
        if (!failure && remaining != 0) {
            failure.emplace(std::move(error));
        }
    }

    NoticesClient files;
    Callback callback;
    std::mutex mutex;
    std::vector<License> licenses;
    // The texts still to arrive, or one for the index until it did.
    std::size_t remaining = 1;
    std::optional<core::ContractError> failure;
};

LicenseReader::LicenseReader(core::JobSystem& owningJobs, NoticesClient platformNotices) : jobs(owningJobs), notices(platformNotices) {}

void LicenseReader::read(Callback callback) {
    const auto reading = std::make_shared<Reading>(notices, std::move(callback));
    readings.push_back(reading);
    jobs.schedule([reading] { reading->start(); }, {.pool = core::JobSystem::Pool::Io});
}

// A callback may read the licenses again, so the reads that ended leave the list before their callbacks run.
bool LicenseReader::pump() {
    const auto ended = std::ranges::stable_partition(readings, [](const std::shared_ptr<Reading>& reading) { return !reading->isDone(); });
    if (ended.empty()) {
        return false;
    }

    const std::vector<std::shared_ptr<Reading>> done(std::make_move_iterator(ended.begin()), std::make_move_iterator(ended.end()));
    readings.erase(ended.begin(), ended.end());
    for (const std::shared_ptr<Reading>& reading : done) {
        reading->finish();
    }

    return true;
}

} // namespace haylen::platform
