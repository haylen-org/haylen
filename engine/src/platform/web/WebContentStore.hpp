#pragma once

namespace haylen::platform {

class WebStoreFiles;

// The content store of the page for the life of the process, which the web runtime adds to the capabilities of its runtime: the files of the store that the app plays from, which the answers of the page reach through the process, since the exports of the module carry no data pointer.
struct WebContentStore {
    WebStoreFiles* files = nullptr;
};

} // namespace haylen::platform
