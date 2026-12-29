// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `6598e13574384a262f8c3c3e278a5e7665154eb669d4911b154de7a0ac9a5098`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/input/RecordingsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.input.Recordings`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputRecordings final : public haylen::input::RecordingsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::input::RecordingsClient::Options& options)> create;
        std::function<HaylenHandle(std::span<const std::byte> bytes, HaylenOwner owner)> decode;
        std::function<void(HaylenHandle recording)> release;
        std::function<haylen::input::RecordingsClient::Description(HaylenHandle recording)> describe;
        std::function<void(HaylenHandle recording, HaylenSink buttons)> getButtons;
        std::function<void(HaylenHandle recording, std::uint32_t player, std::uint32_t buttons)> write;
        std::function<void(HaylenHandle recording, const haylen::input::RecordingsClient::Step& step)> advance;
        std::function<std::span<const std::byte>(HaylenHandle recording)> encode;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::input::RecordingsClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle decode(std::span<const std::byte> bytes, HaylenOwner owner) override {
        calls.emplace_back("decode");
        if (answers.decode) {
            return answers.decode(bytes, owner);
        }
        return {};
    }

    void release(HaylenHandle recording) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(recording);
        }
    }

    [[nodiscard]] haylen::input::RecordingsClient::Description describe(HaylenHandle recording) override {
        calls.emplace_back("describe");
        if (answers.describe) {
            return answers.describe(recording);
        }
        return {};
    }

    void getButtons(HaylenHandle recording, HaylenSink buttons) override {
        calls.emplace_back("getButtons");
        if (answers.getButtons) {
            answers.getButtons(recording, buttons);
        }
    }

    void write(HaylenHandle recording, std::uint32_t player, std::uint32_t buttons) override {
        calls.emplace_back("write");
        if (answers.write) {
            answers.write(recording, player, buttons);
        }
    }

    void advance(HaylenHandle recording, const haylen::input::RecordingsClient::Step& step) override {
        calls.emplace_back("advance");
        if (answers.advance) {
            answers.advance(recording, step);
        }
    }

    [[nodiscard]] std::span<const std::byte> encode(HaylenHandle recording) override {
        calls.emplace_back("encode");
        if (answers.encode) {
            return answers.encode(recording);
        }
        return {};
    }
};

} // namespace haylen::test
