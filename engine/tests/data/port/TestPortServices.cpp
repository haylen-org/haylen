#include "TestPortServices.hpp"

#include <stdexcept>
#include <utility>

#include "TestPortDisplays.hpp"
#include "TestPortSystem.hpp"
#include "TestPortUserData.hpp"

namespace haylen::platform {

port::Process::Runtime TestPortServices::create(const std::filesystem::path& executableFolder, std::shared_ptr<TestPortAudioOutput> audio, std::shared_ptr<TestPortWindowService> window) {
    port::Process::Runtime runtime{.provisions = {}, .openBundledPackage = [executableFolder] { return openBundledPackage(executableFolder); }};
    runtime.provisions.push_back(port::Provision::of(std::move(window)));
    runtime.provisions.push_back(port::Provision::of(std::make_shared<TestPortSystem>()));
    runtime.provisions.push_back(port::Provision::of(std::make_shared<TestPortUserData>()));
    runtime.provisions.push_back(port::Provision::of(std::make_shared<TestPortDisplays>()));
    runtime.provisions.push_back(port::Provision::of(std::move(audio)));
    return runtime;
}

// The player of the port plays the package that its command line names, and an app that `haylen_add_app` built plays the one next to it.
std::shared_ptr<io::Package> TestPortServices::openBundledPackage(const std::filesystem::path& executableFolder) {
    const std::filesystem::path folder = executableFolder / "app";
    if (!std::filesystem::is_directory(folder)) {
        throw std::runtime_error("The test port finds no app in \"" + folder.string() + "\". Name the package of an app on the command line, or build the app with \"haylen_add_app\".");
    }

    return io::Package::openDirectory(folder);
}

} // namespace haylen::platform
