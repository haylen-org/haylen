#include "haylen/net/RemoteFile.hpp"

#include <algorithm>
#include <charconv>
#include <condition_variable>
#include <format>
#include <fstream>
#include <functional>
#include <limits>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/PluginCalls.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/net/Http.hpp"
#include "haylen/net/RemoteFiles.hpp"

namespace haylen::net {

// What the file shares with its requests and the writes of its cache, which may outlive it. Every member below the mutex changes under it. The bytes of a block live in memory while the block gathers and until its write reached the cache, and on the disk from then on, in a slot that a later block may take, so a read finds them in one of those places or waits.
struct RemoteFile::State : std::enable_shared_from_this<State> {
    // One request of a run of blocks, whose bytes gather in memory until the block they fill is whole.
    struct Fetch {
        std::uint64_t nextBlock = 0;
        std::uint64_t endBlock = 0;
        std::vector<std::uint8_t> gathered;
        Http::Transfer transfer;
        std::chrono::steady_clock::time_point lastBytes;
        bool probe = false;
        bool rejected = false;
        bool stalled = false;
    };

    // The first byte of an answer and the size of its whole file.
    struct Range {
        std::uint64_t first = 0;
        std::uint64_t size = 0;
    };

    // A callback of `whenReady` and the bytes it waits for.
    struct Waiter {
        std::uint64_t offset = 0;
        std::chrono::steady_clock::time_point deadline;
        std::function<void(core::Result<void>)> done;
        core::Lifetime owner;
    };

    struct Answer {
        std::function<void(core::Result<void>)> done;
        core::Result<void> result;
    };

    // What an entity tag starts with when its server vouches only for the same meaning, not for the same bytes.
    static constexpr std::string_view kWeakMark = "W/";
    static constexpr std::uint64_t kFree = std::numeric_limits<std::uint64_t>::max();
    static constexpr std::uint64_t kUnknownSize = std::numeric_limits<std::uint64_t>::max();
    static constexpr std::chrono::milliseconds kFirstPause{250};
    static constexpr std::chrono::milliseconds kLongestPause{4000};

    // A source that reads forward keeps one connection for as long as it sends, so no request has a deadline of its own: a ranged request that sends nothing for the timeout of the options stops and is asked for again, and a read that waits has the timeout as its deadline.
    static constexpr std::chrono::hours kStreamDeadline{24 * 365};

    State(core::JobSystem& owningJobs, Http& httpClient, core::Lifetime lifetime, bool canWait, std::string url, const Options& wanted, std::filesystem::path cache) : jobs(owningJobs), client(httpClient), owner(std::move(lifetime)), waits(canWait), address(std::move(url)), options(wanted), path(std::move(cache)), writes(owningJobs, core::JobSystem::Pool::Io), slotCount(static_cast<std::size_t>(wanted.cacheBytes / kBlockBytes)), slotBlocks(slotCount, kFree), slotUses(slotCount, 0) {}

    void openCache() {
        std::filesystem::create_directories(path.parent_path());
        file.open(path, std::ios::binary | std::ios::in | std::ios::out | std::ios::trunc);
        if (!file.is_open()) {
            throw std::runtime_error(std::format("The cache of the file \"{}\" could not be made on the disk of the app.", address));
        }
    }

    // Asks for the start of the file, whose answer tells how the server serves it.
    void start() {
        const std::scoped_lock lock(mutex);
        const auto probe = std::make_shared<Fetch>();
        probe->probe = true;
        probe->endBlock = options.readAheadBytes / kBlockBytes;
        for (std::uint64_t block = 0; block < probe->endBlock; ++block) {
            requested.insert(block);
        }

        fetches.push_back(probe);
        post(probe, 0, options.readAheadBytes - 1);
    }

