#include "content/ReleasePackage.hpp"

#include <algorithm>
#include <exception>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include "content/ProcessKeyProviders.hpp"
#include "content/ProcessStores.hpp"
#include "haylen/content/CompositeKeyProvider.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/content/SecureMemory.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::content {

ReleasePackage::ReleasePackage(std::shared_ptr<const io::Package> releaseFiles, std::shared_ptr<const KeyRing> contentKeys, std::span<const VerifyingKey> trustedKeys, Compatibility releaseCompatibility, std::shared_ptr<LocalStore> localStore, std::shared_ptr<const KeyProvider> keyProvider, std::string remoteAddress) : files(std::move(releaseFiles)), trusted(trustedKeys.begin(), trustedKeys.end()), compatibility(std::move(releaseCompatibility)), store(std::move(localStore)), remote(std::move(remoteAddress)) {
    keys->ring = std::move(contentKeys);
    keys->provider = std::move(keyProvider);
    app = load(files->read(kAppManifestFile), Manifest::Domain::App);
    bundled = load(files->read(kContentManifestFile), Manifest::Domain::Content);
    content = bundled;
    recover();
}

std::unique_ptr<ReleasePackage> ReleasePackage::open(std::shared_ptr<const io::Package> files, std::shared_ptr<const KeyRing> keys, std::span<const VerifyingKey> trustedKeys, const Compatibility& compatibility, std::shared_ptr<LocalStore> store) {
    return std::make_unique<ReleasePackage>(std::move(files), std::move(keys), trustedKeys, compatibility, std::move(store));
}

std::unique_ptr<ReleasePackage> ReleasePackage::open(std::shared_ptr<const io::Package> files, const Bootstrap& bootstrap, std::function<std::unique_ptr<StoreFiles>(std::string_view identifier)> openStore, std::string remoteAddress) {
    // The keys of the bootstrap come first, then those of the providers that plugins of the process add.
    const auto provider = std::make_shared<const CompositeKeyProvider>(std::vector<std::shared_ptr<const KeyProvider>>{bootstrap.keys, ProcessKeyProviders::getShared()});
    auto keys = std::make_shared<KeyRing>();
    for (const KeyProvider::KeyId& id : provider->getKeyIds()) {
        KeyProvider::Key key{};
        const bool provided = provider->getKey(id, key);
        const Digest added = provided ? keys->add(key) : Digest();
        SecureMemory::wipe(key);

        if (added != Digest(id)) {
            throw Error(Error::Code::KeyUnavailable, "The content key \"" + Digest(id).toHex() + "\" of the app is not available, so the build of the app is damaged. Install the app again.");
        }
    }

    std::vector<VerifyingKey> trusted;
    for (const Bootstrap::PublicKey& key : bootstrap.trustedKeys) {
        trusted.emplace_back(key);
    }

    const Compatibility compatibility{.application = Manifest::identifyApplication(bootstrap.identifier), .appBuild = bootstrap.appBuild, .profile = bootstrap.profile, .moduleAbi = bootstrap.moduleAbi};

    // The store that a plugin of the process adds opens in the place of the store of the platform. The store only holds what downloads can bring again, so a device that refuses it leaves the app with the content it ships.
    std::shared_ptr<LocalStore> store;
    try {
        std::unique_ptr<StoreFiles> storeFiles = ProcessStores::getShared().open(bootstrap.identifier);
        if (!storeFiles && openStore) {
            storeFiles = openStore(bootstrap.identifier);
        }

        if (storeFiles) {
            store = std::make_shared<LocalStore>(std::move(storeFiles), compatibility.application, compatibility.appBuild);
        }
    } catch (const Error& error) {
        core::Log::warning("The content store of the app could not be opened, so the app plays the content it ships with: {}", error.what());
    }

    return std::make_unique<ReleasePackage>(std::move(files), std::move(keys), trusted, compatibility, std::move(store), provider, std::move(remoteAddress));
}

std::shared_ptr<const KeyRing> ReleasePackage::getKeys() const {
    const std::scoped_lock lock(keys->mutex);
    return keys->ring;
}

void ReleasePackage::acquireKey(const Digest& id, std::function<void(bool)> done) {
    bool held = false;
    bool asked = false;
    {
        const std::scoped_lock lock(keys->mutex);
        held = keys->ring->contains(id);
        if (!held && keys->provider) {
            std::vector<std::function<void(bool)>>& waiting = keys->waiting[id];
            asked = !waiting.empty();
            waiting.push_back(std::move(done));
        }
    }

    if (held) {
        done(true);
        return;
    }

    if (!keys->provider) {
        done(false);
        return;
    }

    if (asked) {
        return;
    }

    KeyProvider::KeyId wanted{};
    std::ranges::copy(id.getBytes(), wanted.begin());
    // clang-format off
    keys->provider->requestKey(wanted, [state = keys, provider = keys->provider, wanted, id](bool given) {
        receiveKey(*state, *provider, wanted, id, given);
    });
    // clang-format on
}

