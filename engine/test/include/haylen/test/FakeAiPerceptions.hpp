// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `e016ab049042bafeb3f1b5a3e9eaf6f52e33705f9878e2a63e3438411ffd0d41`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ai/PerceptionsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ai.Perceptions`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAiPerceptions final : public haylen::ai::PerceptionsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::ai::PerceptionsClient::Options& options)> create;
        std::function<void(HaylenHandle perception)> release;
        std::function<void(HaylenHandle perception, const haylen::ai::PerceptionsClient::Stimulus& stimulus)> report;
        std::function<void(HaylenHandle perception, float seconds, HaylenSink events)> update;
        std::function<void(HaylenHandle perception, HaylenSink records)> getRecords;
        std::function<bool(HaylenHandle perception, std::uint64_t target)> forget;
        std::function<void(HaylenHandle perception, haylen::math::DVec3 offset)> shiftOrigin;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::ai::PerceptionsClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void release(HaylenHandle perception) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(perception);
        }
    }

    void report(HaylenHandle perception, const haylen::ai::PerceptionsClient::Stimulus& stimulus) override {
        calls.emplace_back("report");
        if (answers.report) {
            answers.report(perception, stimulus);
        }
    }

    void update(HaylenHandle perception, float seconds, HaylenSink events) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(perception, seconds, events);
        }
    }

    void getRecords(HaylenHandle perception, HaylenSink records) override {
        calls.emplace_back("getRecords");
        if (answers.getRecords) {
            answers.getRecords(perception, records);
        }
    }

    [[nodiscard]] bool forget(HaylenHandle perception, std::uint64_t target) override {
        calls.emplace_back("forget");
        if (answers.forget) {
            return answers.forget(perception, target);
        }
        return {};
    }

    void shiftOrigin(HaylenHandle perception, haylen::math::DVec3 offset) override {
        calls.emplace_back("shiftOrigin");
        if (answers.shiftOrigin) {
            answers.shiftOrigin(perception, offset);
        }
    }
};

} // namespace haylen::test
