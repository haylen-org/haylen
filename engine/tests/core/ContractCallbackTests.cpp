#include <gtest/gtest.h>

#include <string>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/LogClient.hpp"

namespace haylen::core {

class ContractCallbackTest : public ::testing::Test {
  protected:
    // Invokes the callback as a plugin of C does, and returns the sentence of its failure, or an empty text.
    [[nodiscard]] static std::string invoke(const HaylenCallback& callback, const HaylenStruct* arguments, HaylenResult expected) {
        ContractGuard::Collector collector;
        EXPECT_EQ(callback.invoke(callback.user, arguments, collector.getError()), expected);
        return collector.getMessage();
    }

    static constexpr const char* kRefusal = "A callback or a sink of the plugin contract takes the struct \"haylen.core.Log.Record\" and received another one. Report it to the author of the plugin that passed it.";
};

TEST_F(ContractCallbackTest, RefusesAStructOfAnotherTypeBeforeItReadsIt) {
    std::string heard;
    const HaylenCallback callback = ContractCallback::make<LogClient::Record>([&heard](const LogClient::Record& record) { heard = record.message; });
    const ContractCallback held(callback);

    // The other struct is a header alone, so a read of its fields would leave its memory.
    const HaylenStruct other{.type = HAYLEN_CORE_PLUGINS_INFO_TYPE, .flags = 0, .next = nullptr};
    EXPECT_EQ(invoke(callback, &other, HAYLEN_RESULT_INVALID), kRefusal);
    EXPECT_EQ(invoke(callback, nullptr, HAYLEN_RESULT_INVALID), kRefusal);
    EXPECT_EQ(heard, "");

    const HaylenCoreLogRecord record = LogClient::Record::toC({.message = "A record."});
    EXPECT_EQ(invoke(callback, &record.header, HAYLEN_RESULT_OK), "");
    EXPECT_EQ(heard, "A record.");
}

} // namespace haylen::core
