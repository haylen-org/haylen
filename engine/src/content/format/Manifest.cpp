#include "content/format/Manifest.hpp"

#include <algorithm>
#include <utility>

#include "content/crypto/Hasher.hpp"
#include "content/format/BinaryReader.hpp"
#include "content/format/ShardHeader.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::content {

Digest Manifest::identifyApplication(std::string_view identifier) noexcept {
    return Hasher().updateLabel("haylen/hpak/v1/application").update({reinterpret_cast<const std::uint8_t*>(identifier.data()), identifier.size()}).finish();
}

bool Manifest::isValidName(std::string_view name) noexcept {
    return name.size() <= kMaximumNameLength && std::ranges::all_of(name, [](char character) { return (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') || character == '-' || character == '.'; });
}

bool Manifest::isLuaModule(std::string_view path) noexcept {
    if (io::Path::extension(path) != ".lua") {
        return false;
    }

    if (io::Path::isInside(path, io::Path::kSourceDirectory)) {
        return true;
    }

    // The modules of a plugin live under `plugins/<id>/source`.
    if (!io::Path::isInside(path, io::Path::kPluginsDirectory)) {
        return false;
    }

    const std::string_view plugin = path.substr(io::Path::kPluginsDirectory.size() + 1);
    const std::size_t slash = plugin.find('/');
    return slash != std::string_view::npos && io::Path::isInside(plugin.substr(slash + 1), io::Path::kSourceDirectory);
}

bool Manifest::belongsToDomain(std::string_view path, Domain domain) noexcept {
    if (domain == Domain::Content) {
        return io::Path::isContent(path);
    }

    const bool plugin = io::Path::isInside(path, io::Path::kPluginsDirectory) && !io::Path::isContent(path);
    return path == io::Path::kAppConfigFile || path == io::Path::kAssetIdsFile || io::Path::isInside(path, io::Path::kSourceDirectory) || io::Path::isInside(path, io::Path::kShadersDirectory) || plugin;
}

Manifest Manifest::read(std::vector<std::uint8_t> file, std::span<const VerifyingKey> trustedKeys) {
    BinaryReader prefix(file, Error::Code::CorruptManifest, "The manifest");
    if (file.size() < kPrefixSize + VerifyingKey::kSignatureSize) {
        prefix.fail();
    }

    if (!std::ranges::equal(prefix.readBytes(kMagic.size()), kMagic)) {
        throw Error(Error::Code::UnsupportedFormat, "The file is not a manifest of a Haylen release.");
    }

    if (prefix.read<std::uint16_t>() != kVersion) {
        throw Error(Error::Code::UnsupportedVersion, "The manifest was made by another version of Haylen. Build the release again with this version.");
    }

    prefix.skipZeros(sizeof(std::uint16_t));

    // Only the size of the envelope is trusted before the signature, and only to find the signature.
    const auto envelopeSize = prefix.read<std::uint32_t>();
    if (envelopeSize < kSigningKeyOffset + Digest::kSize || envelopeSize > kMaximumEnvelopeSize || envelopeSize > file.size() - VerifyingKey::kSignatureSize) {
        prefix.fail();
    }

    const std::span<const std::uint8_t> signedBytes = std::span(file).first(envelopeSize);
    const Digest signingKeyId(signedBytes.subspan(kSigningKeyOffset).first<Digest::kSize>());
    const auto trusted = std::ranges::find(trustedKeys, signingKeyId, &VerifyingKey::getId);
    if (trusted == trustedKeys.end()) {
        throw Error(Error::Code::ManifestSignatureInvalid, "The manifest is signed by the key \"" + signingKeyId.toHex() + "\", which this app does not trust.");
    }

    VerifyingKey::Signature signature{};
    std::ranges::copy(std::span(file).subspan(envelopeSize, VerifyingKey::kSignatureSize), signature.begin());

    if (!trusted->verify(signedBytes, signature)) {
        throw Error(Error::Code::ManifestSignatureInvalid, "The signature of the manifest is not valid, so the manifest is damaged or was changed.");
    }

    Manifest manifest;
    manifest.parseEnvelope(signedBytes);
    manifest.id = Hasher().updateLabel("haylen/hpak/v1/manifest-id").update(signedBytes).finish();
    if (manifest.catalogSize != file.size() - envelopeSize - VerifyingKey::kSignatureSize) {
        prefix.fail();
    }

    manifest.bytes = std::move(file);
    return manifest;
}

void Manifest::parseEnvelope(std::span<const std::uint8_t> signedBytes) {
    BinaryReader reader(signedBytes, Error::Code::CorruptManifest, "The manifest");
    reader.skip(kPrefixSize);

    const auto domain = reader.read<std::uint8_t>();
    if (domain > static_cast<std::uint8_t>(Domain::Content)) {
        reader.fail();
    }

    envelope.domain = static_cast<Domain>(domain);
    reader.skipZeros(1);

    if (reader.read<std::uint16_t>() != ShardHeader::kVersion || reader.read<std::uint16_t>() != Catalog::kVersion) {
        throw Error(Error::Code::UnsupportedVersion, "The manifest was made by another version of Haylen. Build the release again with this version.");
    }

    reader.skipZeros(sizeof(std::uint16_t));

    envelope.application = reader.readDigest();
    envelope.signingKeyId = reader.readDigest();
    envelope.contentKeyId = reader.readDigest();
    envelope.generation = reader.read<std::uint64_t>();
    envelope.previousManifest = reader.readDigest();
    envelope.minimumAppBuild = reader.read<std::uint64_t>();
    envelope.maximumAppBuild = reader.read<std::uint64_t>();
    envelope.profile = reader.readString(kMaximumNameLength);
    envelope.channel = reader.readString(kMaximumNameLength);
    envelope.luaAbi = reader.readString(kMaximumNameLength);
    if (envelope.profile.empty() || !isValidName(envelope.profile) || !isValidName(envelope.channel) || !isValidName(envelope.luaAbi) || envelope.minimumAppBuild > envelope.maximumAppBuild) {
        reader.fail();
    }

    const auto shardCount = reader.read<std::uint64_t>();
    if (shardCount > kMaximumShards || shardCount > reader.getRemaining() / kShardReferenceSize) {
        reader.fail();
    }

    envelope.shards.reserve(static_cast<std::size_t>(shardCount));

    for (std::uint64_t index = 0; index < shardCount; ++index) {
        ShardReference shard;
        shard.shardId = reader.readDigest();
        shard.fileSize = reader.read<std::uint64_t>();
        shard.fileDigest = reader.readDigest();
        envelope.shards.push_back(shard);
    }

    contextSize = reader.getPosition();

    catalogSize = reader.read<std::uint64_t>();
    catalogDigest = reader.readDigest();
    std::ranges::copy(reader.readBytes(Aead::kNonceSize), catalogNonce.begin());
    std::ranges::copy(reader.readBytes(Aead::kTagSize), catalogTag.begin());
    reader.requireEnd();

    if (catalogSize > kMaximumCatalogSize) {
        reader.fail();
    }
}

Catalog Manifest::decryptCatalog(const KeyRing& keys) const {
    const std::shared_ptr<const ContentKey> key = keys.get(envelope.contentKeyId);
    const std::size_t catalogOffset = bytes.size() - static_cast<std::size_t>(catalogSize);
    const std::span<const std::uint8_t> encrypted = std::span(bytes).subspan(catalogOffset);
    std::vector<std::uint8_t> plain(encrypted.begin(), encrypted.end());
    if (Digest::of(encrypted) != catalogDigest || !Aead::open(key->getSubkey(ContentKey::Purpose::Catalog), catalogNonce, std::span(bytes).first(contextSize), catalogTag, plain, plain)) {
        throw Error(Error::Code::CatalogAuthenticationFailed, "The catalog of the manifest \"" + id.toHex() + "\" failed authentication, so the manifest is damaged or was changed.");
    }

    Catalog catalog = Catalog::parse(std::move(plain), envelope.shards.size());
    checkFiles(catalog);
    return catalog;
}

void Manifest::checkFiles(const Catalog& catalog) const {
    for (std::uint64_t index = 0; index < catalog.getFileCount(); ++index) {
        const Catalog::File file = catalog.getFile(index);
        if (!belongsToDomain(file.path, envelope.domain) || (envelope.domain == Domain::App && file.delivery != Delivery::Required)) {
            throw Error(Error::Code::CorruptCatalog, "The catalog of the manifest \"" + id.toHex() + "\" is damaged or was not made by this version of Haylen.");
        }

        // Only the app domain holds bytecode, only of Lua modules, and only in the ABI its envelope signs.
        if (file.kind == Catalog::Kind::LuaBytecode && (envelope.domain != Domain::App || !isLuaModule(file.path) || envelope.luaAbi.empty())) {
            throw Error(Error::Code::CorruptCatalog, "The catalog of the manifest \"" + id.toHex() + "\" is damaged or was not made by this version of Haylen.");
        }

        // The code of a language runtime lies in the source folder of the app, never in a plugin or under the name of a Lua module.
        if (file.kind == Catalog::Kind::CompiledCode && (envelope.domain != Domain::App || !io::Path::isInside(file.path, io::Path::kSourceDirectory) || isLuaModule(file.path))) {
            throw Error(Error::Code::CorruptCatalog, "The catalog of the manifest \"" + id.toHex() + "\" is damaged or was not made by this version of Haylen.");
        }
    }
}

} // namespace haylen::content
