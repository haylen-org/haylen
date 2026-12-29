#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <future>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "haylen/core/Failure.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/net/Http.hpp"
#include "haylen/net/RemoteFile.hpp"
#include "haylen/net/RemoteFiles.hpp"
#include "support/ContentServer.hpp"
#include "support/LoopbackPeer.hpp"
#include "support/LoopbackServer.hpp"
#include "support/OffFrame.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"

namespace haylen::net {

// Reads files of a local server through the caches of `RemoteFiles`, whose requests run on the thread of the test as on a frame thread, while the opens and reads run on a thread of their own as on the I/O pool.
class RemoteFileTest : public ::testing::Test {
  protected:
    static constexpr std::size_t kFileSize = std::size_t{1024} * 1024 + 300;
    static constexpr RemoteFile::Options kSmallCache{.cacheBytes = std::uint64_t{320} * 1024, .readAheadBytes = std::uint64_t{64} * 1024, .timeout = std::chrono::seconds(5)};
    static constexpr RemoteFile::Options kLargeCache{.cacheBytes = std::uint64_t{4} << 20, .readAheadBytes = std::uint64_t{64} * 1024, .timeout = std::chrono::seconds(5)};

    RemoteFileTest() {
        const std::vector<std::uint8_t> bytes = test::TestFiles::randomBytes(kFileSize, 11);
        file.assign(bytes.begin(), bytes.end());
        served.write("files/song.bin", file);
    }

    // Runs the work on a thread of its own while this thread runs the requests, and throws what the work threw.
    [[nodiscard]] std::shared_ptr<RemoteFile> open(const RemoteFile::Options& options) {
        return test::OffFrame::run(jobs, [this, options] { return files->open(url(), options); });
    }

    [[nodiscard]] std::string readAll(const std::shared_ptr<RemoteFile>& remote, std::size_t step) {
        // clang-format off
        return test::OffFrame::run(jobs, [remote, step] {
            std::string text;
            std::vector<std::uint8_t> piece(step);
            for (std::uint64_t offset = 0;;) {
                const std::size_t count = remote->read(offset, piece);
                text.append(reinterpret_cast<const char*>(piece.data()), count);
                offset += count;
                if (count < piece.size()) {
                    return text;
                }
            }
        });
        // clang-format on
    }

    [[nodiscard]] std::string readAt(const std::shared_ptr<RemoteFile>& remote, std::uint64_t offset, std::size_t size) {
        // clang-format off
        return test::OffFrame::run(jobs, [remote, offset, size] {
            std::vector<std::uint8_t> piece(size);
            const std::size_t count = remote->read(offset, piece);
            return std::string(reinterpret_cast<const char*>(piece.data()), count);
        });
        // clang-format on
    }

    // The bytes that the caches take on the disk of the app.
    [[nodiscard]] std::uintmax_t getCacheBytes() const {
        std::uintmax_t total = 0;
        for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(caches.getPath())) {
            total += entry.file_size();
        }

        return total;
    }

    bool pumpUntil(const std::function<bool()>& condition) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (!condition()) {
            if (std::chrono::steady_clock::now() > deadline) {
                return false;
            }

            jobs.poll(std::chrono::milliseconds(5));
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        return true;
    }

    [[nodiscard]] std::string url() const {
        return server.getUrl() + "files/song.bin";
    }

    test::TemporaryDirectory served;
    test::TemporaryDirectory caches;
    std::string file;
    test::ContentServer server{served.getPath()};
    std::vector<std::string> errors;
    core::JobSystem jobs{[this](const std::string& error) { errors.push_back(error); }};
    Http client{jobs};
    core::LifetimeSource owner;
    std::shared_ptr<RemoteFiles> files = std::make_shared<RemoteFiles>(RemoteFiles::Setup{.jobs = jobs, .client = client, .owner = owner.getLifetime(), .folder = caches.getPath(), .refusal = {}});

    // The files of a platform whose reads cannot wait, such as a page, whose callbacks the test answers by pumping.
    std::shared_ptr<RemoteFiles> pageFiles = std::make_shared<RemoteFiles>(RemoteFiles::Setup{.jobs = jobs, .client = client, .owner = owner.getLifetime(), .folder = caches.getPath(), .refusal = {}, .waits = false});
};

