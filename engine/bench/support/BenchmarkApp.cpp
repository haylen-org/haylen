#include "support/BenchmarkApp.hpp"

#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "platform/EmbeddingService.hpp"
#include "platform/Player.hpp"

namespace haylen::bench {

BenchmarkApp::BenchmarkApp(std::filesystem::path dataDirectory) : device(std::move(dataDirectory)) {}

// The process starts once the device took its GPU device maker, since the window opens its device as the app starts.
core::Engine& BenchmarkApp::play(std::shared_ptr<io::Package> package, ApplicationMaker maker) {
    if (process != nullptr) {
        throw std::logic_error("A benchmark app plays one package.");
    }

    device.setPackage(std::move(package));
    process = std::make_unique<platform::Process>(device.getRuntime(std::move(maker), &BenchmarkApp::configureProcess, &BenchmarkApp::getAppPlugins, &BenchmarkApp::addNativeLibraries));
    platform::EmbeddingService& embedding = process->getEmbedding();
    if (!embedding.launch(core::EmbeddingClient::Phase::Early) || !embedding.launch(core::EmbeddingClient::Phase::Platform)) {
        throw std::runtime_error("The process of the benchmark ended before its app started.");
    }

    const std::vector<HaylenString> arguments{core::ContractValues::toC(std::string_view("haylen-benchmark"))};
    embedding.create({.arguments = arguments});
    embedding.start();

    core::Engine* engine = platform::Player::getEngine();
    if (engine == nullptr) {
        throw std::runtime_error("The app of the benchmark could not start.");
    }

    return *engine;
}

// A benchmark times its app alone, so its process starts no plugins of its own, its engines add no plugins of an app and it links no native library.
void BenchmarkApp::configureProcess(core::PluginSet&) {}

std::span<const core::AppPlugins::Entry> BenchmarkApp::getAppPlugins() {
    return {};
}

void BenchmarkApp::addNativeLibraries(platform::NativeLibraries&) {}

} // namespace haylen::bench
