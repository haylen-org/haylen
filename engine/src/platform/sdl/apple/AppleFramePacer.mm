#import "platform/sdl/apple/AppleFramePacer.hpp"

#import "platform/Player.hpp"
#import "platform/sdl/apple/HaylenFramePacer.h"

namespace haylen::platform::sdl {

AppleFramePacer::AppleFramePacer() : wakeType(SDL_RegisterEvents(1)) {
    [HaylenFramePacer.shared startWithWakeType:wakeType];
}

void AppleFramePacer::hear(const core::EmbeddingClient::Report& report) {
    if (report.kind == core::EmbeddingClient::ReportKind::Started) {
        [HaylenFramePacer.shared followDevice:Player::getGpuDevice()];
        return;
    }

    if (report.kind == core::EmbeddingClient::ReportKind::Stopped) {
        [HaylenFramePacer.shared followDevice:nullptr];
    }
}

void AppleFramePacer::pace(int rate, int hiddenRate, bool hidden) {
    [HaylenFramePacer.shared paceAtRate:rate hiddenRate:hiddenRate hidden:hidden ? YES : NO];
}

void AppleFramePacer::followScreen() {
    [HaylenFramePacer.shared followScreen];
}

bool AppleFramePacer::receiveWake(const SDL_Event& event) {
    if (event.type != wakeType) {
        return false;
    }

    [HaylenFramePacer.shared receiveWake];
    return true;
}

bool AppleFramePacer::takeFrame() {
    return [HaylenFramePacer.shared takeFrame] == YES;
}

bool AppleFramePacer::beginFrame() {
    return true;
}

void AppleFramePacer::endFrame(bool) {}

void AppleFramePacer::skipFrame() {}

void AppleFramePacer::stop() {
    [HaylenFramePacer.shared stop];
}

} // namespace haylen::platform::sdl