void ReleasePackage::receiveKey(Keys& state, const KeyProvider& provider, const KeyProvider::KeyId& wanted, const Digest& id, bool given) {
    // A provider that fails to write the key gives none, so nothing that waits for the key waits for good.
    KeyProvider::Key key{};
    bool provided = false;
    try {
        provided = given && provider.getKey(wanted, key);
    } catch (const std::exception& error) {
        core::Log::warning("A provider of content keys could not give the key \"{}\": {}", id.toHex(), core::ExceptionText::describe(error));
    }

    bool held = false;
    std::vector<std::function<void(bool)>> waiting;
    {
        const std::scoped_lock lock(state.mutex);
        if (provided) {
            auto ring = std::make_shared<KeyRing>(*state.ring);
            ring->add(key);
            held = ring->contains(id);
            if (held) {
                state.ring = std::move(ring);
            }
        }

        waiting = std::move(state.waiting.extract(id).mapped());
    }
    SecureMemory::wipe(key);

    for (const std::function<void(bool)>& done : waiting) {
        done(held);
    }
}

std::string_view ReleasePackage::getManifestFile(Manifest::Domain domain) noexcept {
    return domain == Manifest::Domain::App ? kAppManifestFile : kContentManifestFile;
}

std::shared_ptr<const ReleasePackage::Content> ReleasePackage::load(std::vector<std::uint8_t> manifestBytes) const {
    return load(std::move(manifestBytes), Manifest::Domain::Content);
}

std::shared_ptr<const ReleasePackage::Content> ReleasePackage::load(std::vector<std::uint8_t> manifestBytes, Manifest::Domain domain) const {
    const std::shared_ptr<const KeyRing> ring = getKeys();
    auto manifest = std::make_shared<const Manifest>(Manifest::read(std::move(manifestBytes), trusted));
    if (manifest->getEnvelope().domain != domain) {
        throw Error(Error::Code::CorruptManifest, "The manifest \"" + manifest->getId().toHex() + "\" belongs to the other domain.", {.manifestId = manifest->getId().toHex()});
    }

    compatibility.check(*manifest);

    std::shared_ptr<const Catalog> catalog;
    try {
        catalog = std::make_shared<const Catalog>(manifest->decryptCatalog(*ring));
    } catch (Error& error) {
        error.getDetails().manifestId = manifest->getId().toHex();
        throw;
    }

    // A device that holds the app domain whole reads it from its files alone, while a page brings the parts that only its shader language reads.
    const bool arrives = domain == Manifest::Domain::Content || !remote.empty();
    // clang-format off
    auto shards = std::make_shared<const ShardSet>(manifest->getEnvelope().shards, ring, [releaseFiles = files, packFolders = packs](const ShardReference& reference) -> std::unique_ptr<io::PackageReader> {
        const std::string name = reference.getFileName();
        if (releaseFiles->exists(name)) {
            return releaseFiles->openReader(name);
        }

        std::scoped_lock lock(packFolders->mutex);
        for (const std::shared_ptr<const io::Package>& folder : packFolders->folders) {
            if (folder->exists(name)) {
                return folder->openReader(name);
            }
        }

        return nullptr;
    }, arrives ? store : nullptr);
    // clang-format on
    auto package = std::make_shared<const HpakPackage>(std::string(getManifestFile(domain)), catalog, shards, arrives ? lost : nullptr);
    return std::make_shared<const Content>(Content{.manifest = std::move(manifest), .catalog = std::move(catalog), .shards = std::move(shards), .package = std::move(package)});
}

std::vector<bool> ReleasePackage::findInstalledShards(const Content& shown) const {
    const std::vector<ShardReference>& references = shown.shards->getReferences();
    std::vector<bool> installed(references.size());
    const std::scoped_lock lock(packs->mutex);
    for (std::size_t index = 0; index < references.size(); ++index) {
        const std::string name = references[index].getFileName();
        installed[index] = files->exists(name) || std::ranges::any_of(packs->folders, [&name](const std::shared_ptr<const io::Package>& pack) { return pack->exists(name); });
    }

    return installed;
}

