// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `98004491c00b0ae3c8a3db93e7e40214d567d66de8beb5a69e03fb7d1a876dcb`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/io/FileSystemsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.io.FileSystems`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeIoFileSystems final : public haylen::io::FileSystemsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view scheme, haylen::io::PackageClient fileSystem, HaylenOwner owner)> add;
        std::function<void(HaylenHandle fileSystem)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view scheme, haylen::io::PackageClient fileSystem, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(scheme, fileSystem, owner);
        }
        return {};
    }

    void remove(HaylenHandle fileSystem) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(fileSystem);
        }
    }
};

} // namespace haylen::test
