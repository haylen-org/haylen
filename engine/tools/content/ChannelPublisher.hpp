#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "content/ContentBuilder.hpp"
#include "content/RecordCache.hpp"
#include "content/ReleaseBuilder.hpp"
#include "content/crypto/Digest.hpp"
#include "content/crypto/KeyRing.hpp"
#include "content/crypto/SigningKey.hpp"
#include "content/format/ChannelDescriptor.hpp"
#include "content/format/Manifest.hpp"
#include "content/format/ShardReference.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/io/Package.hpp"

namespace haylen::tools::content {

// Publishes the content of an app to update channels as a tree of static files that any web server or content delivery network serves, all named by opaque IDs: `channels/<channel>.hchannel`, the signed pointer of a channel to its current content manifest, `manifests/<id>.hmanifest`, `releases/<id>.hmanifest`, the content manifest of each release whose shards the tree serves, and `packs/<ab>/<id>.hpak`. Manifests and packs are immutable, so a publish only adds files and stops before it would write different bytes under a name that exists, and the pointer moves last, after the new content verifies, so a publish that fails leaves every channel as it was. Only the content domain is published, since the code of an app belongs to the build that ships it.
class ChannelPublisher final {
  public:
    struct Options {
        std::string profile;
        std::uint64_t appBuild = 0;
        std::string channel;
        std::uint64_t shardTarget = haylen::content::ContentBuilder::kDefaultShardTarget;

        // The release that ships with the app, whose shards every generation publishes where the tree lacks them, so the assets it left behind download, and which the first generation of a channel keeps, so an app that holds them downloads only what changed. The tree records its content manifest, so a compaction keeps those shards. Empty for none.
        std::filesystem::path release{};
    };

    struct Publication {
        std::uint64_t generation = 0;
        haylen::content::Digest manifest{};
        std::vector<haylen::content::ShardReference> newPacks{};
        haylen::content::ContentBuilder::Statistics statistics;
    };

    struct Compaction {
        std::uint64_t manifests = 0;
        std::uint64_t releases = 0;
        std::uint64_t keptReleases = 0;
        std::uint64_t packs = 0;
        std::uint64_t bytes = 0;
    };

    ChannelPublisher(std::shared_ptr<const haylen::content::KeyRing> contentKeys, const haylen::content::Digest& activeKeyId, std::shared_ptr<const haylen::content::SigningKey> signing, std::shared_ptr<const haylen::content::RecordCache> recordCache = nullptr);

    // Builds the content of an app as the next generation of a channel of the tree, reusing the packs of the current generation, or of the release that ships with the app for the first one, and moves the channel to it. The content serves the given app build and every later one.
    Publication publish(const io::Package& app, const std::filesystem::path& tree, const Options& options) const;

    // Deletes the manifests that no channel reaches within its last `keep` generations, at least one, the recorded releases of app builds before `oldestBuild`, none with 0, and the packs that no remaining manifest names.
    Compaction compact(const std::filesystem::path& tree, std::uint64_t keep, std::uint64_t oldestBuild = 0) const;

  private:
    static constexpr std::string_view kStagingFolder = "staging";

    // Reads the content manifest of the release that ships with the app, and fails with what to do for one that another version of Haylen made.
    [[nodiscard]] haylen::content::Manifest readRelease(const std::filesystem::path& folder) const;

    // Returns the failure of a file of a tree, which for a file of another version of Haylen says what to do with the whole tree.
    [[nodiscard]] static haylen::content::Error explainFailure(const haylen::content::Error& error, const std::filesystem::path& tree);
    [[nodiscard]] std::optional<haylen::content::ChannelDescriptor> readChannel(const std::filesystem::path& tree, std::string_view channel) const;
    [[nodiscard]] haylen::content::Manifest readManifest(const std::filesystem::path& tree, const haylen::content::Digest& manifest) const;
    [[nodiscard]] haylen::content::Manifest readManifestFile(const std::filesystem::path& tree, const std::filesystem::path& file, std::string_view id) const;

    // Adds the file of the manifest and every pack that it names to what a compaction keeps.
    static void keepManifest(const haylen::content::Manifest& manifest, std::string file, std::set<std::filesystem::path>& kept);
    static void verifyPack(const std::filesystem::path& file, const haylen::content::ShardReference& pack);
    void verify(const std::filesystem::path& tree, const haylen::content::Manifest& manifest) const;
    static void placeImmutable(const std::filesystem::path& source, const std::filesystem::path& destination);
    static void writeFile(const std::filesystem::path& file, std::span<const std::uint8_t> bytes);

    std::shared_ptr<const haylen::content::KeyRing> keys;
    std::shared_ptr<const haylen::content::SigningKey> signingKey;
    haylen::content::ReleaseBuilder builder;
};

} // namespace haylen::tools::content
