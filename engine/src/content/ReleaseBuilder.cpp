#include "content/ReleaseBuilder.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <map>
#include <stdexcept>
#include <system_error>
#include <utility>

#include "content/ReleasePackage.hpp"
#include "content/format/Catalog.hpp"
#include "content/format/ManifestWriter.hpp"
#include "graphics/ShaderPackage.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/gpu/Language.hpp"
#include "haylen/graphics/ShaderPackageError.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::content {

ReleaseBuilder::ReleaseBuilder(std::shared_ptr<const KeyRing> contentKeys, const Digest& activeKeyId, std::shared_ptr<const SigningKey> signing, std::shared_ptr<const RecordCache> recordCache) : keys(std::move(contentKeys)), activeKey(keys->get(activeKeyId)), signingKey(std::move(signing)), cache(std::move(recordCache)) {}

ReleaseBuilder::Result ReleaseBuilder::build(const io::Package& app, const ModuleCompiler& compiler, const std::filesystem::path& output, const std::optional<std::filesystem::path>& earlier, const Options& options) const {
    core::AppConfig config = core::AppConfig::fromPackageKeepingSections(app);
    config.content.expandGroups(app);

    if (std::filesystem::exists(output)) {
        throw std::invalid_argument("The release folder \"" + output.generic_string() + "\" exists already. Build into a new folder.");
    }

    EarlierFiles files = earlier ? findEarlierFiles(*earlier) : EarlierFiles{};
    const bool startsAnew = !files.empty() && !hasThisFormat(files);
    if (startsAnew) {
        files.clear();
    }

    std::filesystem::create_directories(output);
    return {.app = buildRelease(app, compiler, config, Manifest::Domain::App, output, files, options), .content = buildRelease(app, compiler, config, Manifest::Domain::Content, output, files, options), .startsAnew = startsAnew};
}

// The manifests name the formats of the shards and of the catalog too, so they tell for the whole release.
bool ReleaseBuilder::hasThisFormat(const EarlierFiles& files) const {
    try {
        for (const std::string_view manifest : {ReleasePackage::kAppManifestFile, ReleasePackage::kContentManifestFile}) {
            static_cast<void>(readManifest(files.at(std::string(manifest))));
        }
    } catch (const Error& error) {
        if (error.getCode() == Error::Code::UnsupportedVersion) {
            return false;
        }

        throw;
    }

    return true;
}

ReleaseBuilder::EarlierFiles ReleaseBuilder::findEarlierFiles(const std::filesystem::path& folder) {
    if (!std::filesystem::is_directory(folder)) {
        throw std::invalid_argument("The folder \"" + folder.generic_string() + "\" of the previous release does not exist.");
    }

    EarlierFiles files;
    for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(folder)) {
        const std::string name = entry.path().filename().string();
        const bool manifest = name == ReleasePackage::kAppManifestFile || name == ReleasePackage::kContentManifestFile;
        if (!entry.is_regular_file() || (!manifest && entry.path().extension() != ShardReference::kExtension)) {
            continue;
        }

        if (!files.emplace(name, entry.path()).second && manifest) {
            throw std::invalid_argument("The folder \"" + folder.generic_string() + "\" holds \"" + name + "\" more than once, so it holds more than one release. Name the folder of one release.");
        }
    }

    for (const std::string_view manifest : {ReleasePackage::kAppManifestFile, ReleasePackage::kContentManifestFile}) {
        if (!files.contains(std::string(manifest))) {
            throw std::invalid_argument("The folder \"" + folder.generic_string() + "\" holds no \"" + std::string(manifest) + "\", so it holds no release to follow.");
        }
    }

    return files;
}