    void awaitAnswer() {
        const core::PluginCalls::Wait wait(mutex, changed);
        std::unique_lock lock(mutex);
        if (!waits && !answered && !failure) {
            throw Waiting(std::format("The server of \"{}\" has not answered yet, and this platform reads files of the network only once their bytes arrived.", address), 0);
        }

        const auto deadline = std::chrono::steady_clock::now() + options.timeout;
        if (!changed.wait_until(lock, deadline, [this, &wait] { return answered || failure.has_value() || wait.isOver(); })) {
            throw Error({.code = std::string(kTimeout), .message = std::format("The server of \"{}\" did not answer within {} seconds.", address, getTimeoutSeconds())});
        }

        if (!answered && !failure) {
            throw makeEnded();
        }

        if (failure) {
            throw Error(*failure);
        }
    }

    void post(const std::shared_ptr<Fetch>& fetch, std::uint64_t first, std::uint64_t last) {
        fetch->lastBytes = std::chrono::steady_clock::now();
        jobs.postToFrame([self = shared_from_this(), fetch, first, last] { self->begin(fetch, first, last); }, owner);
    }

    // Starts a request on the frame thread, where the client runs. A later request names the version of the file that the first one found, so a file that changed on its server answers whole instead of mixing two versions.
    void begin(const std::shared_ptr<Fetch>& fetch, std::uint64_t first, std::uint64_t last) {
        Http::Request request{.url = address};
        {
            const std::scoped_lock lock(mutex);
            if (failure || owner.isEnded()) {
                return;
            }

            request.headers.emplace_back("Range", std::format("bytes={}-{}", first, last));
            if (!fetch->probe && !validator.empty()) {
                request.headers.emplace_back("If-Range", validator);
            }
        }

        request.timeout = kStreamDeadline;
        request.maxResponseBytes = std::numeric_limits<std::uint64_t>::max();
        const std::shared_ptr<State> self = shared_from_this();

        // clang-format off
        Http::Callbacks callbacks{
            .onHead = [self, fetch](const Http::Head& head) { self->receiveHead(*fetch, head); },
            .onChunk = [self, fetch](std::string_view chunk) { self->receiveBytes(*fetch, chunk); },
            .onProgress = {},
            .onComplete = [self, fetch](const core::Result<void, Http::Failure>& ended) { self->complete(fetch, ended.isOk() ? std::nullopt : std::optional(ended.getFailure())); },
        };
        // clang-format on

        Http::Transfer transfer = client.stream(std::move(request), std::move(callbacks), {.owner = owner});
        const std::scoped_lock lock(mutex);
        fetch->transfer = transfer;
        if (failure || fetch->stalled) {
            transfer.cancel();
        }
    }

    void receiveHead(Fetch& fetch, const Http::Head& head) {
        const std::scoped_lock lock(mutex);
        if (failure) {
            return;
        }

        if (fetch.probe) {
            readKind(fetch, head);
            answered = true;
            changed.notify_all();
            return;
        }

        // A later range that comes whole or names another size or another entity tag belongs to another version of the file, while an error status and a range that nobody asked for are failures that the next read tries again.
        const std::optional<Range> range = head.status == 206 ? readRange(head.findHeader("Content-Range").value_or("")) : std::nullopt;
        const std::string_view answeredTag = readTag(head);
        const bool sameVersion = range && range->size == size && (answeredTag.empty() || tag.empty() || answeredTag == tag);
        if (sameVersion && range->first == fetch.nextBlock * kBlockBytes) {
            return;
        }

        fetch.rejected = true;
        fetch.transfer.cancel();
        if (head.status >= 400) {
            lastFailure = std::format("The server answered a range of \"{}\" with the status {}.", address, head.status);
        } else if (sameVersion) {
            lastFailure = std::format("The server of \"{}\" answered another range than the one it was asked for.", address);
        } else {
            fail({.message = std::format("The file \"{}\" changed on its server while it was read.", address)});
        }
    }

