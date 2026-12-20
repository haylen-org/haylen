#include "haylen/content/BundledPackage.hpp"

#include <utility>

#include "content/ReleasePackage.hpp"
#include "haylen/content/Error.hpp"

namespace haylen::content {

std::shared_ptr<io::Package> BundledPackage::open(std::shared_ptr<io::Package> files, const Bootstrap* bootstrap, OpenStore openStore, std::string remoteAddress) {
    // A build with the keys of its app plays only its protected release, so plain files in its place never run.
    if (bootstrap != nullptr && !files->exists(ReleasePackage::kAppManifestFile)) {
        throw Error(Error::Code::MissingManifest, "This build of the app plays only its protected release, and the release is missing or damaged. Install the app again.");
    }

    if (!files->exists(ReleasePackage::kAppManifestFile)) {
        return files;
    }

    if (bootstrap == nullptr) {
        throw Error(Error::Code::KeyUnavailable, "The app ships a protected release, and this build holds no keys to open it. Build the app with \"haylen app build --config Release\", which compiles the keys of the app into it.");
    }

    return ReleasePackage::open(std::move(files), *bootstrap, std::move(openStore), std::move(remoteAddress));
}

} // namespace haylen::content
