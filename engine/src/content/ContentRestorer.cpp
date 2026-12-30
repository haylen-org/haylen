#include "content/ContentRestorer.hpp"

#include <utility>

#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::content {

ContentRestorer::ContentRestorer(core::JobSystem& system, Downloader& contentDownloader, std::shared_ptr<LostChunks> lostChunks, Downloader::Locator locator, std::function<void(const Error&)> failureListener) : jobs(system), downloader(contentDownloader), lost(std::move(lostChunks)), locate(std::move(locator)), onFailure(std::move(failureListener)) {
    // clang-format off
    lost->setBring([this, owner = lifetime.getLifetime()](LostChunks::Request request) {
        jobs.postToFrame([this, owner, request = std::move(request)]() mutable {
            if (!owner.isEnded()) {
                bring(std::move(request));
            }
        });
    });
    // clang-format on
}

ContentRestorer::~ContentRestorer() {
    lost->setBring({});
}

void ContentRestorer::resume() {
    for (LostChunks::Request& request : std::exchange(failed, {})) {
        bring(std::move(request));
    }
}

void ContentRestorer::bring(LostChunks::Request request) {
    const std::shared_ptr<const ShardSet> shards = request.shards;
    const std::vector<Catalog::Chunk> chunks = request.chunks;
    // clang-format off
    downloader.fetch(shards, chunks, locate, {
        .onComplete = [this, owner = lifetime.getLifetime(), request = std::move(request)](const core::Result<void, Error>& brought) mutable {
            if (!owner.isEnded()) {
                finish(std::move(request), brought);
            }
        },
    }, Downloader::Priority::Foreground, Downloader::Use::Read);
    // clang-format on
}

void ContentRestorer::finish(LostChunks::Request request, const core::Result<void, Error>& brought) {
    if (brought.isOk()) {
        // The code of a shader decodes in a later frame, and again when another program needs it, so it stays readable for the whole run.
        std::vector<Digest> shaders;
        for (const Catalog::Chunk& chunk : request.chunks) {
            if (chunk.language != gpu::Language::None) {
                shaders.push_back(chunk.storedId);
            }
        }

        request.shards->getStore()->pin(shaders);
        lost->finish(request);
        return;
    }

    const Error& failure = brought.getFailure();
    if (failure.isRetryable()) {
        core::Log::warning("Content that left the device while the app uses it did not come back, so it comes down again once the content server is within reach. {}", failure.what());
        failed.push_back(std::move(request));
        onFailure(failure);
        return;
    }

    core::Log::error("Content that left the device while the app uses it cannot come back. {}", failure.what());
    lost->refuse(request);
}

} // namespace haylen::content