    // A ranged answer serves every offset of a file of a known size, a whole answer with a size sends the file from its start, which must fit the cache, and a whole answer without a size is a live source.
    void readKind(Fetch& fetch, const Http::Head& head) {
        if (!head.isOk()) {
            fetch.rejected = true;
            fetch.transfer.cancel();
            fail({.message = std::format("The server answered \"{}\" with the status {}.", address, head.status)});
            return;
        }

        if (head.status == 206) {
            const std::optional<Range> range = readRange(head.findHeader("Content-Range").value_or(""));
            if (!range || range->first != 0) {
                fetch.rejected = true;
                fetch.transfer.cancel();
                fail({.message = std::format("The server of \"{}\" answered the first range of the file without its size or with other bytes.", address)});
                return;
            }

            kind = Kind::Ranges;
            size = range->size;

            // HTTP lets `If-Range` name only a strong validator, so the ranges of a server that marks its own as weak are told apart by the tag of each answer alone.
            tag = readTag(head);
            const std::string_view header = head.findHeader("ETag").value_or("");
            validator = header.starts_with(kWeakMark) ? std::string() : std::string(header);
            for (std::uint64_t block = getBlockCount(); block < fetch.endBlock; ++block) {
                requested.erase(block);
            }

            fetch.endBlock = std::min(fetch.endBlock, getBlockCount());
            return;
        }

        requested.clear();
        fetch.endBlock = kFree;
        kind = head.contentLength ? Kind::Whole : Kind::Live;
        size = head.contentLength.value_or(kUnknownSize);
        if (kind == Kind::Whole && size > slotCount * kBlockBytes) {
            fetch.rejected = true;
            fetch.transfer.cancel();
            fail({.message = std::format("The server of \"{}\" sends the whole file of {} bytes, which does not fit the cache of {} bytes. Raise the size of the cache or serve the file in ranges.", address, size, slotCount * kBlockBytes)});
        }
    }

    // The entity tag of an answer without its weak mark, which a server may add to the tag of the same bytes.
    [[nodiscard]] static std::string_view readTag(const Http::Head& head) {
        std::string_view header = head.findHeader("ETag").value_or("");
        if (header.starts_with(kWeakMark)) {
            header.remove_prefix(kWeakMark.size());
        }

        return header;
    }

    // Reads a `Content-Range` such as `bytes 0-1023/52000`, or nothing where a server that does not know the size of the file writes it as `*`.
    [[nodiscard]] static std::optional<Range> readRange(std::string_view text) {
        const std::size_t dash = text.find('-');
        const std::size_t slash = text.rfind('/');
        if (!text.starts_with("bytes ") || dash == std::string_view::npos || slash == std::string_view::npos || slash < dash) {
            return std::nullopt;
        }

        const std::optional<std::uint64_t> first = readNumber(text.substr(6, dash - 6));
        const std::optional<std::uint64_t> size = readNumber(text.substr(slash + 1));
        if (!first || !size) {
            return std::nullopt;
        }

        return Range{.first = *first, .size = *size};
    }

    [[nodiscard]] static std::optional<std::uint64_t> readNumber(std::string_view text) {
        std::uint64_t number = 0;
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
        if (error != std::errc{} || end != text.data() + text.size()) {
            return std::nullopt;
        }

        return number;
    }

    void receiveBytes(Fetch& fetch, std::string_view chunk) {
        const std::scoped_lock lock(mutex);
        if (failure || fetch.rejected) {
            return;
        }

        fetch.lastBytes = std::chrono::steady_clock::now();
        const auto* bytes = reinterpret_cast<const std::uint8_t*>(chunk.data());
        std::size_t used = 0;
        while (used < chunk.size() && !fetch.rejected && fetch.nextBlock < std::min(fetch.endBlock, getBlockCount())) {
            const std::size_t room = static_cast<std::size_t>(getBlockBytes(fetch.nextBlock)) - fetch.gathered.size();
            const std::size_t count = std::min(room, chunk.size() - used);
            fetch.gathered.insert(fetch.gathered.end(), bytes + used, bytes + used + count);
            used += count;
            if (fetch.gathered.size() == getBlockBytes(fetch.nextBlock)) {
                finishBlock(fetch);
            }
        }

        changed.notify_all();
    }

