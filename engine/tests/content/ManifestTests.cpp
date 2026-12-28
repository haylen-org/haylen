#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "content/Compatibility.hpp"
#include "content/crypto/KeyRing.hpp"
#include "content/crypto/SigningKey.hpp"
#include "content/format/CatalogWriter.hpp"
#include "content/format/ChannelDescriptor.hpp"
#include "content/format/ChannelWriter.hpp"
#include "content/format/Manifest.hpp"
#include "content/format/ManifestWriter.hpp"
#include "haylen/content/Error.hpp"
#include "support/ReleaseFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::content {

class ManifestTest : public ::testing::Test {
  protected:
    // The offsets of fields of the manifest format, where the string of the profile starts with its length.
    static constexpr std::size_t kEnvelopeSizeOffset = 12;
    static constexpr std::size_t kDomainOffset = 16;
    static constexpr std::size_t kShardVersionOffset = 18;
    static constexpr std::size_t kProfileOffset = 176;

    // The format of the Lua bytecode of a build, as the bootstrap and the manifests name it.
    static constexpr std::string_view kModuleAbi = "lua-5.5-f0-i4-x4-l8-n8-le";

    ManifestTest() : signingKey(test::ReleaseFixture::makeKey(101)), trusted{signingKey.getVerifyingKey()} {
        keyId = keys.add(test::ReleaseFixture::makeKey(1));
    }

    [[nodiscard]] static std::vector<std::uint8_t> makeCatalog(const std::string& path, Delivery delivery = Delivery::Required, Catalog::Kind kind = Catalog::Kind::File) {
        const Catalog::Chunk chunk{.storedId = Digest::of(test::TestFiles::bytes("stored")), .contentId = Digest::of(test::TestFiles::bytes("plain")), .plainSize = 10, .encodedSize = 10};
        CatalogWriter writer;
        writer.addChunk(chunk);
        writer.addFile(path, delivery, std::vector{chunk.storedId}, kind);
        return writer.write();
    }

    [[nodiscard]] static Manifest::Envelope makeEnvelope(Manifest::Domain domain = Manifest::Domain::Content) {
        return {
            .domain = domain,
            .application = Manifest::identifyApplication("com.haylen.app.tests"),
            .profile = "desktop",
            .channel = "stable",
            .generation = 3,
            .previousManifest = Digest::of(test::TestFiles::bytes("previous")),
            .minimumAppBuild = 5,
            .maximumAppBuild = 9,
            .shards = {{.shardId = Digest::of(test::TestFiles::bytes("shard")), .fileSize = 4096, .fileDigest = Digest::of(test::TestFiles::bytes("file"))}},
        };
    }

    [[nodiscard]] std::vector<std::uint8_t> write(const Manifest::Envelope& envelope, const std::vector<std::uint8_t>& catalog) const {
        return ManifestWriter::write(envelope, catalog, *keys.get(keyId), signingKey);
    }

    [[nodiscard]] std::vector<std::uint8_t> write() const {
        return write(makeEnvelope(), makeCatalog("content/maps/island.tmj"));
    }

    static void expectCode(Error::Code code, const std::function<void()>& action) {
        try {
            action();
            ADD_FAILURE() << "The action must fail.";
        } catch (const Error& error) {
            EXPECT_EQ(error.getCode(), code) << error.what();
        }
    }

    static void writeNumber(std::vector<std::uint8_t>& bytes, std::size_t offset, std::uint64_t value, std::size_t size) {
        for (std::size_t index = 0; index < size; ++index) {
            bytes[offset + index] = static_cast<std::uint8_t>(value >> (8 * index));
        }
    }

