#pragma once

#include <cstdint>
#include <string>

#include "content/crypto/Digest.hpp"
#include "content/format/Manifest.hpp"

namespace haylen::content {

// What the running build of an app accepts: manifests of its app and platform profile whose build range includes its build, and module bytecode of the ABI that it loads. The versions of shards and catalogs are checked when a manifest is read.
class Compatibility final {
  public:
    Digest application;
    std::uint64_t appBuild = 0;
    std::string profile;

    // The format of the module bytecode that the build loads, which the bootstrap of the build names.
    std::string moduleAbi;

    // Throws `ManifestIncompatible` with the reason when the manifest is not for this build of the app, and `ModuleBytecodeIncompatible` when its module bytecode does not load into it, both naming the manifest and the profile in their details.
    void check(const Manifest& manifest) const;

  private:
    void checkEnvelope(const Manifest& manifest) const;
};

} // namespace haylen::content