    // Hands a whole block to the cache. A live source that sent a cache of bytes that no reader reached yet ends there instead, since a block more would take the place of bytes still unread.
    void finishBlock(Fetch& fetch) {
        const std::uint64_t block = fetch.nextBlock;
        if (kind == Kind::Live && block >= slotCount && block - slotCount >= frontier / kBlockBytes) {
            fetch.rejected = true;
            fetch.transfer.cancel();
            size = block * kBlockBytes;
            core::Log::warning("The live source \"{}\" sent more than its cache of {} bytes holds before it was played, so it ends there.", address, slotCount * kBlockBytes);
            return;
        }

        auto bytes = std::make_shared<const std::vector<std::uint8_t>>(std::move(fetch.gathered));
        fetch.gathered = {};
        ++fetch.nextBlock;
        pending[block] = bytes;
        requested.erase(block);
        writes.post([self = shared_from_this(), block, bytes] { self->store(block, *bytes); });
    }

    // A ranged request that failed gives its blocks back, so a read that waits asks for them again after a pause that grows with every failure in a row. A source that reads forward ends with its connection: a live source where its server ended it, and one whose connection broke and a whole file with a failure.
    void complete(const std::shared_ptr<Fetch>& fetch, std::optional<Http::Failure> ended) {
        const std::scoped_lock lock(mutex);
        std::erase(fetches, fetch);
        changed.notify_all();
        if (failure) {
            return;
        }

        if (fetch->probe && !answered) {
            fail({.code = describe(ended), .message = ended ? ended->message : std::format("The server of \"{}\" ended its answer before it began.", address)});
            return;
        }

        if (kind != Kind::Ranges) {
            completeForward(*fetch, ended);
            return;
        }

        for (std::uint64_t block = fetch->nextBlock; block < fetch->endBlock; ++block) {
            requested.erase(block);
        }

        const bool whole = fetch->nextBlock >= std::min(fetch->endBlock, getBlockCount());
        if (whole && !ended) {
            pause = kFirstPause;
            warned = false;
            return;
        }

        if (fetch->stalled) {
            lastFailure = std::format("The server of \"{}\" sent no bytes of a range for {} seconds.", address, getTimeoutSeconds());
        } else if (!fetch->rejected && (lastFailure.empty() || ended)) {
            lastFailure = ended ? ended->message : std::format("The server of \"{}\" ended a range before its last byte.", address);
        }

        retryAt = std::chrono::steady_clock::now() + pause;
        pause = std::min(pause * 2, kLongestPause);
        if (!warned) {
            warned = true;
            core::Log::warning("A range of the file \"{}\" did not arrive, so it is asked for again while a read waits for it. {}", address, lastFailure);
        }
    }

    void completeForward(Fetch& fetch, const std::optional<Http::Failure>& ended) {
        if (fetch.rejected) {
            return;
        }

        if (kind == Kind::Whole) {
            if (fetch.nextBlock < getBlockCount()) {
                fail({.code = describe(ended), .message = std::format("The connection of \"{}\" ended before the whole file arrived. {}", address, ended ? ended->message : std::string())});
            }

            return;
        }

        if (ended) {
            fail({.code = describe(ended), .message = std::format("The connection of the live source \"{}\" broke. {}", address, ended->message)});
            return;
        }

        // Every block before the last one of a live source is full, so the bytes that still gather end it.
        size = fetch.nextBlock * kBlockBytes + fetch.gathered.size();
        if (!fetch.gathered.empty()) {
            finishBlock(fetch);
        }
    }

    // Writes a block into its slot of the cache on the I/O pool, one write at a time. A source that reads forward fills the slots in turn, and a ranged file takes a free slot or the one read longest ago.
    void store(std::uint64_t block, const std::vector<std::uint8_t>& bytes) {
        std::size_t slot = 0;
        {
            const std::scoped_lock lock(mutex);
            if (failure) {
                return;
            }

            slot = pickSlot(block);
            if (slotBlocks[slot] != kFree) {
                slots.erase(slotBlocks[slot]);
                slotBlocks[slot] = kFree;
            }
        }

        bool written = false;
        {
            const std::scoped_lock lock(fileMutex);
            file.seekp(static_cast<std::streamoff>(slot * kBlockBytes));
            file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            file.flush();
            written = file.good();
        }

        const std::scoped_lock lock(mutex);
        if (!written) {
            fail({.message = std::format("The cache of the file \"{}\" could not be written to the disk of the app.", address)});
            return;
        }

        slotBlocks[slot] = block;
        slotUses[slot] = ++tick;
        slots[block] = slot;
        pending.erase(block);
        changed.notify_all();
    }