    // Changes the envelope of a valid manifest and signs it again with the trusted key, so only the rules of the envelope itself can reject it.
    void expectEnvelopeRejected(Error::Code code, const std::string& message, const std::function<void(std::vector<std::uint8_t>&)>& change) const {
        const std::vector<std::uint8_t> manifest = write();
        std::size_t size = 0;
        for (std::size_t index = 0; index < sizeof(std::uint32_t); ++index) {
            size |= std::size_t{manifest[kEnvelopeSizeOffset + index]} << (8 * index);
        }

        std::vector<std::uint8_t> changed(manifest.begin(), manifest.begin() + static_cast<std::ptrdiff_t>(size));
        change(changed);
        writeNumber(changed, kEnvelopeSizeOffset, changed.size(), sizeof(std::uint32_t));

        const VerifyingKey::Signature signature = signingKey.sign(changed);
        changed.insert(changed.end(), signature.begin(), signature.end());
        changed.insert(changed.end(), manifest.begin() + static_cast<std::ptrdiff_t>(size + VerifyingKey::kSignatureSize), manifest.end());
        try {
            static_cast<void>(Manifest::read(std::move(changed), trusted));
            ADD_FAILURE() << "The envelope must be rejected with \"" << message << "\"";
        } catch (const Error& error) {
            EXPECT_EQ(error.getCode(), code);
            EXPECT_EQ(std::string(error.what()), message);
        }
    }

    KeyRing keys;
    Digest keyId;
    SigningKey signingKey;
    std::vector<VerifyingKey> trusted;
};

TEST_F(ManifestTest, ReadsBackWhatItSigned) {
    const std::vector<std::uint8_t> bytes = write();
    EXPECT_EQ(write(), bytes) << "The same release always signs to the same manifest.";

    const Manifest manifest = Manifest::read(bytes, trusted);
    const Manifest::Envelope& envelope = manifest.getEnvelope();
    const Manifest::Envelope expected = makeEnvelope();
    EXPECT_EQ(envelope.domain, Manifest::Domain::Content);
    EXPECT_EQ(envelope.application, expected.application);
    EXPECT_EQ(envelope.profile, "desktop");
    EXPECT_EQ(envelope.channel, "stable");
    EXPECT_EQ(envelope.generation, 3U);
    EXPECT_EQ(envelope.previousManifest, expected.previousManifest);
    EXPECT_EQ(envelope.minimumAppBuild, 5U);
    EXPECT_EQ(envelope.maximumAppBuild, 9U);
    EXPECT_EQ(envelope.contentKeyId, keyId);
    EXPECT_EQ(envelope.signingKeyId, signingKey.getVerifyingKey().getId());
    EXPECT_EQ(envelope.shards, expected.shards);
    EXPECT_EQ(Manifest::read(bytes, trusted).getId(), manifest.getId());

    const Catalog catalog = manifest.decryptCatalog(keys);
    EXPECT_TRUE(catalog.findFile("content/maps/island.tmj").has_value());

    const std::string text(bytes.begin(), bytes.end());
    EXPECT_EQ(text.find("island"), std::string::npos) << "No path appears in the bytes of a manifest.";
}

TEST_F(ManifestTest, RejectsUntrustedAndBrokenSignatures) {
    const std::vector<std::uint8_t> bytes = write();
    const SigningKey other(test::ReleaseFixture::makeKey(102));
    expectCode(Error::Code::ManifestSignatureInvalid, [&] { static_cast<void>(Manifest::read(bytes, std::vector{other.getVerifyingKey()})); });

    // Every byte before the catalog is signed, so changing any of them makes the manifest unreadable.
    const std::size_t catalogSize = makeCatalog("content/maps/island.tmj").size();
    for (std::size_t index = 0; index < bytes.size() - catalogSize; ++index) {
        std::vector<std::uint8_t> changed = bytes;
        changed[index] ^= 0x04;
        try {
            static_cast<void>(Manifest::read(std::move(changed), trusted));
            ADD_FAILURE() << "A change at byte " << index << " went unnoticed.";
        } catch (const Error&) {}
    }

    for (std::size_t size = 0; size < bytes.size(); size += 11) {
        try {
            static_cast<void>(Manifest::read(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)), trusted));
            ADD_FAILURE() << "A manifest cut at " << size << " bytes was read.";
        } catch (const Error&) {}
    }
}

TEST_F(ManifestTest, RejectsChangedCatalogs) {
    std::vector<std::uint8_t> changed = write();
    changed.back() ^= 0x01;
    const Manifest manifest = Manifest::read(changed, trusted);
    expectCode(Error::Code::CatalogAuthenticationFailed, [&] { static_cast<void>(manifest.decryptCatalog(keys)); });

    std::vector<std::uint8_t> longer = write();
    longer.push_back(0);
    expectCode(Error::Code::CorruptManifest, [&] { static_cast<void>(Manifest::read(longer, trusted)); });

    KeyRing other;
    other.add(test::ReleaseFixture::makeKey(2));
    expectCode(Error::Code::UnknownKeyId, [&] { static_cast<void>(Manifest::read(write(), trusted).decryptCatalog(other)); });
}

