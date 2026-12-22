// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `8edfbdcbd8a090a468fb637cdf732ee1c42799aa4c40a59481217e9b7014d079`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/audio/InputProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.audio.Input`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAudioInput final : public haylen::audio::InputProvider {
  public:
    struct Answers {
        std::function<haylen::audio::RecordingClient(const haylen::audio::InputClient::Request& request, haylen::audio::SinkClient sink)> open;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::audio::RecordingClient open(const haylen::audio::InputClient::Request& request, haylen::audio::SinkClient sink) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(request, sink);
        }
        return {};
    }
};

} // namespace haylen::test