    [[nodiscard]] std::size_t pickSlot(std::uint64_t block) const {
        if (kind != Kind::Ranges) {
            return static_cast<std::size_t>(block % slotCount);
        }

        std::size_t oldest = 0;
        for (std::size_t slot = 0; slot < slotCount; ++slot) {
            if (slotBlocks[slot] == kFree) {
                return slot;
            }

            if (slotUses[slot] < slotUses[oldest]) {
                oldest = slot;
            }
        }

        return oldest;
    }

    // Stops the ranged requests that sent nothing for the timeout, whose blocks then return, and asks for the blocks from the offset through the read-ahead that are neither in the cache nor on their way, one request for each run of them. A file whose first answer has not come asks for nothing more, since only that answer tells its size, its version and whether its server sends ranges.
    void request(std::uint64_t offset) {
        if (!answered || kind != Kind::Ranges) {
            return;
        }

        const auto now = std::chrono::steady_clock::now();
        for (const std::shared_ptr<Fetch>& fetch : fetches) {
            if (!fetch->stalled && now - fetch->lastBytes > options.timeout) {
                fetch->stalled = true;
                fetch->transfer.cancel();
            }
        }

        if (now < retryAt) {
            return;
        }

        const std::uint64_t last = (std::min(size, offset + options.readAheadBytes) - 1) / kBlockBytes;
        for (std::uint64_t block = offset / kBlockBytes; block <= last; ++block) {
            if (isHeld(block)) {
                continue;
            }

            std::uint64_t end = block;
            while (end + 1 <= last && !isHeld(end + 1)) {
                ++end;
            }

            const auto fetch = std::make_shared<Fetch>();
            fetch->nextBlock = block;
            fetch->endBlock = end + 1;
            for (std::uint64_t taken = block; taken <= end; ++taken) {
                requested.insert(taken);
            }

            fetches.push_back(fetch);
            post(fetch, block * kBlockBytes, std::min(size, (end + 1) * kBlockBytes) - 1);
            block = end;
        }
    }

    [[nodiscard]] bool isHeld(std::uint64_t block) const {
        return slots.contains(block) || pending.contains(block) || requested.contains(block);
    }

    // Copies the bytes at the offset that arrived, up to the end of their block, from the cache, the memory of a block on its way to the cache or the block that gathers, and returns how many, or none when the block left the cache meanwhile. The lock of the mutex opens while the disk reads, so the frame thread never waits for the disk.
    [[nodiscard]] std::optional<std::size_t> copy(std::unique_lock<std::mutex>& lock, std::uint64_t offset, std::span<std::uint8_t> target) {
        const std::uint64_t block = offset / kBlockBytes;
        const auto within = static_cast<std::size_t>(offset % kBlockBytes);
        const std::size_t wanted = std::min<std::size_t>(target.size(), static_cast<std::size_t>(getBlockBytes(block)) - within);
        if (const auto found = pending.find(block); found != pending.end()) {
            const std::vector<std::uint8_t>& bytes = *found->second;
            const std::size_t count = std::min(wanted, bytes.size() - std::min(within, bytes.size()));
            std::copy_n(bytes.begin() + static_cast<std::ptrdiff_t>(within), count, target.begin());
            return count;
        }

        if (const auto found = slots.find(block); found != slots.end()) {
            const std::size_t slot = found->second;
            slotUses[slot] = ++tick;
            lock.unlock();
            readSlot(slot, within, target.first(wanted));
            lock.lock();

            // A later block may have taken the slot while the disk read, so the read asks for its block again.
            return slotBlocks[slot] == block ? std::optional(wanted) : std::nullopt;
        }

        for (const std::shared_ptr<Fetch>& fetch : fetches) {
            if (fetch->nextBlock == block && fetch->gathered.size() > within) {
                const std::size_t count = std::min(wanted, fetch->gathered.size() - within);
                std::copy_n(fetch->gathered.begin() + static_cast<std::ptrdiff_t>(within), count, target.begin());
                return count;
            }
        }

        return 0;
    }