TEST_F(ManifestTest, KeepsEachDomainToItsOwnFiles) {
    const auto decrypt = [this](Manifest::Domain domain, const std::string& path, Delivery delivery) { return Manifest::read(write(makeEnvelope(domain), makeCatalog(path, delivery)), trusted).decryptCatalog(keys).getFileCount(); };
    EXPECT_EQ(decrypt(Manifest::Domain::App, "haylen.json", Delivery::Required), 1U);
    EXPECT_EQ(decrypt(Manifest::Domain::App, "source/main.lua", Delivery::Required), 1U);
    EXPECT_EQ(decrypt(Manifest::Domain::App, "plugins/ads/source/init.lua", Delivery::Required), 1U);
    EXPECT_EQ(decrypt(Manifest::Domain::Content, "content/a.png", Delivery::OnDemand), 1U);
    expectCode(Error::Code::CorruptCatalog, [&] { static_cast<void>(decrypt(Manifest::Domain::App, "content/a.png", Delivery::Required)); });
    expectCode(Error::Code::CorruptCatalog, [&] { static_cast<void>(decrypt(Manifest::Domain::App, "source/level.lua", Delivery::OnDemand)); });
    expectCode(Error::Code::CorruptCatalog, [&] { static_cast<void>(decrypt(Manifest::Domain::Content, "source/main.lua", Delivery::Required)); });
    expectCode(Error::Code::CorruptCatalog, [&] { static_cast<void>(decrypt(Manifest::Domain::Content, "haylen.json", Delivery::Required)); });
}

TEST_F(ManifestTest, KeepsBytecodeToTheModulesOfTheAppDomain) {
    Manifest::Envelope app = makeEnvelope(Manifest::Domain::App);
    app.moduleAbi = kModuleAbi;
    const auto decrypt = [this](const Manifest::Envelope& envelope, const std::string& path) { return Manifest::read(write(envelope, makeCatalog(path, Delivery::Required, Catalog::Kind::ModuleBytecode)), trusted).decryptCatalog(keys).getFileCount(); };
    EXPECT_EQ(decrypt(app, "source/main.lua"), 1U);
    EXPECT_EQ(decrypt(app, "source/scenes/menu.lua"), 1U);
    EXPECT_EQ(decrypt(app, "plugins/ads/source/init.lua"), 1U);
    EXPECT_EQ(Manifest::read(write(app, makeCatalog("source/main.lua")), trusted).getEnvelope().moduleAbi, kModuleAbi);

    for (const char* path : {"haylen.json", "plugins/ads/plugin.json", "plugins/ads/main.lua", "plugins/source/init.lua"}) {
        expectCode(Error::Code::CorruptCatalog, [&] { static_cast<void>(decrypt(app, path)); });
    }

    EXPECT_FALSE(Manifest::isSource("content/script.lua")) << "Only the source folders of the app and its plugins hold modules.";

    Manifest::Envelope content = makeEnvelope(Manifest::Domain::Content);
    content.moduleAbi = kModuleAbi;
    expectCode(Error::Code::CorruptCatalog, [&] { static_cast<void>(decrypt(content, "content/script.lua")); });
    app.moduleAbi.clear();
    expectCode(Error::Code::CorruptCatalog, [&] { static_cast<void>(decrypt(app, "source/main.lua")); });
}

TEST_F(ManifestTest, KeepsCompiledCodeToTheSourceFolderOfTheAppDomain) {
    const auto decrypt = [this](Manifest::Domain domain, const std::string& path) { return Manifest::read(write(makeEnvelope(domain), makeCatalog(path, Delivery::Required, Catalog::Kind::CompiledCode)), trusted).decryptCatalog(keys).getFileCount(); };
    EXPECT_EQ(decrypt(Manifest::Domain::App, "source/tiny/main.tinyc"), 1U);

    for (const char* path : {"haylen.json", "plugins/tiny/source/main.tinyc"}) {
        expectCode(Error::Code::CorruptCatalog, [&] { static_cast<void>(decrypt(Manifest::Domain::App, path)); });
    }

    expectCode(Error::Code::CorruptCatalog, [&] { static_cast<void>(decrypt(Manifest::Domain::Content, "content/main.tinyc")); });
}

