#include "content/ReleaseInspector.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <stdexcept>
#include <utility>

#include "content/Compatibility.hpp"
#include "content/ReleasePackage.hpp"
#include "content/format/ChunkRecord.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/content/SecureMemory.hpp"
#include "haylen/io/Package.hpp"

namespace haylen::tools::content {

ReleaseInspector::ReleaseInspector(std::shared_ptr<const haylen::content::KeyRing> contentKeys, std::vector<haylen::content::VerifyingKey> trustedKeys) : keys(std::move(contentKeys)), trusted(std::move(trustedKeys)) {}

haylen::content::Manifest ReleaseInspector::readManifest(const std::filesystem::path& folder, haylen::content::Manifest::Domain domain) const {
    const std::filesystem::path file = folder / haylen::content::ReleasePackage::getManifestFile(domain);
    std::ifstream stream(file, std::ios::binary);
    if (!stream) {
        throw std::runtime_error("The release folder \"" + folder.generic_string() + "\" has no \"" + file.filename().generic_string() + "\".");
    }

    std::optional<haylen::content::Manifest> read;
    try {
        read = haylen::content::Manifest::read({std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()}, trusted);
    } catch (const haylen::content::Error& failure) {
        throw haylen::content::Error(failure.getCode(), "The manifest \"" + file.generic_string() + "\" could not be read. " + failure.what(), failure.getDetails());
    }

    haylen::content::Manifest& manifest = *read;
    if (manifest.getEnvelope().domain != domain) {
        throw haylen::content::Error(haylen::content::Error::Code::CorruptManifest, "The manifest \"" + file.generic_string() + "\" belongs to the other domain.");
    }

    return std::move(manifest);
}

ReleaseInspector::Domain ReleaseInspector::inspectDomain(const std::filesystem::path& folder, haylen::content::Manifest::Domain domain) const {
    const haylen::content::Manifest manifest = readManifest(folder, domain);
    const haylen::content::Catalog catalog = manifest.decryptCatalog(*keys);
    Domain result{.manifest = manifest.getId(), .envelope = manifest.getEnvelope()};
    for (std::uint64_t index = 0; index < catalog.getChunkCount(); ++index) {
        const haylen::content::Catalog::Chunk chunk = catalog.getChunk(index);
        result.chunks.emplace(chunk.storedId, Chunk{.storedId = chunk.storedId, .contentId = chunk.contentId, .plainSize = chunk.plainSize, .encodedSize = chunk.encodedSize, .shard = chunk.shard, .language = chunk.language});
    }

    for (std::uint64_t index = 0; index < catalog.getFileCount(); ++index) {
        const haylen::content::Catalog::File entry = catalog.getFile(index);
        File file{.path = std::string(entry.path), .kind = entry.kind, .delivery = entry.delivery, .size = entry.size};
        for (std::uint64_t part = entry.firstPart; part < entry.firstPart + entry.partCount; ++part) {
            const haylen::content::Catalog::Part piece = catalog.getPart(part);
            Chunk chunk = result.chunks.at(catalog.getChunk(piece.chunk).storedId);
            chunk.offset = piece.offset;
            file.chunks.push_back(chunk);
        }

        result.files.push_back(std::move(file));
    }

    return result;
}

ReleaseInspector::Report ReleaseInspector::inspect(const std::filesystem::path& folder) const {
    return {.app = inspectDomain(folder, haylen::content::Manifest::Domain::App), .content = inspectDomain(folder, haylen::content::Manifest::Domain::Content)};
}

ReleaseInspector::Verification ReleaseInspector::verify(const std::filesystem::path& folder) const {
    const haylen::content::Manifest app = readManifest(folder, haylen::content::Manifest::Domain::App);
    const haylen::content::Manifest content = readManifest(folder, haylen::content::Manifest::Domain::Content);
    std::set<std::string> expected = {std::string(haylen::content::ReleasePackage::kAppManifestFile), std::string(haylen::content::ReleasePackage::kContentManifestFile)};
    Verification verification;
    for (const haylen::content::Manifest* manifest : {&app, &content}) {
        for (const haylen::content::ShardReference& shard : manifest->getEnvelope().shards) {
            if (!expected.insert(shard.getFileName()).second) {
                continue;
            }

            const std::filesystem::path file = folder / shard.getFileName();
            if (!std::filesystem::is_regular_file(file)) {
                throw haylen::content::Error(haylen::content::Error::Code::MissingShard, "The release folder has no shard \"" + shard.getFileName() + "\", which its manifests name.");
            }

            if (std::filesystem::file_size(file) != shard.fileSize || haylen::content::Digest::ofFile(file) != shard.fileDigest) {
                throw haylen::content::Error(haylen::content::Error::Code::CorruptHeader, "The shard \"" + shard.getFileName() + "\" is not the file its manifest signs.");
            }

            ++verification.shards;
        }
    }

    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(folder)) {
        if (!expected.contains(entry.path().filename().generic_string())) {
            throw std::runtime_error("The release folder holds \"" + entry.path().filename().generic_string() + "\", which no manifest names, so it does not belong in a release.");
        }
    }

