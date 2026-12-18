#include "TestPortServices.hpp"

#include <stdexcept>

#include "TestPortDisplays.hpp"
#include "TestPortSystem.hpp"
#include "TestPortUserData.hpp"
#include "haylen/io/Package.hpp"

namespace haylen::platform {

port::Services TestPortServices::create(std::filesystem::path executableFolder, std::shared_ptr<TestPortAudioOutput> audio, std::shared_ptr<TestPortWindowService> window) {
    const auto services = std::make_shared<TestPortServices>(std::move(executableFolder));
    return {.platform = services, .provisions = {port::Provision::of(std::move(window)), port::Provision::of(std::make_shared<TestPortSystem>()), port::Provision::of(std::make_shared<TestPortUserData>()), port::Provision::of(std::make_shared<TestPortDisplays>()), port::Provision::of(std::move(audio))}};
}

// The test port follows no theme, battery or languages of a system, so every app hears the defaults of the engine.
void TestPortServices::initialize() {}

void TestPortServices::shutdown() noexcept {}

// The player of the port plays the package that its command line names, and an app that `haylen_add_app` built plays the one next to it.
std::shared_ptr<io::Package> TestPortServices::openBundledPackage() {
    const std::filesystem::path folder = executableFolder / "app";
    if (!std::filesystem::is_directory(folder)) {
        throw std::runtime_error("The test port finds no app in \"" + folder.string() + "\". Name the package of an app on the command line, or build the app with \"haylen_add_app\".");
    }

    return io::Package::openDirectory(folder);
}

} // namespace haylen::platform