    // Tells whether every byte from the offset up to the end is there, in the cache or on its way to it.
    [[nodiscard]] bool isThere(std::uint64_t offset, std::uint64_t end) const {
        for (std::uint64_t at = offset; at < end;) {
            const std::uint64_t block = at / kBlockBytes;
            const std::uint64_t blockEnd = std::min(end, (block + 1) * kBlockBytes);
            if (slots.contains(block) || pending.contains(block)) {
                at = blockEnd;
                continue;
            }

            const auto gathering = std::ranges::find_if(fetches, [block](const std::shared_ptr<Fetch>& fetch) { return fetch->nextBlock == block; });
            return gathering != fetches.end() && block * kBlockBytes + (*gathering)->gathered.size() >= end;
        }

        return true;
    }

    void readSlot(std::size_t slot, std::size_t within, std::span<std::uint8_t> target) {
        const std::scoped_lock lock(fileMutex);
        file.seekg(static_cast<std::streamoff>(slot * kBlockBytes + within));
        file.read(reinterpret_cast<char*>(target.data()), static_cast<std::streamsize>(target.size()));
        if (!file.good()) {
            file.clear();
            throw std::runtime_error(std::format("The cache of the file \"{}\" could not be read from the disk of the app.", address));
        }
    }

    [[nodiscard]] std::size_t read(std::uint64_t offset, std::span<std::uint8_t> target) {
        const core::PluginCalls::Wait wait(mutex, changed);
        std::unique_lock lock(mutex);
        if (kind == Kind::Live) {
            frontier = std::max(frontier, offset);
        }

        auto deadline = std::chrono::steady_clock::now() + options.timeout;
        std::size_t done = 0;
        while (done < target.size()) {
            if (failure) {
                throw Error(*failure);
            }

            const std::uint64_t at = offset + done;
            if (at >= size) {
                break;
            }

            request(at);
            const std::span<std::uint8_t> rest = target.subspan(done, static_cast<std::size_t>(std::min<std::uint64_t>(target.size() - done, size - at)));
            const std::optional<std::size_t> count = copy(lock, at, rest);
            if (!count) {
                continue;
            }

            if (*count > 0) {
                done += *count;
                deadline = std::chrono::steady_clock::now() + options.timeout;
                continue;
            }

            if (kind != Kind::Ranges && at / kBlockBytes + slotCount < getFinishedBlocks()) {
                throw std::runtime_error(std::format("The file \"{}\" reads only forward, and its bytes at the offset {} already left its cache.", address, at));
            }

            if (!waits) {
                throw Waiting(std::format("The bytes of \"{}\" at the offset {} have not arrived yet, and this platform reads files of the network only once their bytes arrived.", address, at), at);
            }

            if (wait.isOver()) {
                throw makeEnded();
            }

            const auto now = std::chrono::steady_clock::now();
            if (now >= deadline) {
                throw Error(makeLate());
            }

            changed.wait_until(lock, kind == Kind::Ranges && retryAt > now ? std::min(deadline, retryAt) : deadline);
        }

        return done;
    }

    // The failure of a read that a decoder of a plugin waited for as the plugin left.
    [[nodiscard]] Error makeEnded() const {
        return Error({.code = std::string(core::Failure::kCancelled), .message = std::format("The plugin that read the file \"{}\" left before its bytes arrived.", address)});
    }

    // The failure of a read whose bytes did not arrive within the timeout, with what the last request told.
    [[nodiscard]] core::Failure makeLate() const {
        return {.code = std::string(kTimeout), .message = std::format("The file \"{}\" sent no bytes for {} seconds. {}", address, getTimeoutSeconds(), lastFailure)};
    }

    // The code of a connection that ended too early, with a failure of the client or without one.
    [[nodiscard]] static std::string describe(const std::optional<Http::Failure>& ended) {
        return std::string(core::EnumNames<Http::Failure::Code>::name(ended ? ended->code : Http::Failure::Code::Interrupted));
    }

