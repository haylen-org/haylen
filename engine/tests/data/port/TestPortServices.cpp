#include "TestPortServices.hpp"

#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

#include "TestPortDisplays.hpp"
#include "TestPortStoreFiles.hpp"
#include "TestPortSystem.hpp"
#include "TestPortUserData.hpp"
#include "haylen/content/Bootstrap.hpp"
#include "haylen/content/BundledPackage.hpp"
#include "haylen/io/Package.hpp"

namespace haylen::platform {

port::Services TestPortServices::create(std::filesystem::path executableFolder, std::shared_ptr<TestPortAudioOutput> audio, std::shared_ptr<TestPortWindowService> window) {
    const auto services = std::make_shared<TestPortServices>(std::move(executableFolder));
    return {.platform = services, .provisions = {port::Provision::of(std::move(window)), port::Provision::of(std::make_shared<TestPortSystem>()), port::Provision::of(std::make_shared<TestPortUserData>()), port::Provision::of(std::make_shared<TestPortDisplays>()), port::Provision::of(std::move(audio))}};
}

// The test port follows no theme, battery or languages of a system, so every app hears the defaults of the engine.
void TestPortServices::initialize() {}

void TestPortServices::shutdown() noexcept {}

// The player of the port plays the package that its command line names, and an app that `haylen_add_app` built plays the one next to it, a protected release with its content store in a folder of the port.
std::shared_ptr<io::Package> TestPortServices::openBundledPackage() {
    const std::filesystem::path folder = executableFolder / "app";
    if (!std::filesystem::is_directory(folder)) {
        throw std::runtime_error("The test port finds no app in \"" + folder.string() + "\". Name the package of an app on the command line, or build the app with \"haylen_add_app\".");
    }

    // clang-format off
    return content::BundledPackage::open(io::Package::openDirectory(folder), content::Bootstrap::find(), [](std::string_view identifier) {
        return std::make_unique<TestPortStoreFiles>(std::filesystem::temp_directory_path() / "haylen-test-port" / std::string(identifier) / "content");
    });
    // clang-format on
}

} // namespace haylen::platform
