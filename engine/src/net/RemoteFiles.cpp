#include "haylen/net/RemoteFiles.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::net {

RemoteFiles::RemoteFiles(Setup value) : setup(std::move(value)) {}

bool RemoteFiles::isRemote(std::string_view address) noexcept {
    return address.starts_with("http://") || address.starts_with("https://");
}

void RemoteFiles::requireOptions(const RemoteFile::Options& options) {
    if (options.readAheadBytes < RemoteFile::kReadyBytes) {
        throw std::invalid_argument(std::format("The read-ahead of a file of the network must be at least {} bytes.", RemoteFile::kReadyBytes));
    }

    if (options.cacheBytes / 2 < options.readAheadBytes + RemoteFile::kBlockBytes) {
        throw std::invalid_argument(std::format("The cache of a file of the network must hold twice its read-ahead of {} bytes and a block more, so it needs at least {} bytes.", options.readAheadBytes, 2 * (options.readAheadBytes + RemoteFile::kBlockBytes)));
    }

    if (options.timeout.count() <= 0) {
        throw std::invalid_argument("The timeout of a file of the network must be longer than zero.");
    }
}

// The cache of every file is a temporary file of the storage of the app, which the storage removes when it opens after a crash.
std::shared_ptr<RemoteFile> RemoteFiles::start(const std::string& address, const RemoteFile::Options& options) {
    if (!isRemote(address)) {
        throw std::invalid_argument(std::format("The address \"{}\" is no \"http\" or \"https\" address.", address));
    }

    requireOptions(options);
    if (!setup.refusal.empty()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, setup.refusal);
    }

    std::uint64_t number = 0;
    {
        const std::scoped_lock lock(mutex);
        if (!closedReason.empty()) {
            throw RemoteFile::Error({.code = std::string(core::Failure::kCancelled), .message = closedReason});
        }

        number = ++opened;
    }

    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::filesystem::path cache = setup.folder / std::format("network-file-{}-{}.tmp", stamp, number);
    std::shared_ptr<RemoteFile> file = RemoteFile::make(*this, address, options, cache);
    {
        const std::scoped_lock lock(mutex);
        std::erase_if(files, [](const std::weak_ptr<RemoteFile>& weak) { return weak.expired(); });
        files.push_back(file);
        if (!closedReason.empty()) {
            file->close(closedReason);
        }
    }

    file->start();
    return file;
}

std::shared_ptr<RemoteFile> RemoteFiles::open(const std::string& address, const RemoteFile::Options& options) {
    if (!setup.waits) {
        return openArrived(address, options);
    }

    if (setup.jobs.isFrameThread()) {
        throw std::runtime_error(std::format("The file \"{}\" comes from the network, so the frame thread never opens it. Open it with an asynchronous function, such as \"assets.loadAsync\".", address));
    }

    std::shared_ptr<RemoteFile> file = start(address, options);
    file->awaitAnswer();
    return file;
}

// The file that an open started waits for the answer of its server between the opens that ask for it, up to the timeout of the options of the first one.
std::shared_ptr<RemoteFile> RemoteFiles::openArrived(const std::string& address, const RemoteFile::Options& options) {
    const auto now = std::chrono::steady_clock::now();
    Arriving entry{.address = address, .deadline = now + options.timeout};
    {
        const std::scoped_lock lock(mutex);
        const auto found = std::ranges::find(arriving, address, &Arriving::address);
        if (found != arriving.end()) {
            entry = std::move(*found);
            arriving.erase(found);
        }
    }

    if (!entry.file) {
        entry.file = start(address, options);
    }

    const std::shared_ptr<RemoteFile> file = entry.file;
    try {
        file->awaitAnswer();
    } catch (const io::PackageReader::Waiting&) {
        if (now >= entry.deadline) {
            throw RemoteFile::Error({.code = std::string(RemoteFile::kTimeout), .message = std::format("The server of \"{}\" did not answer within {} seconds.", address, std::chrono::duration_cast<std::chrono::seconds>(options.timeout).count())});
        }

        const std::scoped_lock lock(mutex);
        arriving.push_back(std::move(entry));
        throw;
    }

    return file;
}

void RemoteFiles::update() {
    {
        const std::scoped_lock lock(mutex);
        const auto now = std::chrono::steady_clock::now();
        std::erase_if(arriving, [now](const Arriving& entry) { return entry.deadline + kForgotten <= now; });
        for (const std::weak_ptr<RemoteFile>& weak : files) {
            if (std::shared_ptr<RemoteFile> file = weak.lock()) {
                serving.push_back(std::move(file));
            }
        }
    }

    core::FailureList failures;
    for (const std::shared_ptr<RemoteFile>& file : serving) {
        failures.attempt([&file] { file->serve(); });
    }

    serving.clear();
    failures.raise();
}

void RemoteFiles::close(const std::string& reason) {
    std::vector<std::weak_ptr<RemoteFile>> open;
    {
        const std::scoped_lock lock(mutex);
        closedReason = reason;
        open = files;
    }

    for (const std::weak_ptr<RemoteFile>& weak : open) {
        if (const std::shared_ptr<RemoteFile> file = weak.lock()) {
            file->close(reason);
        }
    }
}

} // namespace haylen::net
