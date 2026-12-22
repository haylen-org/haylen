// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `b6957c89d29ee36e1a004a9537f6f13a2ec79cb7da3f056a9a540b11470615d8`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/StreamsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.Streams`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformStreams final : public haylen::platform::StreamsProvider {
  public:
    struct Answers {
        std::function<haylen::platform::VideoStreamClient(const haylen::platform::StreamsClient::VideoOptions& options)> openVideo;
        std::function<haylen::platform::AudioStreamClient(const haylen::platform::StreamsClient::AudioOptions& options)> openAudio;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::VideoStreamClient openVideo(const haylen::platform::StreamsClient::VideoOptions& options) override {
        calls.emplace_back("openVideo");
        if (answers.openVideo) {
            return answers.openVideo(options);
        }
        return {};
    }

    [[nodiscard]] haylen::platform::AudioStreamClient openAudio(const haylen::platform::StreamsClient::AudioOptions& options) override {
        calls.emplace_back("openAudio");
        if (answers.openAudio) {
            return answers.openAudio(options);
        }
        return {};
    }
};

} // namespace haylen::test