void ReleasePackage::addPackFolder(const std::filesystem::path& folder) {
    if (!std::filesystem::is_directory(folder)) {
        throw std::runtime_error("The pack folder \"" + folder.generic_string() + "\" does not exist.");
    }

    {
        std::scoped_lock lock(packs->mutex);
        packs->folders.push_back(io::Package::openFolder(folder));
    }

    // The shards that were missing before may be in the new folder, and the content shipped with the app shares the shard files with downloaded content.
    getContent()->shards->forgetMissing();
    bundled->shards->forgetMissing();
}

void ReleasePackage::recover() {
    if (!store) {
        return;
    }

    const StoreState state = store->getState();

    for (const Digest& id : {state.active, state.previous}) {
        if (id.isZero()) {
            break;
        }

        try {
            std::optional<std::vector<std::uint8_t>> bytes = store->readManifest(id);
            if (!bytes) {
                throw Error(Error::Code::MissingManifest, "The content store of the app lost the manifest of its content.");
            }

            std::shared_ptr<const Content> loaded = load(std::move(*bytes));
            if (loaded->manifest->getId() != id) {
                throw Error(Error::Code::CorruptManifest, "The file of the manifest of the content holds another manifest, so the content store of the app is damaged.");
            }

            content = std::move(loaded);
            break;
        } catch (const Error& error) {
            // Content under a key that the provider does not hold yet stays in the store and plays from a start at which the provider holds it.
            if (error.getCode() == Error::Code::UnknownKeyId) {
                core::Log::warning("The content \"{}\" waits for its key, so the app plays earlier content: {}", id.toHex(), error.what());
                continue;
            }

            if (!recovery) {
                recovery = Recovery{.failed = id, .reason = error.what()};
            }
        }
    }

    if (!recovery) {
        return;
    }

    // The content that failed never plays again, so the store moves on to what plays now.
    core::Log::warning("The content \"{}\" that the app played last cannot play again, so it falls back to earlier content: {}", recovery->failed.toHex(), recovery->reason);
    const Digest active = content == bundled ? Digest() : content->manifest->getId();
    try {
        // clang-format off
        store->commit([&active](StoreState& next) {
            next.active = active;
            next.previous = Digest();
        });
        // clang-format on
    } catch (const Error& error) {
        core::Log::warning("The content store could not record the fallback: {}", error.what());
    }
}

void ReleasePackage::mount(std::shared_ptr<const Content> next) {
    std::scoped_lock lock(mutex);
    content = std::move(next);
}

std::shared_ptr<const ReleasePackage::Content> ReleasePackage::getContent() const {
    std::scoped_lock lock(mutex);
    return content;
}

std::shared_ptr<const io::Package> ReleasePackage::getDomain(std::string_view path) const {
    return io::Path::isContent(io::Path::normalize(path)) ? getContent()->package : app->package;
}

std::string_view ReleasePackage::getName() const noexcept {
    return files->getName();
}

bool ReleasePackage::exists(std::string_view path) const {
    return getDomain(path)->exists(path);
}

std::uint64_t ReleasePackage::getFileSize(std::string_view path) const {
    return getDomain(path)->getFileSize(path);
}

std::unique_ptr<io::PackageReader> ReleasePackage::openReader(std::string_view path) const {
    return getDomain(path)->openReader(path);
}

bool ReleasePackage::isModuleBytecode(std::string_view path) const {
    return getDomain(path)->isModuleBytecode(path);
}

bool ReleasePackage::isLocal(std::string_view path, gpu::Language language) const {
    const std::shared_ptr<const Content> shown = io::Path::isContent(io::Path::normalize(path)) ? getContent() : app;
    const std::optional<std::uint64_t> index = shown->catalog->findFile(io::Path::normalize(path));
    if (!index) {
        throw std::runtime_error("The package file \"" + io::Path::normalize(path) + "\" was not found.");
    }

    const Catalog::File file = shown->catalog->getFile(*index);
    for (std::uint64_t part = file.firstPart; part < file.firstPart + file.partCount; ++part) {
        const Catalog::Chunk chunk = shown->catalog->getChunk(shown->catalog->getPart(part).chunk);
        if (chunk.isFor(language) && !shown->shards->hasChunk(chunk)) {
            return false;
        }
    }

    return true;
}

// A folder outside the content, such as the root or the folder of a plugin, may hold content folders, so both domains list it.
std::vector<std::string> ReleasePackage::list(std::string_view directory) const {
    if (io::Path::isContent(io::Path::normalize(directory))) {
        return getContent()->package->list(directory);
    }

    std::vector<std::string> paths = app->package->list(directory);
    std::vector<std::string> assets = getContent()->package->list(directory);
    paths.insert(paths.end(), std::make_move_iterator(assets.begin()), std::make_move_iterator(assets.end()));
    std::ranges::sort(paths);
    return paths;
}

} // namespace haylen::content
