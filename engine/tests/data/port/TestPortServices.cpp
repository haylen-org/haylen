#include "TestPortServices.hpp"

#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "TestPortDisplays.hpp"
#include "TestPortStoreFiles.hpp"
#include "TestPortSystem.hpp"
#include "TestPortUserData.hpp"
#include "haylen/content/Bootstrap.hpp"
#include "haylen/content/BundledPackage.hpp"

namespace haylen::platform {

port::Process::Runtime TestPortServices::create(const std::filesystem::path& executableFolder, std::shared_ptr<TestPortAudioOutput> audio, std::shared_ptr<TestPortWindowService> window) {
    port::Process::Runtime runtime{.provisions = {}, .openBundledPackage = [executableFolder] { return openBundledPackage(executableFolder); }, .openNotices = [executableFolder] { return io::Package::openDirectory(executableFolder / "licenses"); }};
    runtime.provisions.push_back(port::Provision::of(std::move(window)));
    runtime.provisions.push_back(port::Provision::of(std::make_shared<TestPortSystem>()));
    runtime.provisions.push_back(port::Provision::of(std::make_shared<TestPortUserData>()));
    runtime.provisions.push_back(port::Provision::of(std::make_shared<TestPortDisplays>()));
    runtime.provisions.push_back(port::Provision::of(std::move(audio)));
    return runtime;
}

// The player of the port plays the package that its command line names, and an app that `haylen_add_app` built plays the one next to it, a protected release with its content store in a folder of the port.
std::shared_ptr<io::Package> TestPortServices::openBundledPackage(const std::filesystem::path& executableFolder) {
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
