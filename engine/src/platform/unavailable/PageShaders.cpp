#include "platform/PageShaders.hpp"

namespace haylen::platform {

std::shared_ptr<const io::Package> PageShaders::open(gpu::Api) {
    return nullptr;
}

void PageShaders::prepare(gpu::Api) {}

} // namespace haylen::platform
