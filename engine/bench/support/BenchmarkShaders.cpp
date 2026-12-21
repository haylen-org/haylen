#include "support/BenchmarkShaders.hpp"

#include "platform/SdkShaders.hpp"

namespace haylen::bench {

std::optional<std::filesystem::path> BenchmarkShaders::find() {
    return platform::SdkShaders::find();
}

} // namespace haylen::bench