TEST_F(RemoteFileTest, ReadsAFileOfRangesWholeWithinItsCache) {
    const std::shared_ptr<RemoteFile> remote = open(kSmallCache);
    EXPECT_EQ(remote->getKind(), RemoteFile::Kind::Ranges);
    EXPECT_EQ(remote->getSize(), kFileSize);

    EXPECT_EQ(readAll(remote, 10000), file);
    EXPECT_LE(getCacheBytes(), kSmallCache.cacheBytes);
    for (const test::ContentServer::Exchange& exchange : server.getExchanges()) {
        EXPECT_EQ(exchange.status, 206);
        EXPECT_LE(exchange.bytes, kSmallCache.readAheadBytes);
    }
}

// The cache keeps what a reader read last, so a read there asks the server for nothing, and the start of the file, which the cache let go, comes again.
TEST_F(RemoteFileTest, AsksTheServerOnlyForWhatLeftTheCache) {
    const std::shared_ptr<RemoteFile> remote = open(kSmallCache);
    ASSERT_EQ(readAll(remote, 10000), file);
    server.clearExchanges();

    EXPECT_EQ(readAt(remote, kFileSize - 1000, 1000), file.substr(kFileSize - 1000));
    EXPECT_TRUE(server.getExchanges().empty());

    EXPECT_EQ(readAt(remote, 10, 1000), file.substr(10, 1000));
    const std::vector<test::ContentServer::Exchange> exchanges = server.getExchanges();
    ASSERT_FALSE(exchanges.empty());
    EXPECT_EQ(exchanges.front().first, 0U);
}

// Several decoders of one file push the blocks of each other out of a small cache, also while the disk still reads them, and each one gets its own bytes.
TEST_F(RemoteFileTest, GivesEveryReaderItsBytesThroughACacheThatTheyShare) {
    static constexpr std::size_t kReaders = 8;
    static constexpr std::size_t kStep = 10000;
    const std::shared_ptr<RemoteFile> remote = open(kSmallCache);
    // clang-format off
    const std::vector<std::size_t> wrong = test::OffFrame::run(jobs, [this, remote] {
        std::vector<std::future<std::size_t>> readers;
        for (std::size_t reader = 0; reader < kReaders; ++reader) {
            readers.push_back(std::async(std::launch::async, [this, remote, reader] {
                std::vector<std::uint8_t> piece(kStep);
                std::size_t mistakes = 0;
                for (std::size_t done = 0; done < kFileSize; done += kStep) {
                    const std::size_t offset = (done + reader * kFileSize / kReaders) % kFileSize;
                    const std::size_t count = remote->read(offset, piece);
                    const std::string_view read(reinterpret_cast<const char*>(piece.data()), count);
                    mistakes += read == std::string_view(file).substr(offset, kStep) ? 0U : 1U;
                }

                return mistakes;
            }));
        }

        std::vector<std::size_t> mistakes;
        for (std::future<std::size_t>& reader : readers) {
            mistakes.push_back(reader.get());
        }

        return mistakes;
    });
    // clang-format on
    EXPECT_EQ(wrong, std::vector<std::size_t>(kReaders, 0));
}

TEST_F(RemoteFileTest, ReadsTheWholeFileOfAServerThatRefusesRanges) {
    server.setIgnoresRanges(true);
    const std::shared_ptr<RemoteFile> remote = open(kLargeCache);
    EXPECT_EQ(remote->getKind(), RemoteFile::Kind::Whole);

    EXPECT_EQ(readAt(remote, 500000, 1000), file.substr(500000, 1000));
    EXPECT_EQ(readAll(remote, 4096), file);

    // The file keeps the size that the server gave once the answer ended, so its last block, which is shorter than the others, reads again.
    EXPECT_EQ(remote->getSize(), kFileSize);
    EXPECT_EQ(readAll(remote, 4096), file);
    EXPECT_EQ(server.getExchanges().size(), 1U);
}

TEST_F(RemoteFileTest, RefusesAWholeFileLargerThanItsCache) {
    server.setIgnoresRanges(true);
    try {
        static_cast<void>(open(kSmallCache));
        FAIL() << "A whole file larger than the cache opened.";
    } catch (const std::runtime_error& error) {
        EXPECT_NE(std::string(error.what()).find("does not fit the cache"), std::string::npos) << error.what();
    }
}

// A live source tells its size only once it ended.
TEST_F(RemoteFileTest, ReadsALiveSourceForwardToItsEnd) {
    server.setLive(true);
    const std::shared_ptr<RemoteFile> remote = open(kLargeCache);
    EXPECT_EQ(remote->getKind(), RemoteFile::Kind::Live);
    EXPECT_EQ(remote->getSize(), std::numeric_limits<std::uint64_t>::max());

    EXPECT_EQ(readAll(remote, 7000), file);
    EXPECT_EQ(remote->getSize(), kFileSize);
}

