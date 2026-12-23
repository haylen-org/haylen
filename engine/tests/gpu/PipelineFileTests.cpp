#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <optional>
#include <string>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/gpu/PipelineFile.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::gpu {

class PipelineFileTest : public ::testing::Test {
  protected:
    using Bytes = std::vector<std::byte>;

    [[nodiscard]] PipelineFile open() const {
        return PipelineFile(location, driver);
    }

    void write(PipelineFile& file, const Bytes& bytes) {
        file.write(queue, [bytes] { return bytes; });
        EXPECT_FALSE(queue.drain());
    }

    // The files in the folder of the pipelines, in the order of their names.
    [[nodiscard]] std::vector<std::string> list() const {
        std::vector<std::string> names;
        for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(location.folder)) {
            names.push_back(entry.path().filename().string());
        }

        std::ranges::sort(names);
        return names;
    }

    // Changes one byte of a file in place.
    void damage(const std::string& name) const {
        std::fstream stream(location.folder / name, std::ios::binary | std::ios::in | std::ios::out);
        stream.seekp(1);
        stream.put('!');
        stream.close();
        ASSERT_TRUE(stream);
    }

    test::TemporaryDirectory folder;
    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    core::SerialQueue queue{jobs, core::JobSystem::Pool::Io};
    PipelineFile::Location location{.folder = folder.getPath() / "pipelines", .build = "1.0 7"};
    PipelineFile::Driver driver{.api = Api::Vulkan, .adapter = "Adapter", .version = "12.1"};
    Bytes pipelines{std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}};
};

// The pipelines of a driver mean nothing to another one, and those of an app that was updated hold programs that it may no longer have.
TEST_F(PipelineFileTest, ReadsNothingOfAnotherDriverOrBuild) {
    PipelineFile file = open();
    write(file, pipelines);

    const PipelineFile::Driver first = driver;
    driver.adapter = "Another adapter";
    EXPECT_TRUE(open().read().empty());
    driver = first;
    driver.version = "12.2";
    EXPECT_TRUE(open().read().empty());
    driver = first;
    driver.api = Api::OpenGlEs;
    EXPECT_TRUE(open().read().empty());
    driver = first;
    location.build = "1.1 8";
    EXPECT_TRUE(open().read().empty());
    location.build = "1.0 7";
    EXPECT_TRUE(PipelineFile(location, driver, PipelineFile::Content::Code).read().empty());
    EXPECT_EQ(open().read(), pipelines);
}

// A run that ended in the middle of a write and storage that lost a byte leave a file that reads as none and that the next write replaces.
TEST_F(PipelineFileTest, ReadsNothingOfADamagedFile) {
    const std::vector<std::function<void()>> damages{
        // clang-format off
        [this] { damage("vulkan.pipelines"); },
        [this] { damage("vulkan.pipelines.record"); },
        [this] { std::filesystem::remove(location.folder / "vulkan.pipelines.record"); },
        [this] { std::filesystem::resize_file(location.folder / "vulkan.pipelines", 2); },
        [this] { std::filesystem::resize_file(location.folder / "vulkan.pipelines.record", 0); },
        // clang-format on
    };

    for (std::size_t index = 0; index < damages.size(); ++index) {
        PipelineFile file = open();
        write(file, pipelines);
        ASSERT_EQ(open().read(), pipelines) << index;
        damages[index]();
        EXPECT_TRUE(open().read().empty()) << index;
    }
}

TEST_F(PipelineFileTest, KeepsNothingWithoutALocationOrPastTheLimit) {
    PipelineFile without(std::nullopt, driver);
    EXPECT_FALSE(without.isEnabled());
    write(without, pipelines);
    EXPECT_TRUE(without.read().empty());
    EXPECT_FALSE(std::filesystem::exists(location.folder));

    PipelineFile file = open();
    write(file, pipelines);
    file.write(queue, [] { return Bytes(PipelineFile::kMaxSize + 1); });
    EXPECT_FALSE(queue.drain());
    EXPECT_TRUE(open().read().empty());
    EXPECT_TRUE(list().empty());
}

// A device closes its file before it goes away, so the close returns only once the write that runs ended.
TEST_F(PipelineFileTest, FinishesTheWriteThatRunsAsItCloses) {
    std::promise<void> started;
    std::promise<void> release;
    PipelineFile file = open();
    // clang-format off
    file.write(queue, [&] {
        started.set_value();
        release.get_future().wait();
        return pipelines;
    });
    // clang-format on
    EXPECT_EQ(started.get_future().wait_for(std::chrono::seconds(30)), std::future_status::ready);
    std::future<void> closed = std::async(std::launch::async, [&file] { file.close(); });
    release.set_value();
    closed.get();
    EXPECT_EQ(open().read(), pipelines);
    EXPECT_FALSE(queue.drain());
}

// A write that still waits in the queue as the device goes away never asks it for its pipelines.
TEST_F(PipelineFileTest, StartsNoWriteOnceItClosed) {
    std::promise<void> release;
    bool reached = false;
    PipelineFile file = open();
    queue.post([&release] { release.get_future().wait(); });
    // clang-format off
    file.write(queue, [&] {
        reached = true;
        return pipelines;
    });
    // clang-format on
    file.close();
    release.set_value();
    EXPECT_FALSE(queue.drain());
    EXPECT_FALSE(reached);
    EXPECT_FALSE(std::filesystem::exists(location.folder));
}

} // namespace haylen::gpu
