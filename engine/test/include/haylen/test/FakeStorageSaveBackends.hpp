// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `bfa0c5c3f2f20b5730664645880cb4d35ceea6fc29e0f9df6b49c6bceab84554`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/storage/SaveBackendsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.storage.SaveBackends`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeStorageSaveBackends final : public haylen::storage::SaveBackendsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::storage::SaveBackendClient backend, HaylenOwner owner)> add;
        std::function<void(HaylenHandle backend)> remove;
        std::function<haylen::storage::SaveBackendClient(std::string_view name)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::storage::SaveBackendClient backend, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, backend, owner);
        }
        return {};
    }

    void remove(HaylenHandle backend) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(backend);
        }
    }

    [[nodiscard]] haylen::storage::SaveBackendClient find(std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(name);
        }
        return {};
    }
};

} // namespace haylen::test