    // Reading every file whole checks every chunk, with the build range and profile the manifests themselves name.
    const haylen::content::Manifest::Envelope& envelope = app.getEnvelope();
    const haylen::content::Compatibility compatibility{.application = envelope.application, .appBuild = envelope.minimumAppBuild, .profile = envelope.profile, .moduleAbi = envelope.moduleAbi};
    const std::unique_ptr<io::Package> package = haylen::content::ReleasePackage::open(io::Package::openFolder(folder), keys, trusted, compatibility);
    std::vector<std::uint8_t> buffer(haylen::content::ChunkRecord::kMaximumPlainSize);
    for (const std::string& path : package->list("")) {
        const std::unique_ptr<io::PackageReader> reader = package->openReader(path);
        for (std::uint64_t offset = 0; offset < reader->getSize();) {
            const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(buffer.size(), reader->getSize() - offset));
            reader->readExactly(offset, std::span(buffer).first(count));
            offset += count;
        }

        ++verification.files;
        verification.bytes += reader->getSize();
    }

    haylen::content::SecureMemory::wipe(buffer);
    return verification;
}

ReleaseInspector::Difference ReleaseInspector::compare(const Domain& before, const Domain& after) {
    Difference difference;
    for (const auto& [storedId, chunk] : after.chunks) {
        if (before.chunks.contains(storedId)) {
            ++difference.reusedChunks;
            difference.reusedBytes += chunk.plainSize;
            continue;
        }

        ++difference.newChunks;
        difference.newBytes += chunk.plainSize;
        difference.downloadBytes += haylen::content::ChunkRecord::kHeaderSize + chunk.encodedSize;
    }

    for (const auto& [storedId, chunk] : before.chunks) {
        if (!after.chunks.contains(storedId)) {
            ++difference.removedChunks;
            difference.removedBytes += chunk.plainSize;
        }
    }

    for (const haylen::content::ShardReference& shard : after.envelope.shards) {
        if (std::ranges::find(before.envelope.shards, shard) == before.envelope.shards.end()) {
            difference.newShards.push_back(shard);
        }
    }

    // A file changed when its chunks are not the same chunks in the same order, and its delivery may change either way.
    std::map<std::string, const File*> earlier;
    for (const File& file : before.files) {
        earlier.emplace(file.path, &file);
    }

    for (const File& file : after.files) {
        const auto found = earlier.find(file.path);
        if (found == earlier.end()) {
            difference.addedFiles.push_back(file.path);
            continue;
        }

        const File& previous = *found->second;
        if (!std::ranges::equal(previous.chunks, file.chunks, {}, &Chunk::storedId, &Chunk::storedId)) {
            difference.changedFiles.push_back(file.path);
        }

        if (previous.delivery != file.delivery) {
            difference.redeliveredFiles.push_back({.path = file.path, .before = previous.delivery, .after = file.delivery});
        }

        earlier.erase(found);
    }

    for (const auto& [path, file] : earlier) {
        difference.removedFiles.push_back(path);
    }

    return difference;
}

std::uint64_t ReleaseInspector::getFileBytes(const Domain& domain) noexcept {
    std::uint64_t total = 0;
    for (const File& file : domain.files) {
        total += file.size;
    }

    return total;
}

std::uint64_t ReleaseInspector::getChunkBytes(const Domain& domain) noexcept {
    std::uint64_t total = 0;
    for (const auto& [storedId, chunk] : domain.chunks) {
        total += chunk.plainSize;
    }

    return total;
}

std::uint64_t ReleaseInspector::getStoredBytes(const Domain& domain) noexcept {
    std::uint64_t total = 0;
    for (const auto& [storedId, chunk] : domain.chunks) {
        total += haylen::content::ChunkRecord::kHeaderSize + chunk.encodedSize;
    }

    return total;
}

} // namespace haylen::tools::content
