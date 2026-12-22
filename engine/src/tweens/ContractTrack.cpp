#include "tweens/ContractTrack.hpp"

namespace haylen::tweens {

ContractTrack::~ContractTrack() {
    track.release();
}

void ContractTrack::begin() {
    track.begin();
}

void ContractTrack::render(float progress, int loops) {
    track.render(progress, loops);
}

// A target that ended takes no values, whatever the track of the plugin answers.
bool ContractTrack::isAlive() const {
    return !target.isEnded() && track.isAlive();
}

float ContractTrack::getDistance() const {
    return track.getDistance();
}

std::vector<std::string> ContractTrack::getFields() const {
    return {};
}

bool ContractTrack::release(std::string_view) {
    return true;
}

} // namespace haylen::tweens