ReleaseBuilder::Domain ReleaseBuilder::buildRelease(const io::Package& app, const ModuleCompiler& compiler, const core::AppConfig& config, Manifest::Domain domain, const std::filesystem::path& output, const EarlierFiles& earlier, const Options& options) const {
    const std::string_view manifestFile = ReleasePackage::getManifestFile(domain);
    std::optional<Manifest> previous;
    if (!earlier.empty()) {
        previous = readManifest(earlier.at(std::string(manifestFile)));
    }

    // A release that ships with one build of the app serves that build alone, so it names no previous manifest and no channel.
    Manifest::Envelope envelope{.domain = domain, .application = Manifest::identifyApplication(config.identifier), .profile = options.profile, .generation = options.generation, .minimumAppBuild = options.appBuild, .maximumAppBuild = options.appBuild};
    std::vector<ContentBuilder::Input> inputs = listFiles(app, config, domain);
    std::unique_ptr<io::MemoryPackage> compiled;
    if (domain == Manifest::Domain::App) {
        compiled = compileModules(app, compiler, options.compiledCode, inputs);
        for (ContentBuilder::Input& input : inputs) {
            if (!input.sections.empty() && io::Path::isInside(input.path, io::Path::kShadersFolder) && !options.startShaders.contains(input.path)) {
                input.delivery = Delivery::OnDemand;
            }
        }

        envelope.moduleAbi = compiler.getAbi();
    }

    DomainBuild built = buildDomain(compiled ? *compiled : app, std::move(inputs), std::move(envelope), previous ? &*previous : nullptr, earlier, output, options.shardTarget);
    for (std::size_t shard = 0; shard < built.result.keptShards; ++shard) {
        keepShard(earlier.at(built.result.shards[shard].getFileName()), output, built.result.shards[shard]);
    }

    std::ofstream stream(output / manifestFile, std::ios::binary | std::ios::trunc);
    stream.write(reinterpret_cast<const char*>(built.manifest.data()), static_cast<std::streamsize>(built.manifest.size()));
    stream.close();
    if (!stream) {
        throw std::runtime_error("The manifest \"" + (output / manifestFile).generic_string() + "\" could not be written.");
    }

    const VerifyingKey trusted = signingKey->getVerifyingKey();
    const Digest id = Manifest::read(std::move(built.manifest), std::span(&trusted, 1)).getId();
    return {.manifest = id, .shards = std::move(built.result.shards), .keptShards = built.result.keptShards, .statistics = built.result.statistics};
}

ReleaseBuilder::DomainBuild ReleaseBuilder::buildDomain(const io::Package& source, std::vector<ContentBuilder::Input> inputs, Manifest::Envelope envelope, const Manifest* earlier, const EarlierFiles& files, const std::filesystem::path& folder, std::uint64_t shardTarget) const {
    ContentBuilder builder(folder, activeKey, shardTarget, cache);
    if (earlier != nullptr) {
        const Manifest::Envelope& before = earlier->getEnvelope();
        if (before.domain != envelope.domain || before.application != envelope.application) {
            throw std::invalid_argument("The earlier manifest \"" + earlier->getId().toHex() + "\" belongs to another app or domain, so the build cannot reuse it.");
        }

        std::vector<bool> held;
        for (const ShardReference& shard : before.shards) {
            held.push_back(files.contains(shard.getFileName()));
        }

        builder.reuse(earlier->decryptCatalog(*keys), before.shards, held);
    }

    DomainBuild built{.result = builder.build(source, std::move(inputs))};
    envelope.shards = built.result.shards;
    built.manifest = ManifestWriter::write(std::move(envelope), built.result.catalog, *activeKey, *signingKey);
    return built;
}

Manifest ReleaseBuilder::readManifest(const std::filesystem::path& file) const {
    std::ifstream stream(file, std::ios::binary);
    if (!stream) {
        throw std::runtime_error("The manifest \"" + file.generic_string() + "\" could not be read.");
    }

    const VerifyingKey trusted = signingKey->getVerifyingKey();
    return Manifest::read({std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()}, std::span(&trusted, 1));
}

