#include "content/ChannelPublisher.hpp"

#include <fstream>
#include <iterator>
#include <limits>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>

#include "content/HpakPackage.hpp"
#include "content/PublicationLayout.hpp"
#include "content/ReleasePackage.hpp"
#include "content/ShardSet.hpp"
#include "content/format/ChannelWriter.hpp"
#include "content/format/ChunkRecord.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/content/SecureMemory.hpp"
#include "haylen/core/AppConfig.hpp"

namespace haylen::tools::content {

ChannelPublisher::ChannelPublisher(std::shared_ptr<const haylen::content::KeyRing> contentKeys, const haylen::content::Digest& activeKeyId, std::shared_ptr<const haylen::content::SigningKey> signing, std::shared_ptr<const haylen::content::RecordCache> recordCache) : keys(contentKeys), signingKey(signing), builder(std::move(contentKeys), activeKeyId, std::move(signing), std::move(recordCache)) {}

ChannelPublisher::Publication ChannelPublisher::publish(const io::Package& app, const std::filesystem::path& tree, const Options& options) const {
    if (options.channel.empty() || !haylen::content::Manifest::isValidName(options.channel)) {
        throw std::invalid_argument("A publication needs the name of a channel, with at most 64 lowercase letters, digits, dashes and dots, not \"" + options.channel + "\".");
    }

    core::AppConfig config = core::AppConfig::fromPackageKeepingSections(app);
    config.content.expandGroups(app);
    const haylen::content::Digest application = haylen::content::Manifest::identifyApplication(config.identifier);
    const std::optional<haylen::content::ChannelDescriptor> current = readChannel(tree, options.channel);
    if (current && current->application != application) {
        throw std::invalid_argument("The channel \"" + options.channel + "\" of the tree belongs to another app.");
    }

    std::optional<haylen::content::Manifest> shipped;
    if (!options.release.empty()) {
        shipped = readRelease(options.release);
        if (shipped->getEnvelope().application != application) {
            throw std::invalid_argument("The release \"" + options.release.generic_string() + "\" belongs to another app. Build the release of this app again before you publish its content.");
        }
    }

    const std::optional<haylen::content::Manifest> earlier = current ? std::optional(readManifest(tree, current->manifest)) : shipped;

    // The earlier shards are the packs of the tree once the channel has a generation, which must all be there, and before that the shards of the release that ships with the app that its folder holds.
    haylen::content::ReleaseBuilder::EarlierFiles files;
    for (const haylen::content::ShardReference& shard : earlier ? earlier->getEnvelope().shards : std::vector<haylen::content::ShardReference>{}) {
        const std::filesystem::path path = current ? tree / haylen::content::PublicationLayout::getPackPath(shard) : options.release / shard.getFileName();
        if (current || std::filesystem::exists(path)) {
            files.emplace(shard.getFileName(), path);
        }
    }

    // New packs grow in a staging folder of the tree, so moving them into place never copies them, and a failed publish leaves them where the next one clears them.
    const std::filesystem::path staging = tree / kStagingFolder;
    std::filesystem::remove_all(staging);
    std::filesystem::create_directories(staging);
    haylen::content::Manifest::Envelope envelope{.domain = haylen::content::Manifest::Domain::Content, .application = application, .profile = options.profile, .channel = options.channel, .generation = current ? current->generation + 1 : 1, .previousManifest = current ? current->manifest : haylen::content::Digest(), .minimumAppBuild = options.appBuild, .maximumAppBuild = std::numeric_limits<std::uint64_t>::max()};
    haylen::content::ReleaseBuilder::DomainBuild built = builder.buildDomain(app, haylen::content::ReleaseBuilder::listFiles(app, config, haylen::content::Manifest::Domain::Content), envelope, earlier ? &*earlier : nullptr, files, staging, options.shardTarget);

    Publication publication{.generation = envelope.generation, .statistics = built.result.statistics};

    for (std::size_t index = built.result.keptShards; index < built.result.shards.size(); ++index) {
        const haylen::content::ShardReference& pack = built.result.shards[index];
        placeImmutable(staging / pack.getFileName(), tree / haylen::content::PublicationLayout::getPackPath(pack));
        publication.newPacks.push_back(pack);
    }

    // Every generation publishes the shards of the release that the tree lacks, whether it keeps them or not, since an app of that release asks the server for them by the manifest that it ships with.
    for (const haylen::content::ShardReference& pack : shipped ? shipped->getEnvelope().shards : std::vector<haylen::content::ShardReference>{}) {
        const std::filesystem::path source = options.release / pack.getFileName();
        const std::filesystem::path destination = tree / haylen::content::PublicationLayout::getPackPath(pack);
        if (std::filesystem::exists(source) && !std::filesystem::exists(destination)) {
            verifyPack(source, pack);
            std::filesystem::copy_file(source, staging / pack.getFileName());
            placeImmutable(staging / pack.getFileName(), destination);
            publication.newPacks.push_back(pack);
        }
    }

    // The tree records the release once its shards are in place, so a compaction keeps them for the installed apps of that release.
    if (shipped) {
        std::filesystem::copy_file(options.release / haylen::content::ReleasePackage::kContentManifestFile, staging / "release");
        placeImmutable(staging / "release", tree / haylen::content::PublicationLayout::getReleasePath(shipped->getId()));
    }

    const haylen::content::VerifyingKey trusted = signingKey->getVerifyingKey();
    const haylen::content::Manifest manifest = haylen::content::Manifest::read(built.manifest, std::span(&trusted, 1));
    publication.manifest = manifest.getId();
    writeFile(staging / "manifest", built.manifest);
    placeImmutable(staging / "manifest", tree / haylen::content::PublicationLayout::getManifestPath(manifest.getId()));
    verify(tree, manifest);

    // The channel moves to the new generation only now that every file it reaches is in place and verified.
    const haylen::content::ChannelDescriptor descriptor{.application = application, .channel = options.channel, .generation = envelope.generation, .manifest = manifest.getId()};
    writeFile(staging / "channel", haylen::content::ChannelWriter::write(descriptor, *signingKey));
    std::filesystem::create_directories((tree / haylen::content::PublicationLayout::getChannelPath(options.channel)).parent_path());
    std::filesystem::rename(staging / "channel", tree / haylen::content::PublicationLayout::getChannelPath(options.channel));
    std::filesystem::remove_all(staging);
    return publication;
}

haylen::content::Manifest ChannelPublisher::readRelease(const std::filesystem::path& folder) const {
    try {
        return builder.readManifest(folder / haylen::content::ReleasePackage::kContentManifestFile);
    } catch (const haylen::content::Error& error) {
        if (error.getCode() != haylen::content::Error::Code::UnsupportedVersion) {
            throw;
        }

        throw haylen::content::Error(error.getCode(), "Another version of Haylen made the release in \"" + folder.generic_string() + "\", and an app that ships with it cannot read what this version publishes. Build the release again with \"haylen app build\" and \"--config Release\" before you publish its content.");
    }
}

haylen::content::Error ChannelPublisher::explainFailure(const haylen::content::Error& error, const std::filesystem::path& tree) {
    if (error.getCode() != haylen::content::Error::Code::UnsupportedVersion) {
        return error;
    }

    return {error.getCode(), "Another version of Haylen published the tree \"" + tree.generic_string() + "\", and its apps cannot read what this version writes. Publish into a new tree, and keep this one online for those apps."};
}

std::optional<haylen::content::ChannelDescriptor> ChannelPublisher::readChannel(const std::filesystem::path& tree, std::string_view channel) const {
    std::ifstream stream(tree / haylen::content::PublicationLayout::getChannelPath(channel), std::ios::binary);
    if (!stream) {
        return std::nullopt;
    }

    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    const haylen::content::VerifyingKey trusted = signingKey->getVerifyingKey();
    std::optional<haylen::content::ChannelDescriptor> descriptor;
    try {
        descriptor = haylen::content::ChannelDescriptor::read(bytes, std::span(&trusted, 1));
    } catch (const haylen::content::Error& error) {
        throw explainFailure(error, tree);
    }

    if (descriptor->channel != channel) {
        throw haylen::content::Error(haylen::content::Error::Code::CorruptManifest, "The pointer of the channel \"" + std::string(channel) + "\" names the channel \"" + descriptor->channel + "\".");
    }

    return descriptor;
}

haylen::content::Manifest ChannelPublisher::readManifest(const std::filesystem::path& tree, const haylen::content::Digest& manifest) const {
    const std::filesystem::path file = tree / haylen::content::PublicationLayout::getManifestPath(manifest);
    if (!std::filesystem::exists(file)) {
        throw haylen::content::Error(haylen::content::Error::Code::MissingManifest, "The tree has no manifest \"" + manifest.toHex() + "\", which a channel names.");
    }

    return readManifestFile(tree, file, manifest.toHex());
}

haylen::content::Manifest ChannelPublisher::readManifestFile(const std::filesystem::path& tree, const std::filesystem::path& file, std::string_view id) const {
    std::ifstream stream(file, std::ios::binary);
    if (!stream) {
        throw std::runtime_error("The file \"" + file.generic_string() + "\" could not be read.");
    }

    const haylen::content::VerifyingKey trusted = signingKey->getVerifyingKey();
    std::optional<haylen::content::Manifest> read;
    try {
        read = haylen::content::Manifest::read({std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()}, std::span(&trusted, 1));
    } catch (const haylen::content::Error& error) {
        throw explainFailure(error, tree);
    }

    if (read->getId().toHex() != id) {
        throw haylen::content::Error(haylen::content::Error::Code::CorruptManifest, "The file of the manifest \"" + std::string(id) + "\" holds another manifest.");
    }

    return std::move(*read);
}

void ChannelPublisher::verifyPack(const std::filesystem::path& file, const haylen::content::ShardReference& pack) {
    if (std::filesystem::file_size(file) != pack.fileSize || haylen::content::Digest::ofFile(file) != pack.fileDigest) {
        throw haylen::content::Error(haylen::content::Error::Code::CorruptHeader, "The pack \"" + pack.getFileName() + "\" in \"" + file.parent_path().generic_string() + "\" is not the file its manifest signs.");
    }
}

void ChannelPublisher::verify(const std::filesystem::path& tree, const haylen::content::Manifest& manifest) const {
    for (const haylen::content::ShardReference& pack : manifest.getEnvelope().shards) {
        const std::filesystem::path file = tree / haylen::content::PublicationLayout::getPackPath(pack);
        if (!std::filesystem::is_regular_file(file)) {
            throw haylen::content::Error(haylen::content::Error::Code::MissingShard, "The tree has no pack \"" + pack.getFileName() + "\", which its manifest names.");
        }

        verifyPack(file, pack);
    }

    const std::shared_ptr<const io::Package> files = io::Package::openFolder(tree);
    // clang-format off
    const haylen::content::HpakPackage package("publication", std::make_shared<const haylen::content::Catalog>(manifest.decryptCatalog(*keys)), std::make_shared<const haylen::content::ShardSet>(manifest.getEnvelope().shards, keys, [files](const haylen::content::ShardReference& pack) {
        return files->openReader(haylen::content::PublicationLayout::getPackPath(pack));
    }));
    // clang-format on
    std::vector<std::uint8_t> buffer(haylen::content::ChunkRecord::kMaximumPlainSize);
    for (const std::string& path : package.list("")) {
        const std::unique_ptr<io::PackageReader> reader = package.openReader(path);
        for (std::uint64_t offset = 0; offset < reader->getSize(); offset += buffer.size()) {
            reader->readExactly(offset, std::span(buffer).first(static_cast<std::size_t>(std::min<std::uint64_t>(buffer.size(), reader->getSize() - offset))));
        }
    }

    haylen::content::SecureMemory::wipe(buffer);
}

void ChannelPublisher::placeImmutable(const std::filesystem::path& source, const std::filesystem::path& destination) {
    if (std::filesystem::exists(destination)) {
        if (std::filesystem::file_size(destination) != std::filesystem::file_size(source) || haylen::content::Digest::ofFile(destination) != haylen::content::Digest::ofFile(source)) {
            throw std::runtime_error("The tree already holds \"" + destination.generic_string() + "\" with other bytes, and a published file never changes. Restore the file, or publish into a new tree.");
        }

        std::filesystem::remove(source);
        return;
    }

    std::filesystem::create_directories(destination.parent_path());
    std::filesystem::rename(source, destination);
}

void ChannelPublisher::writeFile(const std::filesystem::path& file, std::span<const std::uint8_t> bytes) {
    std::ofstream stream(file, std::ios::binary | std::ios::trunc);
    stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    stream.close();
    if (!stream) {
        throw std::runtime_error("The file \"" + file.generic_string() + "\" could not be written.");
    }
}

void ChannelPublisher::keepManifest(const haylen::content::Manifest& manifest, std::string file, std::set<std::filesystem::path>& kept) {
    kept.insert(std::move(file));
    for (const haylen::content::ShardReference& pack : manifest.getEnvelope().shards) {
        kept.insert(haylen::content::PublicationLayout::getPackPath(pack));
    }
}

ChannelPublisher::Compaction ChannelPublisher::compact(const std::filesystem::path& tree, std::uint64_t keep, std::uint64_t oldestBuild) const {
    if (keep == 0) {
        throw std::invalid_argument("A compaction keeps at least the current generation of every channel.");
    }

    if (!std::filesystem::is_directory(tree / haylen::content::PublicationLayout::kChannelsFolder)) {
        throw std::invalid_argument("The folder \"" + tree.generic_string() + "\" is not a publication tree, because it has no \"" + std::string(haylen::content::PublicationLayout::kChannelsFolder) + "\" folder.");
    }

    // Every channel keeps its current manifest and the ones before it, up to the count, with every pack they name.
    std::set<std::filesystem::path> kept;
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(tree / haylen::content::PublicationLayout::kChannelsFolder)) {
        const std::optional<haylen::content::ChannelDescriptor> descriptor = entry.path().extension() == ".hchannel" ? readChannel(tree, entry.path().stem().generic_string()) : std::nullopt;
        if (!descriptor) {
            continue;
        }

        haylen::content::Digest next = descriptor->manifest;
        for (std::uint64_t generation = 0; generation < keep && !next.isZero(); ++generation) {
            // An earlier compaction may have removed the generations before the current one, whose manifest the tree must hold, or the compaction would remove every pack of the channel.
            if (generation > 0 && !std::filesystem::exists(tree / haylen::content::PublicationLayout::getManifestPath(next))) {
                break;
            }

            const haylen::content::Manifest manifest = readManifest(tree, next);
            keepManifest(manifest, haylen::content::PublicationLayout::getManifestPath(next), kept);
            next = manifest.getEnvelope().previousManifest;
        }
    }

