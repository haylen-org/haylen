#import "platform/sdl/apple/AppleFramePacer.hpp"

namespace haylen::platform::sdl {

AppleFramePacer::AppleFramePacer(HaylenFramePacer* source) : pacer(source), wakeType(SDL_RegisterEvents(1)) {
    [pacer startWithWakeType:wakeType];
}

void AppleFramePacer::pace(int rate, int hiddenRate, bool hidden) {
    [pacer paceAtRate:rate hiddenRate:hiddenRate hidden:hidden ? YES : NO];
}

void AppleFramePacer::followScreen() {
    [pacer followScreen];
}

bool AppleFramePacer::receiveWake(const SDL_Event& event) {
    if (event.type != wakeType) {
        return false;
    }

    [pacer receiveWake];
    return true;
}

bool AppleFramePacer::takeFrame() {
    return [pacer takeFrame] == YES;
}

bool AppleFramePacer::beginFrame() {
    return true;
}

void AppleFramePacer::endFrame(bool) {}

void AppleFramePacer::skipFrame() {}

void AppleFramePacer::stop() {
    [pacer stop];
}

} // namespace haylen::platform::sdl
