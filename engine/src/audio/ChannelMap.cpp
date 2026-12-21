#include "audio/ChannelMap.hpp"

#include <utility>
#include <vector>

namespace haylen::audio {

void ChannelMap::write(const ChannelLayout& layout, std::span<ma_channel> map) noexcept {
    const std::vector<ChannelLayout::Speaker>& speakers = layout.getSpeakers();
    for (std::size_t channel = 0; channel < speakers.size() && channel < map.size(); ++channel) {
        map[channel] = toChannel(speakers[channel]);
    }
}

ChannelLayout ChannelMap::read(const ma_channel* map, ma_uint32 channels) {
    std::vector<ChannelLayout::Speaker> speakers;
    speakers.reserve(channels);
    for (ma_uint32 channel = 0; channel < channels; ++channel) {
        speakers.push_back(toSpeaker(map[channel]));
    }

    return ChannelLayout(std::move(speakers));
}

ma_channel ChannelMap::toChannel(ChannelLayout::Speaker speaker) noexcept {
    switch (speaker) {
    case ChannelLayout::Speaker::Mono:
        return MA_CHANNEL_MONO;
    case ChannelLayout::Speaker::FrontLeft:
        return MA_CHANNEL_FRONT_LEFT;
    case ChannelLayout::Speaker::FrontRight:
        return MA_CHANNEL_FRONT_RIGHT;
    case ChannelLayout::Speaker::FrontCenter:
        return MA_CHANNEL_FRONT_CENTER;
    case ChannelLayout::Speaker::LowFrequency:
        return MA_CHANNEL_LFE;
    case ChannelLayout::Speaker::BackLeft:
        return MA_CHANNEL_BACK_LEFT;
    case ChannelLayout::Speaker::BackRight:
        return MA_CHANNEL_BACK_RIGHT;
    case ChannelLayout::Speaker::BackCenter:
        return MA_CHANNEL_BACK_CENTER;
    case ChannelLayout::Speaker::SideLeft:
        return MA_CHANNEL_SIDE_LEFT;
    case ChannelLayout::Speaker::SideRight:
        return MA_CHANNEL_SIDE_RIGHT;
    case ChannelLayout::Speaker::Other:
        break;
    }

    return MA_CHANNEL_NONE;
}

ChannelLayout::Speaker ChannelMap::toSpeaker(ma_channel channel) noexcept {
    switch (channel) {
    case MA_CHANNEL_MONO:
        return ChannelLayout::Speaker::Mono;
    case MA_CHANNEL_FRONT_LEFT:
        return ChannelLayout::Speaker::FrontLeft;
    case MA_CHANNEL_FRONT_RIGHT:
        return ChannelLayout::Speaker::FrontRight;
    case MA_CHANNEL_FRONT_CENTER:
        return ChannelLayout::Speaker::FrontCenter;
    case MA_CHANNEL_LFE:
        return ChannelLayout::Speaker::LowFrequency;
    case MA_CHANNEL_BACK_LEFT:
        return ChannelLayout::Speaker::BackLeft;
    case MA_CHANNEL_BACK_RIGHT:
        return ChannelLayout::Speaker::BackRight;
    case MA_CHANNEL_BACK_CENTER:
        return ChannelLayout::Speaker::BackCenter;
    case MA_CHANNEL_SIDE_LEFT:
        return ChannelLayout::Speaker::SideLeft;
    case MA_CHANNEL_SIDE_RIGHT:
        return ChannelLayout::Speaker::SideRight;
    default:
        return ChannelLayout::Speaker::Other;
    }
}

} // namespace haylen::audio
