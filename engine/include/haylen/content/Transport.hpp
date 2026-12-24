#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>

#include "haylen/content/Error.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::content {

// Downloads the immutable files that serve protected content, whole or by byte range, for the content manager, which the content plugin builds over the provider of the service `haylen.content.Transport` of the plugin contract: the built-in plugin `haylen.content.http` over HTTP, or a plugin of any language that the app chooses in its place. A transport checks every response before a byte reaches the caller: its status, the range that the server sent and the length. HTTP lets a server answer a range with the whole file, as a content delivery network does with a file it has not cached yet, so such an answer streams the whole file to the caller, and a download that resumes appends only to the same file, which the validator of its first response names. Every callback runs on the frame thread through the event loop.
class Transport {
  public:
    struct Request {
        std::string url;

        // The first byte and the length of a range, or the whole file without a size, which may hold at most `maximumSize` bytes. A range of a file whose size the caller knows, such as a shard, names it, so an answer with the whole file must have that size.
        std::uint64_t offset = 0;
        std::optional<std::uint64_t> size{};
        std::uint64_t maximumSize = std::uint64_t{64} << 20;
        std::optional<std::uint64_t> fileSize{};

        // A download that resumes names the bytes of the range it holds already and the validator that the response that sent them had.
        std::uint64_t held = 0;
        std::string validator{};

        // The deadline of the whole request, which by default grows with the bytes it asks for, as `getTimeout` says.
        std::optional<std::chrono::milliseconds> timeout{};
    };

    // What the server answered before the body: whether it continues the bytes held or sends the range again from its start, or sends the whole file in place of the range, whose bytes then arrive from its first one, the validator of the file, empty when the server named none that resuming can use, and the size of the whole file when the server said it.
    struct Start {
        bool resumed = false;
        bool whole = false;
        std::string validator;
        std::optional<std::uint64_t> fileSize;
    };

    struct Callbacks {
        std::function<void(const Start&)> onStart{};
        std::function<void(std::span<const std::uint8_t>)> onBytes{};

        // Runs exactly once, without an error when every byte arrived, and nothing runs after it.
        std::function<void(core::Result<void, Error> result)> onComplete;
    };

    // A download that runs. Cancelling it ends it with `NetworkCancelled`.
    class Transfer {
      public:
        virtual ~Transfer() = default;

        virtual void cancel() = 0;
        [[nodiscard]] virtual bool isActive() const = 0;
    };

    virtual ~Transport() = default;

    // Starts a download, which ends without calling back once `owner` ends. The transport holds it until then or until it completes, so a caller keeps the transfer only to cancel it.
    virtual std::shared_ptr<Transfer> fetch(Request request, Callbacks callbacks, core::Lifetime owner) = 0;

    // One deadline covers a whole request, so it grows with the bytes asked for, enough for a slow but working connection.
    [[nodiscard]] static std::chrono::milliseconds getTimeout(std::uint64_t bytes) noexcept {
        return kBaseTimeout + std::chrono::milliseconds(bytes * 1000 / kSlowestBytesPerSecond);
    }

  private:
    static constexpr std::chrono::seconds kBaseTimeout{30};
    static constexpr std::uint64_t kSlowestBytesPerSecond = 32 * 1024;
};

} // namespace haylen::content