TEST_F(ManifestTest, ChecksTheCompatibilityOfTheApp) {
    const Manifest manifest = Manifest::read(write(), trusted);
    const Compatibility compatibility{.application = Manifest::identifyApplication("com.haylen.app.tests"), .appBuild = 5, .profile = "desktop", .moduleAbi = std::string(kModuleAbi)};
    compatibility.check(manifest);
    Compatibility newest = compatibility;
    newest.appBuild = 9;
    newest.check(manifest);

    Compatibility otherApp = compatibility;
    otherApp.application = Manifest::identifyApplication("com.haylen.app.other");
    Compatibility otherProfile = compatibility;
    otherProfile.profile = "web";
    Compatibility older = compatibility;
    older.appBuild = 4;
    Compatibility newer = compatibility;
    newer.appBuild = 10;

    for (const Compatibility& other : {otherApp, otherProfile, older, newer}) {
        expectCode(Error::Code::ManifestIncompatible, [&] { other.check(manifest); });
    }

    // Bytecode loads only into a build whose Lua writes the same binary chunks.
    Manifest::Envelope app = makeEnvelope(Manifest::Domain::App);
    app.moduleAbi = "lua-5.4-f0-i4-x4-l8-n8-le";
    const Manifest older54 = Manifest::read(write(app, makeCatalog("source/main.lua", Delivery::Required, Catalog::Kind::ModuleBytecode)), trusted);
    expectCode(Error::Code::ModuleBytecodeIncompatible, [&] { compatibility.check(older54); });
    app.moduleAbi = kModuleAbi;
    compatibility.check(Manifest::read(write(app, makeCatalog("source/main.lua", Delivery::Required, Catalog::Kind::ModuleBytecode)), trusted));
}

TEST_F(ManifestTest, RejectsInvalidEnvelopes) {
    Manifest::Envelope envelope = makeEnvelope();
    envelope.profile = "Desktop";
    EXPECT_THROW(static_cast<void>(write(envelope, makeCatalog("content/a.png"))), std::invalid_argument);
    envelope = makeEnvelope();
    envelope.profile.clear();
    EXPECT_THROW(static_cast<void>(write(envelope, makeCatalog("content/a.png"))), std::invalid_argument);
    envelope = makeEnvelope();
    envelope.minimumAppBuild = 10;
    EXPECT_THROW(static_cast<void>(write(envelope, makeCatalog("content/a.png"))), std::invalid_argument);
    envelope = makeEnvelope();
    envelope.moduleAbi = "Lua 5.5";
    EXPECT_THROW(static_cast<void>(write(envelope, makeCatalog("content/a.png"))), std::invalid_argument);
}

