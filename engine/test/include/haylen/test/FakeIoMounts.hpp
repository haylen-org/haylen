// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `6e0a17bf7a6113a127636227b91f2387f89366f5ebf3b5dfdf4028c48dea8535`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/io/MountsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.io.Mounts`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeIoMounts final : public haylen::io::MountsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::io::PackageClient package, HaylenOwner owner)> add;
        std::function<HaylenHandle(std::string_view path, HaylenOwner owner)> addPath;
        std::function<void(HaylenHandle mount)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::io::PackageClient package, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, package, owner);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle addPath(std::string_view path, HaylenOwner owner) override {
        calls.emplace_back("addPath");
        if (answers.addPath) {
            return answers.addPath(path, owner);
        }
        return {};
    }

    void remove(HaylenHandle mount) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(mount);
        }
    }
};

} // namespace haylen::test
