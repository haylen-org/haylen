// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `18ad32d9729d552dd193528632ff5027bee039fd1ce790c17d8867a30c072189`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/net/MatchmakersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.net.Matchmakers`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetMatchmakers final : public haylen::net::MatchmakersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::net::MatchmakerClient matchmaker, HaylenOwner owner)> add;
        std::function<void(HaylenHandle matchmaker)> remove;
        std::function<haylen::net::MatchmakerClient(std::string_view name)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view name, haylen::net::MatchmakerClient matchmaker, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, matchmaker, owner);
        }
        return {};
    }

    void remove(HaylenHandle matchmaker) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(matchmaker);
        }
    }

    [[nodiscard]] haylen::net::MatchmakerClient find(std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(name);
        }
        return {};
    }
};

} // namespace haylen::test
