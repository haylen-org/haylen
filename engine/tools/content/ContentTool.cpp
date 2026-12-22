#include "content/ContentTool.hpp"

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <utility>

#include "content/BootstrapWriter.hpp"
#include "content/BytecodeCompiler.hpp"
#include "content/ChannelPublisher.hpp"
#include "content/RecordCache.hpp"
#include "content/ReleaseBuilder.hpp"
#include "content/ReleasePackage.hpp"
#include "content/ReleaseStager.hpp"
#include "content/ShaderStripper.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "model/CollisionBaker.hpp"
#include "model/ExrConverter.hpp"
#include "model/FractureBaker.hpp"

namespace haylen::tools::content {

ContentTool::Arguments::Arguments(std::span<const std::string> words) {
    for (std::size_t index = 0; index < words.size(); ++index) {
        const std::string& word = words[index];
        if (!word.starts_with("--")) {
            positionals.push_back(word);
            continue;
        }

        const std::string name = word.substr(2);
        if (index + 1 < words.size() && !words[index + 1].starts_with("--")) {
            if (!options.try_emplace(name, words[++index]).second) {
                throw std::invalid_argument("The option \"--" + name + "\" is given twice.");
            }

            continue;
        }

        flags.push_back(name);
    }
}

std::string ContentTool::Arguments::takePositional(std::string_view name) {
    if (positionals.empty()) {
        throw std::invalid_argument("The command needs the " + std::string(name) + ".");
    }

    std::string value = std::move(positionals.front());
    positionals.erase(positionals.begin());
    return value;
}

std::optional<std::string> ContentTool::Arguments::takeOptional(std::string_view name) {
    const auto found = options.find(name);
    if (found == options.end()) {
        return std::nullopt;
    }

    std::string value = std::move(found->second);
    options.erase(found);
    return value;
}

std::string ContentTool::Arguments::takeOption(std::string_view name) {
    std::optional<std::string> value = takeOptional(name);
    if (!value) {
        throw std::invalid_argument("The command needs the option \"--" + std::string(name) + "\".");
    }

    return std::move(*value);
}

std::optional<std::uint64_t> ContentTool::Arguments::takeOptionalNumber(std::string_view name) {
    const std::optional<std::string> text = takeOptional(name);
    if (!text) {
        return std::nullopt;
    }

    std::uint64_t value = 0;
    const auto [end, error] = std::from_chars(text->data(), text->data() + text->size(), value);
    if (error != std::errc() || end != text->data() + text->size()) {
        throw std::invalid_argument("The option \"--" + std::string(name) + "\" takes a whole number, not \"" + *text + "\".");
    }

    return value;
}

std::uint64_t ContentTool::Arguments::takeNumber(std::string_view name) {
    const std::optional<std::uint64_t> value = takeOptionalNumber(name);
    if (!value) {
        throw std::invalid_argument("The command needs the option \"--" + std::string(name) + "\".");
    }

    return *value;
}

bool ContentTool::Arguments::takeFlag(std::string_view name) {
    const auto found = std::ranges::find(flags, name);
    if (found == flags.end()) {
        return false;
    }

    flags.erase(found);
    return true;
}

void ContentTool::Arguments::finish() const {
    if (!positionals.empty()) {
        throw std::invalid_argument("The command takes no argument \"" + positionals.front() + "\".");
    }

    if (!options.empty()) {
        throw std::invalid_argument("The command takes no option \"--" + options.begin()->first + "\".");
    }

    if (!flags.empty()) {
        throw std::invalid_argument("The command takes no option \"--" + flags.front() + "\", or it needs a value.");
    }
}

ContentTool::ContentTool(std::ostream& standardOutput, std::ostream& errorOutput) : output(standardOutput), errors(errorOutput) {}

int ContentTool::run(std::span<const std::string> arguments) {
    try {
        if (arguments.empty()) {
            throw std::invalid_argument("Name a command: \"keys\", \"build\", \"verify\", \"stage\", \"inspect\", \"diff\", \"publish\", \"compact\", \"bootstrap\", \"collision\", \"fracture\", \"shaders\", \"features\" or \"texture\".");
        }

        const std::string& command = arguments.front();
        Arguments rest(arguments.subspan(1));
        if (command == "keys") {
            runKeys(rest);
        } else if (command == "build") {
            runBuild(rest);
        } else if (command == "verify") {
            runVerify(rest);
        } else if (command == "stage") {
            runStage(rest);
        } else if (command == "inspect") {
            runInspect(rest);
        } else if (command == "diff") {
            runDiff(rest);
        } else if (command == "publish") {
            runPublish(rest);
        } else if (command == "compact") {
            runCompact(rest);
        } else if (command == "bootstrap") {
            runBootstrap(rest);
        } else if (command == "collision") {
            runCollision(rest);
        } else if (command == "fracture") {
            runFracture(rest);
        } else if (command == "shaders") {
            runShaders(rest);
        } else if (command == "features") {
            runFeatures(rest);
        } else if (command == "texture") {
            runTexture(rest);
        } else {
            throw std::invalid_argument("The command \"" + command + "\" is unknown. The commands are \"keys\", \"build\", \"verify\", \"stage\", \"inspect\", \"diff\", \"publish\", \"compact\", \"bootstrap\", \"collision\", \"fracture\", \"shaders\", \"features\" and \"texture\".");
        }

        return 0;
    } catch (const std::filesystem::filesystem_error& error) {
        errors << "Error: " << describeFileSystem(error) << '\n';
        return 1;
    } catch (const std::exception& error) {
        errors << "Error: " << error.what() << '\n';
        return 1;
    }
}

void ContentTool::runKeys(Arguments& arguments) {
    const std::string action = arguments.takePositional("action, \"create\", \"rotate\" or \"show\"");
    const std::filesystem::path folder = arguments.takePositional("key folder");
    if (action == "create") {
        const std::string identifier = arguments.takeOption("identifier");
        arguments.finish();
        const KeyStore store = KeyStore::create(folder, identifier);
        output << "Created the keys of \"" << identifier << "\" in \"" << folder.generic_string() << "\".\n";
        printKeys(store);
        return;
    }

    if (action == "rotate") {
        arguments.finish();
        KeyStore store = KeyStore::open(folder);
        store.rotate();
        output << "Added the content key \"" << store.getActiveKeyId().toHex() << "\", which encrypts the content of the next builds, while the earlier keys stay for installed content.\n";
        printKeys(store);
        return;
    }

    if (action != "show") {
        throw std::invalid_argument("The keys command takes \"create\", \"rotate\" or \"show\", not \"" + action + "\".");
    }

    arguments.finish();
    printKeys(KeyStore::open(folder));
}

void ContentTool::printKeys(const KeyStore& store) {
    output << "App \"" << store.getIdentifier() << "\".\n";

    for (const haylen::content::Digest& id : store.getContentKeyIds()) {
        output << "Content key \"" << id.toHex() << "\"" << (id == store.getActiveKeyId() ? ", which encrypts new content.\n" : ".\n");
    }

    const haylen::content::VerifyingKey& verifying = store.getSigningKey()->getVerifyingKey();
    output << "Signing key \"" << verifying.getId().toHex() << "\" with the public key \"" << haylen::content::Digest(verifying.getBytes()).toHex() << "\".\n";
}

void ContentTool::runBuild(Arguments& arguments) {
    const std::filesystem::path app = arguments.takePositional("app folder");
    const KeyStore store = KeyStore::open(arguments.takeOption("keys"));
    haylen::content::ReleaseBuilder::Options options{.profile = arguments.takeOption("profile"), .appBuild = arguments.takeNumber("build")};
    const std::filesystem::path folder = arguments.takeOption("output");
    const std::optional<std::string> earlier = arguments.takeOptional("previous");
    const std::optional<std::string> cache = arguments.takeOptional("cache");
    options.shardTarget = arguments.takeOptionalNumber("shard-target").value_or(haylen::content::ContentBuilder::kDefaultShardTarget);
    const std::optional<std::string> compiledCode = arguments.takeOptional("compiled-code");
    arguments.finish();

    if (options.shardTarget == 0) {
        throw std::invalid_argument("The option \"--shard-target\" takes a size above zero bytes.");
    }

    if (compiledCode) {
        options.compiledCode = readSuffixes(*compiledCode);
    }

    const std::shared_ptr<const io::Package> package = io::Package::openDirectory(app);
    const core::AppConfig config = core::AppConfig::fromPackageKeepingSections(*package);
    if (config.identifier != store.getIdentifier()) {
        throw std::invalid_argument("The app \"" + config.identifier + "\" cannot build with the keys of \"" + store.getIdentifier() + "\".");
    }

    const lua::content::BytecodeCompiler compiler;
    const haylen::content::ReleaseBuilder builder(store.getContentKeys(), store.getActiveKeyId(), store.getSigningKey(), cache ? std::make_shared<const haylen::content::RecordCache>(*cache) : nullptr);
    const std::optional<std::filesystem::path> previous = earlier ? std::optional<std::filesystem::path>(*earlier) : std::nullopt;
    const haylen::content::ReleaseBuilder::Result result = builder.build(*package, compiler, folder, previous, options);
    output << "Built the release of \"" << config.identifier << "\" for the profile \"" << options.profile << "\" in \"" << folder.generic_string() << "\".\n";
    printStatistics(haylen::content::Manifest::Domain::App, result.app.statistics);
    printStatistics(haylen::content::Manifest::Domain::Content, result.content.statistics);
}

void ContentTool::printStatistics(haylen::content::Manifest::Domain domain, const haylen::content::ContentBuilder::Statistics& statistics) {
    output << std::format("The {} domain stores {} new chunks of {} bytes in {} bytes, {} of them from the build cache, and reuses {} chunks of {} bytes, while {} earlier shards leave it.\n", core::EnumNames<haylen::content::Manifest::Domain>::name(domain), statistics.newChunks, statistics.newBytes, statistics.storedBytes, statistics.cachedChunks, statistics.reusedChunks, statistics.reusedBytes, statistics.droppedShards);

    if (statistics.missingShards > 0) {
        output << std::format("The folder of the previous release lacks {} of its shards of the {} domain, so their content was built again.\n", statistics.missingShards, core::EnumNames<haylen::content::Manifest::Domain>::name(domain));
    }
}

ReleaseInspector ContentTool::makeInspector(const KeyStore& store) {
    return ReleaseInspector(store.getContentKeys(), {store.getSigningKey()->getVerifyingKey()});
}

core::AppConfig::Content ContentTool::readDeliveryRules(const std::filesystem::path& app) {
    const std::shared_ptr<const io::Package> package = io::Package::openDirectory(app);
    core::AppConfig::Content rules = core::AppConfig::fromPackageKeepingSections(*package).content;
    rules.expandGroups(*package);
    return rules;
}

void ContentTool::runVerify(Arguments& arguments) {
    const std::filesystem::path folder = arguments.takePositional("release folder");
    const KeyStore store = KeyStore::open(arguments.takeOption("keys"));
    arguments.finish();
    const ReleaseInspector::Verification verification = makeInspector(store).verify(folder);
    output << std::format("Verified the release \"{}\": 2 manifests, {} shards and {} files of {} bytes, with every chunk authenticated.\n", folder.generic_string(), verification.shards, verification.files, verification.bytes);
}

void ContentTool::runStage(Arguments& arguments) {
    const std::filesystem::path folder = arguments.takePositional("release folder");
    const KeyStore store = KeyStore::open(arguments.takeOption("keys"));
    const std::filesystem::path shipped = arguments.takeOption("output");
    const std::optional<std::string> deferred = arguments.takeOptional("deferred");
    const std::optional<std::string> packs = arguments.takeOptional("packs");
    const std::optional<std::string> app = arguments.takeOptional("app");
    const bool appOnly = arguments.takeFlag("app-only");
    const ReleaseStager::Content content = arguments.takeFlag("ship-deferred") ? ReleaseStager::Content::All : appOnly ? ReleaseStager::Content::None : ReleaseStager::Content::Required;
    arguments.finish();
    const ReleaseInspector inspector = makeInspector(store);
    const core::AppConfig::Content rules = app ? readDeliveryRules(*app) : core::AppConfig::Content{};
    const auto folderOf = [](const std::optional<std::string>& path) { return path ? std::optional<std::filesystem::path>(*path) : std::nullopt; };
    const ReleaseStager::Layout layout = ReleaseStager(inspector, rules).stage(folder, shipped, folderOf(deferred), folderOf(packs), content);
    output << std::format("Staged the release \"{}\": {} files ship with the app in \"{}\", {} shards stay for the server and {} packs go to their stores.\n", folder.generic_string(), layout.shipped.size(), shipped.generic_string(), layout.deferred.size(), layout.packs.size());
}

void ContentTool::runInspect(Arguments& arguments) {
    const std::filesystem::path folder = arguments.takePositional("release folder");
    const KeyStore store = KeyStore::open(arguments.takeOption("keys"));
    const bool chunks = arguments.takeFlag("chunks");
    arguments.finish();
    const ReleaseInspector::Report report = makeInspector(store).inspect(folder);
    printDomain(report.app, chunks);
    printDomain(report.content, chunks);
}

void ContentTool::printDomain(const ReleaseInspector::Domain& domain, bool chunks) {
    const haylen::content::Manifest::Envelope& envelope = domain.envelope;
    output << std::format("The {} domain has the manifest \"{}\", generation {} of the profile \"{}\" for app builds {} to {}, with {} shards.\n", core::EnumNames<haylen::content::Manifest::Domain>::name(envelope.domain), domain.manifest.toHex(), envelope.generation, envelope.profile, envelope.minimumAppBuild, envelope.maximumAppBuild, envelope.shards.size());

    if (!envelope.luaAbi.empty()) {
        output << "  Its Lua bytecode has the ABI \"" << envelope.luaAbi << "\".\n";
    }

    for (std::size_t index = 0; index < envelope.shards.size(); ++index) {
        output << std::format("  Shard {} is \"{}\" of {} bytes.\n", index, envelope.shards[index].getFileName(), envelope.shards[index].fileSize);
    }

    for (const ReleaseInspector::File& file : domain.files) {
        std::uint64_t stored = 0;
        std::vector<std::uint32_t> shards;
        for (const ReleaseInspector::Chunk& chunk : file.chunks) {
            stored += chunk.encodedSize;

            if (std::ranges::find(shards, chunk.shard) == shards.end()) {
                shards.push_back(chunk.shard);
            }
        }

        std::string places;
        for (const std::uint32_t shard : shards) {
            places += (places.empty() ? "" : ", ") + std::to_string(shard);
        }

        output << std::format("  File \"{}\" holds {} bytes of {}, {}, in {} chunks stored in {} bytes{}.\n", file.path, file.size, describeKind(file.kind), core::EnumNames<haylen::content::Delivery>::name(file.delivery), file.chunks.size(), stored, places.empty() ? "" : " in shard " + places);

        if (!chunks) {
            continue;
        }

        for (const ReleaseInspector::Chunk& chunk : file.chunks) {
            output << std::format("    Chunk at {} holds {} bytes with the content ID \"{}\", stored in {} bytes with the stored ID \"{}\" in shard {}.\n", chunk.offset, chunk.plainSize, chunk.contentId.toHex(), chunk.encodedSize, chunk.storedId.toHex(), chunk.shard);
        }
    }

    const std::uint64_t files = ReleaseInspector::getFileBytes(domain);
    const std::uint64_t distinct = ReleaseInspector::getChunkBytes(domain);
    output << std::format("  The {} files hold {} bytes in {} distinct chunks of {} bytes, stored in {} bytes, so deduplication saves {} bytes.\n", domain.files.size(), files, domain.chunks.size(), distinct, ReleaseInspector::getStoredBytes(domain), files - distinct);
}

void ContentTool::runDiff(Arguments& arguments) {
    const std::filesystem::path before = arguments.takePositional("earlier release folder");
    const std::filesystem::path after = arguments.takePositional("later release folder");
    const KeyStore store = KeyStore::open(arguments.takeOption("keys"));
    arguments.finish();

    const ReleaseInspector inspector = makeInspector(store);
    const ReleaseInspector::Report earlier = inspector.inspect(before);
    const ReleaseInspector::Report later = inspector.inspect(after);
    std::uint64_t download = 0;
    for (const auto& [older, newer] : {std::pair{&earlier.app, &later.app}, std::pair{&earlier.content, &later.content}}) {
        const ReleaseInspector::Difference difference = ReleaseInspector::compare(*older, *newer);
        output << std::format("The {} domain adds {} chunks of {} bytes, reuses {} chunks of {} bytes and drops {} chunks of {} bytes, with {} new shards and {} added, {} changed and {} removed files.\n", core::EnumNames<haylen::content::Manifest::Domain>::name(newer->envelope.domain), difference.newChunks, difference.newBytes, difference.reusedChunks, difference.reusedBytes, difference.removedChunks, difference.removedBytes, difference.newShards.size(), difference.addedFiles.size(), difference.changedFiles.size(), difference.removedFiles.size());

        for (const auto& [label, paths] : {std::pair{"Added", &difference.addedFiles}, std::pair{"Changed", &difference.changedFiles}, std::pair{"Removed", &difference.removedFiles}}) {
            for (const std::string& path : *paths) {
                output << "  " << label << " \"" << path << "\".\n";
            }
        }

        for (const ReleaseInspector::Redelivery& file : difference.redeliveredFiles) {
            output << std::format("  Delivered \"{}\" as \"{}\" instead of \"{}\".\n", file.path, core::EnumNames<haylen::content::Delivery>::name(file.after), core::EnumNames<haylen::content::Delivery>::name(file.before));
        }

        download += difference.downloadBytes + std::filesystem::file_size(after / haylen::content::ReleasePackage::getManifestFile(newer->envelope.domain));
    }

    output << std::format("An app that holds the earlier release downloads about {} bytes to reach the later one.\n", download);
}

void ContentTool::runPublish(Arguments& arguments) {
    const std::filesystem::path app = arguments.takePositional("app folder");
    const KeyStore store = KeyStore::open(arguments.takeOption("keys"));
    ChannelPublisher::Options options{.profile = arguments.takeOption("profile"), .appBuild = arguments.takeNumber("build"), .channel = arguments.takeOption("channel")};
    const std::filesystem::path tree = arguments.takeOption("output");
    const std::optional<std::string> cache = arguments.takeOptional("cache");
    options.release = arguments.takeOptional("release").value_or("");
    arguments.finish();

    const std::shared_ptr<const io::Package> package = io::Package::openDirectory(app);
    if (core::AppConfig::fromPackageKeepingSections(*package).identifier != store.getIdentifier()) {
        throw std::invalid_argument("The app cannot publish with the keys of \"" + store.getIdentifier() + "\".");
    }

    const ChannelPublisher publisher(store.getContentKeys(), store.getActiveKeyId(), store.getSigningKey(), cache ? std::make_shared<const haylen::content::RecordCache>(*cache) : nullptr);
    const ChannelPublisher::Publication publication = publisher.publish(*package, tree, options);
    std::uint64_t bytes = 0;
    for (const haylen::content::ShardReference& pack : publication.newPacks) {
        bytes += pack.fileSize;
    }

    output << std::format("Published generation {} of the channel \"{}\" in \"{}\" with the manifest \"{}\" and {} new packs of {} bytes.\n", publication.generation, options.channel, tree.generic_string(), publication.manifest.toHex(), publication.newPacks.size(), bytes);
    printStatistics(haylen::content::Manifest::Domain::Content, publication.statistics);
}

void ContentTool::runCompact(Arguments& arguments) {
    const std::filesystem::path tree = arguments.takePositional("publication tree");
    const KeyStore store = KeyStore::open(arguments.takeOption("keys"));
    const std::uint64_t keep = arguments.takeOptionalNumber("keep").value_or(kDefaultKeep);
    arguments.finish();

    const ChannelPublisher publisher(store.getContentKeys(), store.getActiveKeyId(), store.getSigningKey());
    const ChannelPublisher::Compaction compaction = publisher.compact(tree, keep);
    output << std::format("Removed {} manifests and {} packs of {} bytes that no channel reaches within its last {} generations.\n", compaction.manifests, compaction.packs, compaction.bytes, keep);
}

// Bakes the convex hulls of the colliders of a glTF file of the app, in place or into another file of its content.
void ContentTool::runCollision(Arguments& arguments) {
    const std::filesystem::path app = arguments.takeOption("app");
    const std::string model = arguments.takeOption("model");
    const std::string target = arguments.takeOptional("output").value_or(model);
    const auto options = readBake<model::CollisionBaker::Options>(arguments);
    arguments.finish();

    for (const model::CollisionBaker::Split& split : model::CollisionBaker::bake(app, model, target, options)) {
        output << std::format("Split the collider of the node {} into {} convex hulls.\n", split.node, split.hulls);
    }

    output << std::format("Wrote the hulls into \"{}\".\n", target);
}

// Bakes the pieces of a node of a glTF file of the app, in place or into another file of its content.
void ContentTool::runFracture(Arguments& arguments) {
    const std::filesystem::path app = arguments.takeOption("app");
    const std::string model = arguments.takeOption("model");
    const std::string node = arguments.takeOption("node");
    const std::string target = arguments.takeOptional("output").value_or(model);
    const auto options = readBake<model::FractureBaker::Options>(arguments);
    arguments.finish();
    const model::FractureBaker::Result result = model::FractureBaker::bake(app, model, target, node, options);
    output << std::format("Split the node {} into {} pieces.\n", result.node, result.pieces);
    output << std::format("Wrote the pieces into \"{}\".\n", target);
}

template <typename Options> Options ContentTool::readBake(Arguments& arguments) {
    core::TypeRegistry types;
    const core::TypeDescriptor& type = types.add<Options>();
    Options options;
    for (const core::TypeDescriptor::Property& property : type.getProperties()) {
        const std::string name = toOptionName(property.getName());
        const std::optional<std::uint64_t> given = arguments.takeOptionalNumber(name);
        if (!given) {
            continue;
        }

        const std::optional<core::TypeDescriptor::Range>& range = property.getRange();
        const auto value = static_cast<double>(*given);
        if (range && (value < range->min || value > range->max)) {
            throw std::invalid_argument(std::format("The option \"--{}\" takes {} to {}, not {}.", name, range->min, range->max, *given));
        }

        type.write(&options, property, core::Variant::of(*given));
    }

    return options;
}

// Each capital letter of the name of a property starts a word of the option, such as `minPieceMillimeters`, which is `min-piece-millimeters`.
std::string ContentTool::toOptionName(std::string_view property) {
    std::string name;
    for (const char letter : property) {
        if (letter >= 'A' && letter <= 'Z') {
            name += '-';
            name += static_cast<char>(letter - 'A' + 'a');
            continue;
        }

        name += letter;
    }

    return name;
}

// The folder is the source of the app, which holds no plugin that comes from a path or a repository, so only its `haylen.json` is read.
graphics3d::Features3D ContentTool::readFeatures(const std::filesystem::path& app) {
    const std::unique_ptr<io::Package> source = io::Package::openDirectory(app);
    const core::Json document = core::JsonValidator::parse(source->readText(io::Path::kAppConfigFile), io::Path::kAppConfigFile);
    const core::AppConfig config = core::AppConfig::fromJsonKeepingSections(document);
    const auto section = config.sections.find(graphics3d::Graphics3DPlugin::kSection);
    return section != config.sections.end() ? graphics3d::Features3D::readSection(section->second) : graphics3d::Features3D{};
}

// Writes the shader packages of 3D of an app from those of the SDK by the features of 3D that its `haylen.json` declares, or only measures them without "--output", and prints each package with the variants and the bytes it keeps, as JSON with "--json".
void ContentTool::runShaders(Arguments& arguments) {
    const std::filesystem::path app = arguments.takeOption("app");
    const std::filesystem::path sdk = arguments.takeOption("sdk");
    const std::optional<std::filesystem::path> target = arguments.takeOptional("output");
    const bool json = arguments.takeFlag("json");
    arguments.finish();

    const graphics3d::Features3D features = readFeatures(app);
    const std::vector<ShaderStripper::Package> packages = ShaderStripper::strip(sdk, features, target);
    core::Json report = core::Json::array();
    std::uint64_t bytes = 0;
    std::uint64_t fullBytes = 0;
    for (const ShaderStripper::Package& package : packages) {
        report.push_back({{"name", package.name}, {"keptVariants", package.keptVariants}, {"variants", package.variants}, {"bytes", package.bytes}, {"fullBytes", package.fullBytes}});
        bytes += package.bytes;
        fullBytes += package.fullBytes;
    }

    if (json) {
        output << core::Json{{"declared", features.isDeclared()}, {"bytes", bytes}, {"fullBytes", fullBytes}, {"packages", report}}.dump() << '\n';
        return;
    }

    for (const ShaderStripper::Package& package : packages) {
        output << std::format("{}: {} of {} variants, {} of {} bytes.\n", package.name, package.keptVariants, package.variants, package.bytes, package.fullBytes);
    }

    output << std::format("The shaders of 3D of the app take {} of {} bytes.\n", bytes, fullBytes);
}

// Prints whether an app draws in 3D and the features of the shaders of 3D that the features of its `haylen.json` leave out, which the compiler of its surface and raw shaders takes, as JSON with "--json".
void ContentTool::runFeatures(Arguments& arguments) {
    const std::filesystem::path app = arguments.takeOption("app");
    const bool json = arguments.takeFlag("json");
    arguments.finish();

    const graphics3d::Features3D features = readFeatures(app);
    const std::vector<std::string_view> leftOut = features.getLeftOutShaderFeatures();
    if (json) {
        core::Json names = core::Json::array();
        for (const std::string_view feature : leftOut) {
            names.push_back(std::string(feature));
        }

        output << core::Json{{"declared", features.isDeclared()}, {"draws3d", features.hasAny()}, {"leftOut", names}}.dump() << '\n';
        return;
    }

    if (!features.hasAny()) {
        output << "The app draws nothing in 3D.\n";
        return;
    }

    output << std::format("The app leaves out {} of the {} features of the shaders of 3D.\n", leftOut.size(), graphics3d::Features3D::kShaderFeatures.size());
}

// Converts an OpenEXR image into the KTX2 texture of its light, which the devices of the app read.
void ContentTool::runTexture(Arguments& arguments) {
    const std::filesystem::path input = arguments.takeOption("input");
    const std::filesystem::path target = arguments.takeOption("output");
    arguments.finish();

    const model::ExrConverter::Result result = model::ExrConverter::convert(input, target);
    output << std::format("Wrote the texture of {} by {} pixels with {} levels into \"{}\".\n", result.width, result.height, result.levels, target.generic_string());
}

void ContentTool::runBootstrap(Arguments& arguments) {
    const KeyStore store = KeyStore::open(arguments.takeOption("keys"));
    const std::string profile = arguments.takeOption("profile");
    const std::uint64_t build = arguments.takeNumber("build");
    const std::filesystem::path file = arguments.takeOption("output");
    arguments.finish();

    // An unchanged bootstrap keeps its file as it is, so builds of the app do not compile it again.
    const std::string source = BootstrapWriter::write(store, profile, build, lua::content::BytecodeCompiler().getAbi());
    std::ifstream existing(file, std::ios::binary);
    if (std::string(std::istreambuf_iterator<char>(existing), std::istreambuf_iterator<char>()) != source) {
        existing.close();

        if (file.has_parent_path()) {
            std::filesystem::create_directories(file.parent_path());
        }

        KeyStore::writePrivate(file, {reinterpret_cast<const std::uint8_t*>(source.data()), source.size()});
    }

    output << "Wrote the bootstrap of \"" << store.getIdentifier() << "\" for the profile \"" << profile << "\" into \"" << file.generic_string() << "\".\n";
}

std::string ContentTool::describeFileSystem(const std::filesystem::filesystem_error& error) {
    const std::string reason = error.code().message();
    if (error.path1().empty()) {
        return "The file system refused the command: " + reason + ".";
    }

    return "The file system refused to work with \"" + error.path1().generic_string() + "\": " + reason + ".";
}

// The suffixes are a list joined by commas, such as ".tinyc,.wasm", of a dot followed by letters and digits, and never ".lua", whose modules turn into bytecode.
std::vector<std::string> ContentTool::readSuffixes(std::string_view list) {
    std::vector<std::string> suffixes;
    for (const auto part : std::views::split(list, ',')) {
        const std::string suffix(part.begin(), part.end());
        if (!io::Path::isSuffix(suffix) || suffix == ".lua") {
            throw std::invalid_argument("The option \"--compiled-code\" takes suffixes such as \".tinyc\" joined by commas, a dot followed by letters and digits other than \".lua\", not \"" + suffix + "\".");
        }

        suffixes.push_back(suffix);
    }

    return suffixes;
}

std::string_view ContentTool::describeKind(haylen::content::Catalog::Kind kind) noexcept {
    switch (kind) {
    case haylen::content::Catalog::Kind::File:
        return "data";
    case haylen::content::Catalog::Kind::LuaBytecode:
        return "Lua bytecode";
    case haylen::content::Catalog::Kind::CompiledCode:
        return "compiled code";
    }

    return "data";
}

} // namespace haylen::tools::content
