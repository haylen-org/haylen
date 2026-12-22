#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "content/ContentBuilder.hpp"
#include "content/KeyStore.hpp"
#include "content/ReleaseInspector.hpp"
#include "content/format/Manifest.hpp"
#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/core/AppConfig.hpp"

namespace haylen::tools::content {

// The command line of `haylen-content`, the host tool that the tooling runs from the desktop SDK to create the keys of apps, to build, verify, inspect, compare, publish and compact their protected releases with the format library of the engine, to tell the features of the shaders of 3D that an app leaves out, to convert the OpenEXR images of apps into KTX2 textures, and to bake the convex hulls of the colliders and the pieces of the breakable nodes of their glTF files. Every command of releases takes the key folder of the app it works on, and nothing it prints holds a key.
class ContentTool final {
  public:
    ContentTool(std::ostream& output, std::ostream& errors);

    // Runs a command line without the name of the tool, and returns the exit code of the process.
    int run(std::span<const std::string> arguments);

  private:
    // A compaction keeps the current generation of every channel and the one before it, which apps that are still downloading it need.
    static constexpr std::uint64_t kDefaultKeep = 2;

    // The words of a command line: the positional arguments in order and the options by name, each of which a command takes once.
    class Arguments final {
      public:
        explicit Arguments(std::span<const std::string> words);

        [[nodiscard]] std::string takePositional(std::string_view name);
        [[nodiscard]] std::string takeOption(std::string_view name);
        [[nodiscard]] std::optional<std::string> takeOptional(std::string_view name);
        [[nodiscard]] std::optional<std::uint64_t> takeOptionalNumber(std::string_view name);
        [[nodiscard]] std::uint64_t takeNumber(std::string_view name);
        [[nodiscard]] bool takeFlag(std::string_view name);

        // Throws for the words that no part of the command took.
        void finish() const;

      private:
        std::vector<std::string> positionals;
        std::map<std::string, std::string, std::less<>> options;
        std::vector<std::string> flags;
    };

    void runKeys(Arguments& arguments);
    void runBuild(Arguments& arguments);
    void runVerify(Arguments& arguments);
    void runStage(Arguments& arguments);
    void runInspect(Arguments& arguments);
    void runDiff(Arguments& arguments);
    void runPublish(Arguments& arguments);
    void runCompact(Arguments& arguments);
    void runBootstrap(Arguments& arguments);
    void runCollision(Arguments& arguments);
    void runFracture(Arguments& arguments);
    void runShaders(Arguments& arguments);
    void runFeatures(Arguments& arguments);
    void runTexture(Arguments& arguments);

    void printKeys(const KeyStore& store);
    void printDomain(const ReleaseInspector::Domain& domain, bool chunks);
    void printStatistics(haylen::content::Manifest::Domain domain, const haylen::content::ContentBuilder::Statistics& statistics);

    [[nodiscard]] static ReleaseInspector makeInspector(const KeyStore& store);

    // Reads the options of a bake through the type that describes them, each from the option of the command named after its property in dashes, such as `--max-hulls` for `maxHulls`, within the range of the property, and keeps the default of every other.
    template <typename Options> [[nodiscard]] static Options readBake(Arguments& arguments);
    [[nodiscard]] static std::string toOptionName(std::string_view property);

    // The delivery rules of the app folder, with the rules that name preload groups replaced by the entries of the groups.
    [[nodiscard]] static core::AppConfig::Content readDeliveryRules(const std::filesystem::path& app);
    [[nodiscard]] static graphics3d::Features3D readFeatures(const std::filesystem::path& app);
    // A failure of the file system in plain words, with the path it concerns and the reason of the system, without the name of the operation of the standard library.
    [[nodiscard]] static std::string describeFileSystem(const std::filesystem::filesystem_error& error);
    // Reads the suffixes of compiled code of `--compiled-code`.
    [[nodiscard]] static std::vector<std::string> readSuffixes(std::string_view list);

    // Names the kind of a file of a catalog in reports, such as `Lua bytecode`.
    [[nodiscard]] static std::string_view describeKind(haylen::content::Catalog::Kind kind) noexcept;

    std::ostream& output;
    std::ostream& errors;
};

} // namespace haylen::tools::content