    // An app of a recorded release asks the server for the shards that its manifest names for as long as someone plays it, which only the developer knows, so a release leaves by the build that the developer names alone.
    Compaction compaction;
    const std::filesystem::path releases = tree / haylen::content::PublicationLayout::kReleasesFolder;
    for (const std::filesystem::directory_entry& entry : std::filesystem::is_directory(releases) ? std::filesystem::directory_iterator(releases) : std::filesystem::directory_iterator()) {
        if (entry.path().extension() != ".hmanifest") {
            continue;
        }

        const haylen::content::Manifest release = readManifestFile(tree, entry.path(), entry.path().stem().generic_string());
        if (release.getEnvelope().maximumAppBuild >= oldestBuild) {
            keepManifest(release, haylen::content::PublicationLayout::getReleasePath(release.getId()), kept);
            ++compaction.keptReleases;
        }
    }

    using Folder = std::pair<std::string_view, std::uint64_t*>;
    for (const auto& [folder, count] : {Folder{haylen::content::PublicationLayout::kManifestsFolder, &compaction.manifests}, Folder{haylen::content::PublicationLayout::kReleasesFolder, &compaction.releases}, Folder{haylen::content::PublicationLayout::kPacksFolder, &compaction.packs}}) {
        if (!std::filesystem::is_directory(tree / folder)) {
            continue;
        }

        std::vector<std::filesystem::path> removed;
        for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(tree / folder)) {
            if (entry.is_regular_file() && !kept.contains(entry.path().lexically_relative(tree))) {
                removed.push_back(entry.path());
            }
        }

        for (const std::filesystem::path& file : removed) {
            compaction.bytes += std::filesystem::file_size(file);
            ++*count;
            std::filesystem::remove(file);
        }
    }

    return compaction;
}

} // namespace haylen::tools::content