    // The blocks that a source that reads forward finished, which the gathering request counts.
    [[nodiscard]] std::uint64_t getFinishedBlocks() const {
        std::uint64_t finished = 0;
        for (const std::shared_ptr<Fetch>& fetch : fetches) {
            finished = std::max(finished, fetch->nextBlock);
        }

        for (const auto& [block, slot] : slots) {
            finished = std::max(finished, block + 1);
        }

        return finished;
    }

    [[nodiscard]] bool isWaiting(std::uint64_t offset) {
        const std::scoped_lock lock(mutex);
        return isMissing(offset);
    }

    // Asks for the bytes after the offset that a reader takes next and tells whether some have not arrived, under the mutex.
    [[nodiscard]] bool isMissing(std::uint64_t offset) {
        if (failure || offset >= size) {
            return false;
        }

        request(offset);
        return !isThere(offset, std::min(size, offset + kReadyBytes));
    }

    void addWaiter(std::uint64_t offset, std::function<void(core::Result<void>)> done, core::Lifetime waiterOwner) {
        const std::scoped_lock lock(mutex);
        waiters.push_back({.offset = offset, .deadline = std::chrono::steady_clock::now() + options.timeout, .done = std::move(done), .owner = std::move(waiterOwner)});
    }

    // Hands the waiters whose bytes arrived, whose file failed or whose time ran out their answers outside the mutex, since an answer may read the file again.
    void serve() {
        {
            const std::scoped_lock lock(mutex);
            const auto now = std::chrono::steady_clock::now();
            for (auto waiter = waiters.begin(); waiter != waiters.end();) {
                if (waiter->owner.isEnded()) {
                    waiter = waiters.erase(waiter);
                    continue;
                }

                core::Result<void> answer;
                const bool missing = isMissing(waiter->offset);
                if (failure) {
                    answer = *failure;
                } else if (missing && now < waiter->deadline) {
                    ++waiter;
                    continue;
                } else if (missing) {
                    answer = makeLate();
                }

                answers.push_back({.done = std::move(waiter->done), .result = std::move(answer)});
                waiter = waiters.erase(waiter);
            }
        }

        core::FailureList failures;
        for (Answer& answer : answers) {
            failures.attempt([&answer] { answer.done(std::move(answer.result)); });
        }

        answers.clear();
        failures.raise();
    }

    void fail(core::Failure reason) {
        if (failure) {
            return;
        }

        failure = std::move(reason);
        for (const std::shared_ptr<Fetch>& fetch : fetches) {
            fetch->transfer.cancel();
        }

        changed.notify_all();
    }

    // The cache leaves the disk once the writes before it finished.
    void discard() {
        // clang-format off
        writes.post([self = shared_from_this()] {
            {
                const std::scoped_lock lock(self->fileMutex);
                self->file.close();
            }

            std::error_code error;
            std::filesystem::remove(self->path, error);
            if (error) {
                core::Log::warning("The cache of the file \"{}\" could not leave the disk of the app, so the storage removes it at the next start.", self->address);
            }
        });
        // clang-format on
    }

    [[nodiscard]] std::uint64_t getBlockBytes(std::uint64_t block) const noexcept {
        return std::min(kBlockBytes, size - std::min(size, block * kBlockBytes));
    }

    [[nodiscard]] std::uint64_t getBlockCount() const noexcept {
        return size == kUnknownSize ? kFree : (size + kBlockBytes - 1) / kBlockBytes;
    }

    [[nodiscard]] long long getTimeoutSeconds() const noexcept {
        return std::chrono::duration_cast<std::chrono::seconds>(options.timeout).count();
    }

    core::JobSystem& jobs;
    Http& client;
    core::Lifetime owner;
    bool waits;
    std::string address;
    Options options;
    std::filesystem::path path;
    core::SerialQueue writes;
    std::size_t slotCount;

