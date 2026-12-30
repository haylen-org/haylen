#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <ostream>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "common/CommandLine.hpp"
#include "content/ContentBuilder.hpp"
#include "content/KeyStore.hpp"
#include "content/ReleaseInspector.hpp"
#include "content/format/Manifest.hpp"
#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/core/AppConfig.hpp"

namespace haylen::tools::content {

// The command line of `haylen-content`, the host tool that the tooling runs from the desktop SDK to create the keys of apps, to build, verify, stage, inspect, compare, publish and compact their protected releases with the format library of the engine, to write the bootstrap that a release build compiles in and the shader packages of 3D of an app, to leave out of its other shader packages what its platform never reads, and to tell the features of the shaders of 3D that an app leaves out. Every command of releases takes the key folder of the app it works on, and nothing it prints holds a key.
class ContentTool final {
  public:
    ContentTool(std::ostream& output, std::ostream& errors);

    // Runs a command line without the name of the tool, and returns the exit code of the process.
    int run(std::span<const std::string> arguments);

  private:
    // A compaction keeps the current generation of every channel and the one before it, which apps that are still downloading it need.
    static constexpr std::uint64_t kDefaultKeep = 2;

    // The plugin that draws in 3D, without which an app carries no shader of 3D.
    static constexpr std::string_view kRenderer3D = "haylen.graphics3d";

    void dispatch(std::span<const std::string> arguments);
    void runKeys(common::CommandLine& arguments);
    void runBuild(common::CommandLine& arguments);
    void runVerify(common::CommandLine& arguments);
    void runStage(common::CommandLine& arguments);
    void runInspect(common::CommandLine& arguments);
    void runDiff(common::CommandLine& arguments);
    void runPublish(common::CommandLine& arguments);
    void runCompact(common::CommandLine& arguments);
    void runBootstrap(common::CommandLine& arguments);
    void runShaders(common::CommandLine& arguments);
    void runTrim(common::CommandLine& arguments);
    void runFeatures(common::CommandLine& arguments);

    void printKeys(const KeyStore& store);
    void printDomain(const ReleaseInspector::Domain& domain, bool chunks);
    void printStatistics(haylen::content::Manifest::Domain domain, const haylen::content::ContentBuilder::Statistics& statistics);

    [[nodiscard]] static ReleaseInspector makeInspector(const KeyStore& store);

    // The delivery rules of the app folder, with the rules that name preload groups replaced by the entries of the groups.
    [[nodiscard]] static core::AppConfig::Content readDeliveryRules(const std::filesystem::path& app);
    [[nodiscard]] static graphics3d::Features3D readFeatures(const std::filesystem::path& app);
    // The shader packages of 3D, by their paths, whose code an app needs before it starts, by the features of 3D of its `haylen.json`.
    [[nodiscard]] static std::set<std::string, std::less<>> listStartShaders(const std::filesystem::path& app);
    // Reads the languages that an app needs of its shader packages from `--languages`, the names of the shader compiler joined by commas, as the numbers of their targets, or nothing for every language.
    [[nodiscard]] static std::optional<std::vector<std::uint8_t>> takeTargets(common::CommandLine& arguments);
    // Reads the suffixes of compiled code of `--compiled-code`.
    [[nodiscard]] static std::vector<std::string> readSuffixes(std::string_view list);

    // Names the kind of a file of a catalog in reports, such as `Lua bytecode`.
    [[nodiscard]] static std::string_view describeKind(haylen::content::Catalog::Kind kind) noexcept;

    std::ostream& output;
    std::ostream& errors;
};

} // namespace haylen::tools::content
