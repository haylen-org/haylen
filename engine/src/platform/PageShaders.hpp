#pragma once

#include <memory>

#include "haylen/gpu/Api.hpp"
#include "haylen/io/Package.hpp"

namespace haylen::platform {

// The full shader packages of 3D that the SDK of the web keeps next to the runtime script, which a page downloads for the graphics API that it draws through: from the system interface of the build, the one of the web in `web/PageShaders.cpp`, or none in `unavailable/PageShaders.cpp`, where the SDK keeps its packages in a folder.
class PageShaders final {
  public:
    PageShaders() = delete;

    // The packages for the graphics API, whose files the page brings as they are asked for, or null on a system without a page. A file that did not download is asked for again.
    [[nodiscard]] static std::shared_ptr<const io::Package> open(gpu::Api api);

    // Starts bringing the index of the packages, so the first project of a page that waits for one does not wait for it.
    static void prepare(gpu::Api api);
};

} // namespace haylen::platform