std::unique_ptr<io::MemoryPackage> ReleaseBuilder::compileModules(const io::Package& app, const ModuleCompiler& compiler, std::span<const std::string> compiledCode, std::vector<ContentBuilder::Input>& inputs) {
    std::map<std::string, std::vector<std::uint8_t>> files;
    for (ContentBuilder::Input& input : inputs) {
        std::vector<std::uint8_t> bytes = app.read(input.path);
        if (Manifest::isSource(input.path) && io::Path::extension(input.path) == compiler.getExtension()) {
            bytes = compiler.compile({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, input.path);
            input.kind = Catalog::Kind::ModuleBytecode;
        } else if (io::Path::isInside(input.path, io::Path::kSourceFolder) && std::ranges::find(compiledCode, io::Path::extension(input.path)) != compiledCode.end()) {
            input.kind = Catalog::Kind::CompiledCode;
        }

        files.emplace(input.path, std::move(bytes));
    }

    return std::make_unique<io::MemoryPackage>("app", std::move(files));
}

std::vector<ContentBuilder::Input> ReleaseBuilder::listFiles(const io::Package& app, const core::AppConfig& config, Manifest::Domain domain) {
    std::vector<std::string> paths;
    if (domain == Manifest::Domain::Content) {
        paths = app.list(io::Path::kContentFolder);
        for (const auto& [id, plugin] : config.plugins) {
            std::vector<std::string> assets = app.list(io::Path::plugin(id, io::Path::kContentFolder));
            paths.insert(paths.end(), std::make_move_iterator(assets.begin()), std::make_move_iterator(assets.end()));
        }
    } else {
        paths = app.list(io::Path::kSourceFolder);
        paths.emplace_back(io::Path::kAppConfigFile);
        if (app.exists(io::Path::kAssetIdsFile)) {
            paths.emplace_back(io::Path::kAssetIdsFile);
        }

        std::vector<std::string> shaders = app.list(io::Path::kShadersFolder);
        paths.insert(paths.end(), std::make_move_iterator(shaders.begin()), std::make_move_iterator(shaders.end()));
        for (const auto& [id, plugin] : config.plugins) {
            paths.push_back(io::Path::plugin(id, io::Path::kPluginManifestFile));
            std::vector<std::string> sources = app.list(io::Path::plugin(id, io::Path::kSourceFolder));
            paths.insert(paths.end(), std::make_move_iterator(sources.begin()), std::make_move_iterator(sources.end()));
        }
    }

    std::vector<ContentBuilder::Input> inputs;
    for (std::string& path : paths) {
        if (path.substr(path.rfind('/') + 1) == kFolderFile) {
            continue;
        }

        std::vector<ContentBuilder::Section> sections = findSections(app, path);
        if (domain == Manifest::Domain::App) {
            inputs.push_back({.path = std::move(path), .sections = std::move(sections)});
            continue;
        }

        const std::string asset = io::Path::findAsset(path);
        const Delivery delivery = config.content.getDelivery(asset);
        std::string pack(config.content.getPack(asset));
        inputs.push_back({.path = std::move(path), .delivery = delivery, .pack = std::move(pack), .sections = std::move(sections)});
    }

    return inputs;
}

std::vector<ContentBuilder::Section> ReleaseBuilder::findSections(const io::Package& app, const std::string& path) {
    if (!path.ends_with(Catalog::kShaderSuffix)) {
        return {};
    }

    std::vector<ContentBuilder::Section> sections;
    std::set<std::uint8_t> targets;
    try {
        const std::shared_ptr<const graphics::ShaderPackage> package = graphics::ShaderPackage::open(app.openReader(path));
        for (const graphics::ShaderPackage::Range& range : package->getRanges()) {
            sections.push_back({.offset = range.offset, .language = range.target ? static_cast<gpu::Language>(*range.target + 1U) : gpu::Language::None});
            if (range.target) {
                targets.insert(*range.target);
            }
        }
    } catch (const graphics::ShaderPackageError& error) {
        throw graphics::ShaderPackageError(error.getProblem(), path);
    }

    return targets.size() > 1 ? sections : std::vector<ContentBuilder::Section>{};
}

void ReleaseBuilder::keepShard(const std::filesystem::path& source, const std::filesystem::path& output, const ShardReference& shard) {
    // A kept shard is the file the earlier manifest signs, so a damaged one stops the build instead of reaching the new release.
    std::error_code error;
    if (std::filesystem::file_size(source, error) != shard.fileSize || error || Digest::ofFile(source) != shard.fileDigest) {
        throw std::runtime_error("The earlier release holds a damaged shard \"" + source.generic_string() + "\". Delete that folder, and the next build starts afresh.");
    }

    // Shards never change after they are written, so the new release links the file where the file system can.
    std::filesystem::create_hard_link(source, output / shard.getFileName(), error);

    if (error) {
        std::filesystem::copy_file(source, output / shard.getFileName());
    }
}

} // namespace haylen::content