TEST_F(RemoteFileTest, ThrowsTheStatusOfAServerThatRefusesTheFile) {
    server.setStatus("files/song.bin", 404);
    try {
        static_cast<void>(open(kSmallCache));
        FAIL() << "A file that the server refused opened.";
    } catch (const std::runtime_error& error) {
        EXPECT_NE(std::string(error.what()).find("status 404"), std::string::npos) << error.what();
    }
}

// A decoder asks first whether its bytes are there, which starts bringing them, so it never waits for the network.
TEST_F(RemoteFileTest, TellsAReaderToWaitUntilItsBytesArrived) {
    const std::shared_ptr<RemoteFile> remote = open(kSmallCache);
    constexpr std::uint64_t later = 800 * 1024;
    EXPECT_TRUE(remote->isWaiting(later));
    EXPECT_TRUE(pumpUntil([&remote] { return !remote->isWaiting(later); }));
    EXPECT_FALSE(remote->isWaiting(kFileSize));
}

TEST_F(RemoteFileTest, RefusesAReadOnTheFrameThread) {
    const std::shared_ptr<RemoteFile> remote = open(kSmallCache);
    std::vector<std::uint8_t> piece(10);
    EXPECT_THROW(static_cast<void>(remote->read(0, piece)), std::runtime_error);
    EXPECT_THROW(static_cast<void>(files->open(url(), kSmallCache)), std::runtime_error);
}

// Where reads cannot wait, a read of bytes that have not arrived throws at once, and the work runs again once they arrived.
TEST_F(RemoteFileTest, ReadsWithoutWaitingWhereThePlatformCannotWait) {
    server.setDelay(100);
    const std::shared_ptr<RemoteFile> remote = pageFiles->start(url(), kLargeCache);
    std::vector<std::uint8_t> piece(10);
    EXPECT_THROW(static_cast<void>(remote->read(700000, piece)), io::PackageReader::Waiting);

    // The first answer tells the size and the version that every other answer is checked against, so the read asks for its own bytes only after it.
    ASSERT_TRUE(pumpUntil([&remote] { return !remote->isWaiting(0); }));
    EXPECT_EQ(server.getExchanges().size(), 1U);
    server.setDelay(0);

    std::optional<core::Result<std::string>> result;
    // clang-format off
    RemoteFile::run<std::string>(remote, [remote] {
        std::string text;
        std::vector<std::uint8_t> block(30000);
        for (std::uint64_t offset = 0;;) {
            const std::size_t count = remote->read(offset, block);
            text.append(reinterpret_cast<const char*>(block.data()), count);
            offset += count;
            if (count < block.size()) {
                return text;
            }
        }
    }, [&result](core::Result<std::string> value) {
        result = std::move(value);
    }, owner.getLifetime());
    // clang-format on

    // clang-format off
    ASSERT_TRUE(pumpUntil([this, &result] {
        pageFiles->update();
        return result.has_value();
    }));
    // clang-format on
    ASSERT_TRUE(result->isOk()) << result->getFailure().message;
    EXPECT_EQ(result->getValue(), file);
    EXPECT_TRUE(errors.empty());
}

// An open that cannot wait starts the file and returns it once its server answered, so the caller opens it again in a later frame.
TEST_F(RemoteFileTest, OpensOnceTheServerAnsweredWhereThePlatformCannotWait) {
    server.setDelay(100);
    EXPECT_THROW(static_cast<void>(pageFiles->open(url(), kSmallCache)), io::PackageReader::Waiting);

    std::shared_ptr<RemoteFile> remote;
    // clang-format off
    ASSERT_TRUE(pumpUntil([this, &remote] {
        try {
            remote = pageFiles->open(url(), kSmallCache);
        } catch (const io::PackageReader::Waiting&) {
            return false;
        }

        return true;
    }));
    // clang-format on
    EXPECT_EQ(remote->getSize(), kFileSize);

    // The opens that came before the answer shared one request.
    EXPECT_LE(server.getExchanges().size(), 1U);
}

