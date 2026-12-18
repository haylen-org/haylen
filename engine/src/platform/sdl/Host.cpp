#include "platform/sdl/Host.hpp"

#if defined(__EMSCRIPTEN__)
#include "platform/web/WebPage.hpp"
#endif

namespace haylen::platform::sdl {

// A page hears what every batch of a development server did.
void Host::developmentEnabled([[maybe_unused]] DevelopmentSession& session) {
#if defined(__EMSCRIPTEN__)
    session.addReporter(&WebPage::reportReloaded);
#endif
}

} // namespace haylen::platform::sdl
