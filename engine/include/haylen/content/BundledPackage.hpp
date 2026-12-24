#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/content/Bootstrap.hpp"
#include "haylen/content/StoreFiles.hpp"
#include "haylen/io/Package.hpp"

namespace haylen::content {

// Opens the package that ships with an app, which the runtime of every platform does in its `openBundledPackage`, that of a port too, with the files of the content store of its device. It has no Lua binding, since a platform opens the package before any engine or Lua runs.
class BundledPackage final {
  public:
    // Opens the content store of the app by its identifier, in a folder of the device or in the storage of a browser.
    using OpenStore = std::function<std::unique_ptr<StoreFiles>(std::string_view identifier)>;

    // Opens the protected release with the bootstrap that the release build of the app compiled in, which `Bootstrap::find` returns, when the files hold an app manifest, or else the files themselves, which development builds ship. The store that `openStore` opens keeps what the release downloads, and `remoteAddress` names where the content of a page comes from. Throws `Error` with `MissingManifest` for plain files in a build with a bootstrap and with `KeyUnavailable` for a release in a build without one.
    [[nodiscard]] static std::shared_ptr<io::Package> open(std::shared_ptr<io::Package> files, const Bootstrap* bootstrap, OpenStore openStore = {}, std::string remoteAddress = {});
};

} // namespace haylen::content
