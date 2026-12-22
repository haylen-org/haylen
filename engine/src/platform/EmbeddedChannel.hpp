#pragma once

#include <string>
#include <vector>

#include "haylen/core/Json.hpp"
#include "platform/EmbeddedAudio.hpp"

namespace haylen::platform {

// What an embedded app and the app around it share: the messages that each one sent the other since the other last read them, with the storage that each delivery reuses, and the sound of the embedded app. Both apps run on the frame thread, so the messages need no lock.
struct EmbeddedChannel {
    struct Message {
        std::string name;
        core::Json data;
    };

    std::vector<Message> toApp;
    std::vector<Message> toHost;
    std::vector<Message> delivering;
    EmbeddedAudio audio;
};

} // namespace haylen::platform