    std::mutex mutex;
    std::condition_variable changed;
    Kind kind = Kind::Ranges;
    bool answered = false;
    std::uint64_t size = kUnknownSize;
    std::string tag;
    std::string validator;
    std::optional<core::Failure> failure;
    std::string lastFailure;
    std::chrono::steady_clock::time_point retryAt{};
    std::chrono::milliseconds pause = kFirstPause;
    bool warned = false;
    std::uint64_t frontier = 0;
    std::uint64_t tick = 0;
    std::vector<std::uint64_t> slotBlocks;
    std::vector<std::uint64_t> slotUses;
    std::unordered_map<std::uint64_t, std::size_t> slots;
    std::unordered_map<std::uint64_t, std::shared_ptr<const std::vector<std::uint8_t>>> pending;
    std::unordered_set<std::uint64_t> requested;
    std::vector<std::shared_ptr<Fetch>> fetches;
    std::vector<Waiter> waiters;

    // The answers of one `serve`, which only the frame thread touches.
    std::vector<Answer> answers;

    // Guards the file of the cache, which nobody takes while it holds the mutex above.
    std::mutex fileMutex;
    std::fstream file;
};

RemoteFile::Error::Error(core::Failure reason) : std::runtime_error(reason.message), failure(std::move(reason)) {}

core::Failure RemoteFile::Error::getFailure() const {
    return failure;
}

RemoteFile::RemoteFile(std::shared_ptr<State> value) noexcept : state(std::move(value)) {}

RemoteFile::~RemoteFile() {
    {
        const std::scoped_lock lock(state->mutex);
        state->fail({.code = std::string(core::Failure::kCancelled), .message = std::format("The file \"{}\" closed.", state->address)});
    }

    state->discard();
}

std::shared_ptr<RemoteFile> RemoteFile::make(const RemoteFiles& files, std::string address, const Options& options, std::filesystem::path cache) {
    const RemoteFiles::Setup& setup = files.setup;
    auto state = std::make_shared<State>(setup.jobs, setup.client, setup.owner, setup.waits, std::move(address), options, std::move(cache));
    state->openCache();
    return std::shared_ptr<RemoteFile>(new RemoteFile(std::move(state)));
}

void RemoteFile::start() {
    state->start();
}

void RemoteFile::awaitAnswer() {
    state->awaitAnswer();
}

void RemoteFile::whenReady(std::uint64_t offset, std::function<void(core::Result<void>)> done, core::Lifetime owner) {
    state->addWaiter(offset, std::move(done), std::move(owner));
}

void RemoteFile::serve() {
    state->serve();
}

core::JobSystem& RemoteFile::getJobs() const noexcept {
    return state->jobs;
}

std::uint64_t RemoteFile::getSize() const noexcept {
    const std::scoped_lock lock(state->mutex);
    return state->size;
}

std::size_t RemoteFile::read(std::uint64_t offset, std::span<std::uint8_t> target) {
    if (state->waits && state->jobs.isFrameThread()) {
        throw std::runtime_error(std::format("The file \"{}\" comes from the network, so the frame thread never reads it. Load it with an asynchronous function, such as \"assets.loadAsync\".", state->address));
    }

    return state->read(offset, target);
}

// A request that cannot start fails the file, so the read that follows throws why.
bool RemoteFile::isWaiting(std::uint64_t offset) noexcept {
    try {
        return state->isWaiting(offset);
    } catch (const std::exception& exception) {
        const std::scoped_lock lock(state->mutex);
        state->fail(core::Failure::from(exception));
        return false;
    }
}

RemoteFile::Kind RemoteFile::getKind() const noexcept {
    const std::scoped_lock lock(state->mutex);
    return state->kind;
}

const std::string& RemoteFile::getAddress() const noexcept {
    return state->address;
}

void RemoteFile::setReadAhead(std::uint64_t bytes) {
    RemoteFiles::requireOptions({.cacheBytes = state->options.cacheBytes, .readAheadBytes = bytes, .timeout = state->options.timeout});
    const std::scoped_lock lock(state->mutex);
    state->options.readAheadBytes = bytes;
}

void RemoteFile::close(const std::string& reason) {
    const std::scoped_lock lock(state->mutex);
    state->fail({.code = std::string(core::Failure::kCancelled), .message = reason});
}

} // namespace haylen::net