TEST_F(ManifestTest, KeepsTheRulesOfASignedEnvelope) {
    // A trusted signature tells who wrote an envelope, never that its fields are valid. The test envelope ends with the count of its shards, its one shard of 72 bytes and the catalog fields of 80 bytes, which start with the size of the catalog.
    const auto catalogSizeOffset = [](const std::vector<std::uint8_t>& envelope) { return envelope.size() - 80; };
    const auto shardCountOffset = [&catalogSizeOffset](const std::vector<std::uint8_t>& envelope) { return catalogSizeOffset(envelope) - 72 - 8; };
    expectEnvelopeRejected(Error::Code::CorruptManifest, "The manifest is damaged or was not made by this version of Haylen.", [](std::vector<std::uint8_t>& envelope) { envelope[kDomainOffset] = 2; });
    expectEnvelopeRejected(Error::Code::UnsupportedVersion, "The manifest was made by another version of Haylen. Build the release again with this version.", [](std::vector<std::uint8_t>& envelope) { envelope[kShardVersionOffset] = 2; });
    expectEnvelopeRejected(Error::Code::CorruptManifest, "The manifest is damaged or was not made by this version of Haylen.", [](std::vector<std::uint8_t>& envelope) { envelope[kProfileOffset] = static_cast<std::uint8_t>(Manifest::kMaximumNameLength + 1); });
    expectEnvelopeRejected(Error::Code::CorruptManifest, "The manifest is damaged or was not made by this version of Haylen.", [](std::vector<std::uint8_t>& envelope) { envelope[kProfileOffset + 2] = 'D'; });
    expectEnvelopeRejected(Error::Code::CorruptManifest, "The manifest is damaged or was not made by this version of Haylen.", [&](std::vector<std::uint8_t>& envelope) { writeNumber(envelope, shardCountOffset(envelope), 3, sizeof(std::uint64_t)); });
    expectEnvelopeRejected(Error::Code::CorruptManifest, "The manifest is damaged or was not made by this version of Haylen.", [&](std::vector<std::uint8_t>& envelope) { writeNumber(envelope, shardCountOffset(envelope), 2, sizeof(std::uint64_t)); });
    expectEnvelopeRejected(Error::Code::CorruptManifest, "The manifest is damaged or was not made by this version of Haylen.", [](std::vector<std::uint8_t>& envelope) { envelope.push_back(0); });
    expectEnvelopeRejected(Error::Code::CorruptManifest, "The manifest is damaged or was not made by this version of Haylen.", [&](std::vector<std::uint8_t>& envelope) { writeNumber(envelope, catalogSizeOffset(envelope), Manifest::kMaximumCatalogSize + 1, sizeof(std::uint64_t)); });
}

TEST_F(ManifestTest, NeverAcceptsAnOlderGeneration) {
    const Manifest manifest = Manifest::read(write(), trusted);
    const ChannelDescriptor descriptor{.application = manifest.getEnvelope().application, .channel = "stable", .generation = 3, .manifest = manifest.getId()};
    const ChannelDescriptor read = ChannelDescriptor::read(ChannelWriter::write(descriptor, signingKey), trusted);
    EXPECT_EQ(read.generation, 3U);
    EXPECT_EQ(read.manifest, manifest.getId());
    EXPECT_EQ(read.signingKeyId, signingKey.getVerifyingKey().getId());
    EXPECT_TRUE(read.describes(manifest));

    EXPECT_TRUE(read.offersUpdate(2, Digest::of(test::TestFiles::bytes("older"))));
    EXPECT_FALSE(read.offersUpdate(3, manifest.getId()));
    expectCode(Error::Code::ManifestRollbackRejected, [&] { static_cast<void>(read.offersUpdate(4, Digest::of(test::TestFiles::bytes("newer")))); });
    expectCode(Error::Code::ManifestRollbackRejected, [&] { static_cast<void>(read.offersUpdate(3, Digest::of(test::TestFiles::bytes("same generation")))); });

    ChannelDescriptor other = read;
    other.generation = 4;
    EXPECT_FALSE(other.describes(manifest));
    EXPECT_FALSE(read.describes(Manifest::read(write(makeEnvelope(Manifest::Domain::App), makeCatalog("haylen.json")), trusted)));
}

TEST_F(ManifestTest, VerifiesChannelDescriptors) {
    const ChannelDescriptor descriptor{.application = Manifest::identifyApplication("com.haylen.app.tests"), .channel = "beta", .generation = 12, .manifest = Digest::of(test::TestFiles::bytes("manifest"))};
    const std::vector<std::uint8_t> bytes = ChannelWriter::write(descriptor, signingKey);
    const SigningKey other(test::ReleaseFixture::makeKey(102));
    expectCode(Error::Code::ManifestSignatureInvalid, [&] { static_cast<void>(ChannelDescriptor::read(bytes, std::vector{other.getVerifyingKey()})); });

    for (std::size_t index = 0; index < bytes.size(); ++index) {
        std::vector<std::uint8_t> changed = bytes;
        changed[index] ^= 0x01;
        try {
            static_cast<void>(ChannelDescriptor::read(changed, trusted));
            ADD_FAILURE() << "A change at byte " << index << " went unnoticed.";
        } catch (const Error&) {}
    }
}

} // namespace haylen::content
