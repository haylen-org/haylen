#include <gtest/gtest.h>

#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

#include "gpu/FrameCapture.hpp"
#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu {

class FrameCaptureTest : public testing::Test {
  protected:
    static constexpr std::string_view kMissing = "No capture tool is loaded into the app.";

    // A tool whose first start fails, as a tool does that captures no device of the app.
    class Tool final : public FrameCapture::Tool {
      public:
        [[nodiscard]] Device::CaptureTool getKind() const noexcept override {
            return Device::CaptureTool::RenderDoc;
        }

        void start(const std::filesystem::path& path) override {
            ++starts;
            if (starts == 1) {
                throw std::runtime_error("The tool did not start the capture.");
            }

            document = path;
            document += ".rdc";
        }

        [[nodiscard]] std::filesystem::path finish() override {
            return document;
        }

      private:
        int starts = 0;
        std::filesystem::path document;
    };
};

// Every device answers captures the same way without a tool: the support names what is missing, a capture refuses with that sentence, and an end without a beginning breaks the rules.
TEST_F(FrameCaptureTest, RefusesWithTheSentenceOfWhatIsMissingWithoutATool) {
    FrameRules rules;
    FrameCapture capture(nullptr, kMissing);
    const Device::CaptureSupport support = capture.getSupport();
    EXPECT_EQ(support.tool, Device::CaptureTool::None);
    EXPECT_EQ(support.missing, kMissing);

    try {
        capture.begin(rules, "captures/frame");
        FAIL() << "A capture began without a tool.";
    } catch (const std::logic_error& error) {
        EXPECT_EQ(error.what(), std::string(kMissing));
    }

    try {
        static_cast<void>(capture.end(rules));
        FAIL() << "A capture ended that never began.";
    } catch (const ContractError& error) {
        EXPECT_EQ(error.getRule(), ContractError::Rule::Capture);
    }
}

// A tool that fails to start leaves the rules without a capture, so the app captures again once the tool starts.
TEST_F(FrameCaptureTest, CapturesAgainAfterTheToolFailedToStart) {
    FrameRules rules;
    FrameCapture capture(std::make_unique<Tool>(), kMissing);
    EXPECT_EQ(capture.getSupport().tool, Device::CaptureTool::RenderDoc);
    EXPECT_TRUE(capture.getSupport().missing.empty());

    EXPECT_THROW(capture.begin(rules, "captures/frame"), std::runtime_error);
    capture.begin(rules, "captures/frame");
    EXPECT_EQ(capture.end(rules), std::filesystem::path("captures/frame.rdc"));
}

} // namespace haylen::gpu
