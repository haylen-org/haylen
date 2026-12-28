#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <thread>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/FrameThread.hpp"
#include "haylen/test/CanvasClient.hpp"
#include "haylen/test/CanvasProvider.hpp"
#include "haylen/test/CommissionsClient.hpp"
#include "haylen/test/CommissionsProvider.hpp"
#include "haylen/test/PainterClient.hpp"
#include "haylen/test/PainterProvider.hpp"

namespace haylen::core {

// The calls of `haylen.test.Commissions` of the description of the tests hand over a canvas, a callback and a callback inside a struct, which belong to nobody else once the call ends, whoever refused it.
class ContractArgumentsTest : public ::testing::Test {
  protected:
    class Painter final : public test::PainterProvider {
      public:
        [[nodiscard]] std::uint32_t paint(std::uint32_t strokes) override {
            return strokes;
        }
    };

    class Canvas final : public test::CanvasProvider {
      public:
        void release() noexcept override {
            ++released;
        }

        int released = 0;
    };

    // A provider that keeps what a call hands over.
    class Commissions final : public test::CommissionsProvider {
      public:
        void commission(test::PainterClient, test::CanvasClient, const test::CommissionsClient::Order&, HaylenCallback) override {
            ++taken;
        }

        int taken = 0;
    };

    // A call named by what refuses it, or by nothing where it reaches the provider, which then holds what the call handed over.
    struct Case {
        std::string name;
        HaylenObject service;
        HaylenObject painter;
        const HaylenStruct* chained;
        bool offTheFrameThread;
        HaylenResult result;
    };

    // The check of the thread runs for the test whatever the build.
    void SetUp() override {
        reporter = ContractChecks::setReporter(nullptr);
        checkedThread = ContractChecks::setThreadCheck(true);
        FrameThread::set(std::this_thread::get_id());
    }

    void TearDown() override {
        FrameThread::set(std::thread::id());
        ContractChecks::setThreadCheck(checkedThread);
        ContractChecks::setReporter(reporter);
    }

    [[nodiscard]] static HaylenCallback countReleases(int& count) noexcept {
        return {.invoke = &ContractArgumentsTest::ignore, .user = &count, .release = &ContractArgumentsTest::count};
    }

    static HaylenResult ignore(void*, const HaylenStruct*, HaylenError*) noexcept {
        return HAYLEN_RESULT_OK;
    }

    static void count(void* user) noexcept {
        ++*static_cast<int*>(user);
    }

    ContractChecks::Reporter reporter = nullptr;
    bool checkedThread = false;
};

TEST_F(ContractArgumentsTest, ARefusedCallReleasesWhatItHandsOverOnce) {
    Painter painter;
    Commissions commissions;
    const HaylenStruct required{.type = 1, .flags = HAYLEN_STRUCT_REQUIRED, .next = nullptr};
    // clang-format off
    const std::vector<Case> cases{
        {.name = "no provider", .service = {}, .painter = painter.getObject(), .chained = nullptr, .offTheFrameThread = false, .result = HAYLEN_RESULT_UNSUPPORTED},
        {.name = "no object", .service = commissions.getObject(), .painter = {}, .chained = nullptr, .offTheFrameThread = false, .result = HAYLEN_RESULT_INVALID},
        {.name = "a required struct that the provider does not know", .service = commissions.getObject(), .painter = painter.getObject(), .chained = &required, .offTheFrameThread = false, .result = HAYLEN_RESULT_UNSUPPORTED},
        {.name = "another thread", .service = commissions.getObject(), .painter = painter.getObject(), .chained = nullptr, .offTheFrameThread = true, .result = HAYLEN_RESULT_WRONG_THREAD},
        {.name = "nothing", .service = commissions.getObject(), .painter = painter.getObject(), .chained = nullptr, .offTheFrameThread = false, .result = HAYLEN_RESULT_OK},
    };
    // clang-format on

    for (const Case& tried : cases) {
        SCOPED_TRACE(tried.name);
        Canvas canvas;
        int progressed = 0;
        int finished = 0;
        HaylenResult result = HAYLEN_RESULT_OK;
        // clang-format off
        const auto call = [&] {
            try {
                const test::CommissionsClient::Order order{.strokes = 3, .progressed = countReleases(progressed), .next = tried.chained};
                test::CommissionsClient(tried.service).commission(test::PainterClient(tried.painter), canvas.getClient(), order, countReleases(finished));
            } catch (const ContractError& error) {
                result = error.getResult();
            }
        };
        // clang-format on
        if (tried.offTheFrameThread) {
            std::thread(call).join();
        } else {
            call();
        }

        const int releases = tried.result == HAYLEN_RESULT_OK ? 0 : 1;
        EXPECT_EQ(result, tried.result);
        EXPECT_EQ(canvas.released, releases);
        EXPECT_EQ(progressed, releases);
        EXPECT_EQ(finished, releases);
    }

    EXPECT_EQ(commissions.taken, 1);
}

} // namespace haylen::core
