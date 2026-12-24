#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/LogClient.hpp"
#include "haylen/core/LogProvider.hpp"
#include "haylen/core/MemoryClient.hpp"
#include "haylen/core/MemoryProvider.hpp"
#include "haylen/math/Quat.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::core {

class ContractLayerTest : public ::testing::Test {
  protected:
    // A provider of the memory service that knows one category and fails on the others the way a plugin fails.
    class Memory final : public MemoryProvider {
      public:
        static constexpr HaylenName kKnown = 7;
        static constexpr HaylenName kBroken = 8;

        void track(HaylenName category, std::int64_t bytes) noexcept override {
            if (category == kKnown) {
                usage.bytes += bytes;
                usage.peak = std::max(usage.peak, usage.bytes);
            }
        }

        [[nodiscard]] MemoryClient::Usage getUsage(HaylenName category) override {
            if (category == kBroken) {
                throw std::runtime_error("The category broke.");
            }
            if (category != kKnown) {
                throw ContractError(HAYLEN_RESULT_NOT_FOUND, "No plugin tracks the category.", "memory.unknownCategory");
            }
            return usage;
        }

        void listUsages(HaylenSink usages) noexcept override {
            const HaylenCoreMemoryCategory item = MemoryClient::Category::toC(MemoryClient::Category{.name = kKnown, .bytes = usage.bytes, .peak = usage.peak, .next = nullptr});
            usages.write(usages.user, &item);
        }

      private:
        MemoryClient::Usage usage;
    };

    class Log final : public LogProvider {
      public:
        void write(const LogClient::Record& record) noexcept override {
            level = record.level;
            message = std::string(record.message);
        }

        // The log of the test keeps no sinks, so it releases each one at once.
        void addSink(HaylenCallback sink, const LogClient::SinkOptions&) override {
            const ContractCallback released(sink);
        }

        LogClient::Level level = LogClient::Level::Debug;
        std::string message;
    };

    static void trackNothing(void*, HaylenName, std::int64_t) noexcept {}

    static HaylenResult denyWithoutReason(void*, HaylenName, HaylenCoreMemoryUsage*, HaylenError*) noexcept {
        return HAYLEN_RESULT_DENIED;
    }
};

TEST_F(ContractLayerTest, CallsTheProviderThroughItsTableAndAllocatesNothingWhenNothingFails) {
    Memory memory;
    const MemoryClient client(memory.getObject());
    ASSERT_TRUE(client.isPresent());

    const test::AllocationTracker tracker;
    client.track(Memory::kKnown, 300);
    client.track(Memory::kKnown, -100);
    const MemoryClient::Usage usage = client.getUsage(Memory::kKnown);

    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(usage.bytes, 200);
    EXPECT_EQ(usage.peak, 300);
}

TEST_F(ContractLayerTest, CarriesTheTextsOfAStructAcrossTheBoundary) {
    Log log;
    const LogClient client(log.getObject());
    client.write({.level = LogClient::Level::Warning, .message = "The disk is almost full."});
    EXPECT_EQ(log.level, LogClient::Level::Warning);
    EXPECT_EQ(log.message, "The disk is almost full.");
}

TEST_F(ContractLayerTest, AFailureOfTheProviderReachesTheCallerWithItsResultReasonAndCode) {
    Memory memory;
    const MemoryClient client(memory.getObject());
    try {
        static_cast<void>(client.getUsage(Memory::kKnown + 100));
        FAIL() << "The call did not fail.";
    } catch (const ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_NOT_FOUND);
        EXPECT_STREQ(error.what(), "No plugin tracks the category.");
        EXPECT_EQ(error.getCode(), "memory.unknownCategory");
    }
}

TEST_F(ContractLayerTest, AnExceptionOfTheProviderBecomesAFailedCallWithItsSentence) {
    Memory memory;
    const MemoryClient client(memory.getObject());
    try {
        static_cast<void>(client.getUsage(Memory::kBroken));
        FAIL() << "The call did not fail.";
    } catch (const ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_FAILED);
        EXPECT_STREQ(error.what(), "The category broke.");
        EXPECT_EQ(error.getCode(), "");
    }
}

// A provider written in another language may fail without writing a reason, and the caller still learns which call failed and how.
TEST_F(ContractLayerTest, AFailureWithoutAReasonNamesTheCallAndItsResult) {
    const HaylenCoreMemoryTable table{.track = &ContractLayerTest::trackNothing, .getUsage = &ContractLayerTest::denyWithoutReason, .listUsages = nullptr};
    const MemoryClient client(HaylenObject{&table, nullptr});
    try {
        static_cast<void>(client.getUsage(Memory::kKnown));
        FAIL() << "The call did not fail.";
    } catch (const ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_DENIED);
        EXPECT_STREQ(error.what(), "The call \"getUsage\" of the service \"haylen.core.Memory\" failed with \"denied\" and gave no reason.");
    }
}

// The zeros of a struct that a plugin of C left unfilled are no rotation, so the body of such a struct stands without a turn.
TEST_F(ContractLayerTest, ARotationOfOnlyZerosTurnsNothing) {
    EXPECT_EQ(ContractValues::fromC(HaylenQuat{}), math::Quat{});
    EXPECT_EQ(ContractValues::fromC(HaylenQuat{0.0F, 1.0F, 0.0F, 0.0F}).y, 1.0F);
}

} // namespace haylen::core
