#include "core/kernel/ContractApplication.hpp"

#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/io/Package.hpp"

namespace haylen::core {

// The runtime reaches the engine through the services of its plugin, so the application hands it only the entry of the app.
void ContractApplication::start(Engine& engine) {
    const io::Package& package = engine.getPackage();
    if (!package.exists(entry)) {
        throw std::runtime_error("The app has no \"" + entry + "\", the entry of the apps of its kind. Add the file to the app.");
    }

    const std::vector<std::uint8_t> source = package.read(entry);
    runtime.start(std::as_bytes(std::span(source)));
}

void ContractApplication::stop(Engine&) {
    runtime.stop();
}

} // namespace haylen::core
