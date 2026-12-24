// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `b051769709cac88e5cb5857af2533bdee8b9459dc42bef9d26ee511a012f6db4`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/storage/FileCodecProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.storage.FileCodec`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeStorageFileCodec final : public haylen::storage::FileCodecProvider {
  public:
    struct Answers {
        std::function<void(std::string_view path, std::span<const std::byte> bytes, HaylenSink output)> encode;
        std::function<void(std::string_view path, std::span<const std::byte> bytes, HaylenSink output)> decode;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void encode(std::string_view path, std::span<const std::byte> bytes, HaylenSink output) override {
        calls.emplace_back("encode");
        if (answers.encode) {
            answers.encode(path, bytes, output);
        }
    }

    void decode(std::string_view path, std::span<const std::byte> bytes, HaylenSink output) override {
        calls.emplace_back("decode");
        if (answers.decode) {
            answers.decode(path, bytes, output);
        }
    }
};

} // namespace haylen::test
