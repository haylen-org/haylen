#include "gpu/CodeCache.hpp"

#include "haylen/core/SerialQueue.hpp"

namespace haylen::gpu {

CodeCache::CodeCache(const std::optional<PipelineFile::Location>& location, const PipelineFile::Driver& driver) : file(location, driver, PipelineFile::Content::Code), shared(std::make_shared<Shared>(file.read())) {}

void CodeCache::keep(core::SerialQueue& queue) {
    const std::uint64_t compiled = getCounts().compiled;
    if (compiled == kept) {
        return;
    }

    kept = compiled;
    file.write(queue, [held = shared] { return held->store.toBytes(PipelineFile::kMaxSize); });
}

} // namespace haylen::gpu
