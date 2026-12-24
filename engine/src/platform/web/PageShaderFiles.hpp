#pragma once

#include <cstdint>
#include <span>
#include <string>

namespace haylen::platform::web {

// The files of the shader packages of 3D that the page downloads through `HaylenShaderFiles` of the runtime script, each one once for the page and kept as the bytes that came.
class PageShaderFiles final {
  public:
    enum class State : std::uint8_t {
        Waiting,
        Arrived,
        Failed,
    };

    PageShaderFiles() = delete;

    // Tells where the file stands, and starts its download the first time. The version, which the index gives every file but itself, keeps the browser from taking a file of another build from its cache.
    [[nodiscard]] static State request(const std::string& name, const std::string& version);

    // The size and the bytes of a file that arrived, whose range lies inside it.
    [[nodiscard]] static std::uint64_t getSize(const std::string& name);
    static void read(const std::string& name, std::uint64_t offset, std::span<std::uint8_t> target);

    // The sentence for a file that did not download, with its address and the reason.
    [[nodiscard]] static std::string describeFailure(const std::string& name);

    // Lets the next request of every file that failed download it again.
    static void forgetFailures();
};

} // namespace haylen::platform::web