// An asynchronous load opens the file again in every frame, so the opens share the timeout of the first one.
TEST_F(RemoteFileTest, FailsAnOpenWhoseServerNeverAnswersWhereThePlatformCannotWait) {
    // clang-format off
    test::LoopbackServer silent([](test::LoopbackPeer& peer) {
        while (peer.read()) {}
    });
    // clang-format on
    RemoteFile::Options options = kSmallCache;
    options.timeout = std::chrono::seconds(1);
    core::Failure failure;
    // clang-format off
    ASSERT_TRUE(pumpUntil([this, &silent, &options, &failure] {
        try {
            static_cast<void>(pageFiles->open(silent.getUrl("http", "/song.bin"), options));
        } catch (const io::PackageReader::Waiting&) {
            pageFiles->update();
            return false;
        } catch (const RemoteFile::Error& error) {
            failure = error.getFailure();
        }

        return true;
    }));
    // clang-format on
    EXPECT_EQ(failure.code, RemoteFile::kTimeout);
    EXPECT_NE(failure.message.find("did not answer within 1 seconds"), std::string::npos) << failure.message;
}

// The thread that waits for the server hears the same code as the frames that ask again.
TEST_F(RemoteFileTest, FailsAnOpenWhoseServerNeverAnswersWhereReadsWait) {
    // clang-format off
    test::LoopbackServer silent([](test::LoopbackPeer& peer) {
        while (peer.read()) {}
    });
    // clang-format on
    RemoteFile::Options options = kSmallCache;
    options.timeout = std::chrono::seconds(1);
    try {
        test::OffFrame::run(jobs, [this, &silent, &options] { return files->open(silent.getUrl("http", "/song.bin"), options); });
        FAIL() << "A file whose server never answered opened.";
    } catch (const RemoteFile::Error& error) {
        EXPECT_EQ(error.getFailure().code, RemoteFile::kTimeout);
    }
}

// Many servers mark the validator of a file that they compress as weak, and answer the whole file to a range that names it.
TEST_F(RemoteFileTest, ReadsTheRangesOfAServerWithWeakValidators) {
    server.setWeakValidators(true);
    const std::shared_ptr<RemoteFile> remote = open(kSmallCache);
    EXPECT_EQ(readAt(remote, 700000, 5000), file.substr(700000, 5000));
}

// A range that names no weak validator comes with the tag of the bytes it holds, so two versions of one size never mix.
TEST_F(RemoteFileTest, FailsAReadOfAFileThatChangedWithoutChangingItsSize) {
    server.setWeakValidators(true);
    const std::shared_ptr<RemoteFile> remote = open(kSmallCache);
    const std::vector<std::uint8_t> bytes = test::TestFiles::randomBytes(kFileSize, 12);
    served.write("files/song.bin", std::string(bytes.begin(), bytes.end()));
    server.touch("files/song.bin");
    EXPECT_THROW(static_cast<void>(readAt(remote, 700000, 5000)), std::runtime_error);
}

TEST_F(RemoteFileTest, AsksAgainForARangeThatEndedEarly) {
    const std::shared_ptr<RemoteFile> remote = open(kSmallCache);
    server.dropAfter(1000, 1);
    EXPECT_EQ(readAt(remote, 700000, 5000), file.substr(700000, 5000));
}

// The timeout counts from the last bytes that arrived, so a large read over a slow connection goes on for as long as it moves.
TEST_F(RemoteFileTest, ReadsForLongerThanTheTimeoutWhileBytesArrive) {
    RemoteFile::Options options = kSmallCache;
    options.timeout = std::chrono::seconds(1);
    const std::shared_ptr<RemoteFile> remote = open(options);
    server.setDelay(150);
    EXPECT_EQ(readAt(remote, 0, kFileSize), file);
}

TEST_F(RemoteFileTest, FailsTheReadsOfFilesThatClosed) {
    const std::shared_ptr<RemoteFile> remote = open(kSmallCache);
    server.setStalls(true);
    files->close("The files closed for the test.");
    EXPECT_THROW(static_cast<void>(readAt(remote, 700000, 5000)), std::runtime_error);
    EXPECT_THROW(static_cast<void>(open(kSmallCache)), std::runtime_error);
}

TEST_F(RemoteFileTest, RefusesOptionsOutOfTheirBounds) {
    EXPECT_THROW(RemoteFiles::requireOptions({.cacheBytes = std::uint64_t{1} << 20, .readAheadBytes = 1000, .timeout = std::chrono::seconds(5)}), std::invalid_argument);
    EXPECT_THROW(RemoteFiles::requireOptions({.cacheBytes = std::uint64_t{1} << 20, .readAheadBytes = std::uint64_t{1} << 20, .timeout = std::chrono::seconds(5)}), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(test::OffFrame::run(jobs, [this] { return files->open("ftp://example.com/song.ogg", kSmallCache); })), std::invalid_argument);
}

} // namespace haylen::net
