#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "core/kernel/ServiceRegistry.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/FrameThread.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/LogClient.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/PluginsClient.hpp"
#include "support/DefinedPlugin.hpp"
#include "support/LogListener.hpp"

namespace haylen::core {

// The checks of a development build refuse a call into a provider of the kernel that breaks the contract, with a sentence that names the service and the function, before the provider runs.
class ContractChecksTest : public ::testing::Test {
  protected:
    // The checks run for the test whatever the build, and a failed check of a function without errors reaches the log, as the kernel of a development build makes it.
    void SetUp() override {
        enabled = ContractChecks::isEnabled();
        ContractChecks::enable(&ContractChecksTest::report);
        FrameThread::set(std::this_thread::get_id());
    }

    void TearDown() override {
        FrameThread::set(std::thread::id());
        if (!enabled) {
            ContractChecks::disable();
        }
    }

    static void report(std::string_view message) {
        Log::error("{}", message);
    }

    [[nodiscard]] HaylenObject findService(std::string_view service) {
        const std::optional<HaylenObject> found = kernel.getServices().find(service);
        if (!found) {
            throw std::logic_error("The kernel provides no such service.");
        }

        return *found;
    }

    // What a write of a record did: the lines that the log printed meanwhile, and the sentence of the refusal that the plugin received, or an empty text when the call passed.
    struct Written {
        std::vector<std::string> lines;
        std::string refusal;
    };

    // Writes a record into the log of the kernel through its table, as a plugin of C does.
    [[nodiscard]] Written writeRecord(const HaylenCoreLogRecord& record) {
        std::mutex mutex;
        std::vector<std::string> lines;
        // clang-format off
        test::LogListener listener([&mutex, &lines](Log::Level, std::string_view line) {
            const std::scoped_lock lock(mutex);
            lines.emplace_back(line);
        });
        // clang-format on

        const HaylenObject log = findService(LogClient::kName);
        ContractGuard::Collector collector;
        const HaylenResult result = static_cast<const HaylenCoreLogTable*>(log.table)->write(log.self, &record, collector.getError());
        listener.stop();
        return {.lines = std::move(lines), .refusal = result == HAYLEN_RESULT_OK ? std::string() : collector.getMessage()};
    }

    [[nodiscard]] static HaylenCoreLogRecord makeRecord(std::string_view message) {
        HaylenCoreLogRecord record{};
        record.header.type = HAYLEN_CORE_LOG_RECORD_TYPE;
        record.level = HAYLEN_CORE_LOG_LEVEL_INFO;
        record.message = {message.data(), message.size()};
        return record;
    }

    [[nodiscard]] static bool holds(const std::vector<std::string>& lines, std::string_view text) {
        for (const std::string& line : lines) {
            if (line.find(text) != std::string::npos) {
                return true;
            }
        }

        return false;
    }

    static constexpr std::string_view kMessage = "A plugin of C wrote this record.";

    bool enabled = false;
    Kernel kernel;
};

TEST_F(ContractChecksTest, RefusesAFunctionOfTheFrameThreadOnAnotherThread) {
    PluginSet set(kernel);
    // clang-format off
    set.add(std::make_unique<test::DefinedPlugin>([](PluginDefinition& definition) {
        definition.setId("test.process");
        definition.setScope(PluginDefinition::Scope::Process);
    }));
    // clang-format on
    kernel.configure(std::move(set));
    const PluginsClient plugins(findService(PluginsClient::kName));
    std::optional<ContractError> refused;
    std::uint32_t count = 1;
    std::mutex mutex;
    std::vector<std::string> lines;
    // clang-format off
    test::LogListener listener([&mutex, &lines](Log::Level, std::string_view line) {
        const std::scoped_lock lock(mutex);
        lines.emplace_back(line);
    });
    // clang-format on

    // clang-format off
    std::thread worker([&plugins, &refused, &count] {
        try {
            static_cast<void>(plugins.describe(0));
        } catch (const ContractError& error) {
            refused = error;
        }
        count = plugins.getCount();
    });
    // clang-format on
    worker.join();
    listener.stop();

    ASSERT_TRUE(refused.has_value());
    EXPECT_EQ(refused->getResult(), HAYLEN_RESULT_WRONG_THREAD);
    EXPECT_STREQ(refused->what(), "The function \"describe\" of the service \"haylen.core.Plugins\" runs on the frame thread, and a plugin called it from another thread.");
    EXPECT_EQ(count, 0U);
    EXPECT_TRUE(holds(lines, "The function \"getCount\" of the service \"haylen.core.Plugins\" runs on the frame thread, and a plugin called it from another thread."));
    EXPECT_EQ(plugins.getCount(), 1U);
}

TEST_F(ContractChecksTest, RefusesAStructOfAnotherType) {
    HaylenCoreLogRecord record = makeRecord(kMessage);
    record.header.type = HAYLEN_CORE_PLUGINS_INFO_TYPE;

    const Written written = writeRecord(record);

    EXPECT_EQ(written.refusal, "The function \"write\" of the service \"haylen.core.Log\" takes the struct \"haylen.core.Log.Record\", and a plugin passed another one.");
    EXPECT_FALSE(holds(written.lines, kMessage));
}

TEST_F(ContractChecksTest, RefusesARequiredStructThatTheServiceDoesNotRead) {
    HaylenStruct required{.type = HAYLEN_CORE_PLUGINS_INFO_TYPE, .flags = HAYLEN_STRUCT_REQUIRED, .next = nullptr};
    HaylenCoreLogRecord record = makeRecord(kMessage);
    record.header.next = &required;

    const Written written = writeRecord(record);

    EXPECT_EQ(written.refusal, "The function \"write\" of the service \"haylen.core.Log\" received a struct of the type 0x7175892b14356917 chained to \"haylen.core.Log.Record\" and marked as required, which the service does not read.");
    EXPECT_FALSE(holds(written.lines, kMessage));
}

TEST_F(ContractChecksTest, PassesAChainedStructThatTheServiceMayIgnore) {
    HaylenStruct optional{.type = HAYLEN_CORE_PLUGINS_INFO_TYPE, .flags = 0, .next = nullptr};
    HaylenCoreLogRecord record = makeRecord(kMessage);
    record.header.next = &optional;

    const Written written = writeRecord(record);

    EXPECT_EQ(written.refusal, "");
    EXPECT_TRUE(holds(written.lines, kMessage));
}

} // namespace haylen::core
