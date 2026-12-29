#import "runtime/sdl/apple/FramePacer.hpp"

#include <utility>

namespace haylen::platform::sdl::apple {

FramePacer::FramePacer(HaylenFramePacer* source, std::function<void()> play) : pacer(source), wakeType(SDL_RegisterEvents(1)) {
    [pacer startWithWakeType:wakeType play:std::move(play)];
}

void FramePacer::pace(int rate, int hiddenRate, bool hidden) {
    [pacer paceAtRate:rate hiddenRate:hiddenRate hidden:hidden ? YES : NO];
}

void FramePacer::followScreen() {
    [pacer followScreen];
}

void FramePacer::followWindow(SDL_Window*) {}

bool FramePacer::receiveWake(const SDL_Event& event) {
    if (event.type != wakeType) {
        return false;
    }

    [pacer receiveWake];
    return true;
}

bool FramePacer::takeFrame() {
    return [pacer takeFrame] == YES;
}

std::uint64_t FramePacer::getFrameTime() const {
    return pacer.frameTime;
}

bool FramePacer::beginFrame() {
    return true;
}

void FramePacer::endFrame(bool) {}

void FramePacer::skipFrame() {}

void FramePacer::stop() {
    [pacer stop];
}

} // namespace haylen::platform::sdl::apple
