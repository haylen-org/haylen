#pragma once

#include <functional>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/platform/ClipboardProvider.hpp"
#include "haylen/platform/SystemAnswer.hpp"

namespace haylen::platform {

// Provides `haylen.platform.Clipboard` for a platform of the engine from the functions that write, read and ask for the text of its clipboard.
class ClipboardService final : public ClipboardProvider {
  public:
    struct Functions {
        std::function<void(std::string_view text, std::function<void(SystemAnswer answer)> callback)> write;
        std::function<std::string()> text;
        std::function<void(std::function<void(SystemAnswer answer, std::string text)> callback)> read;
    };

    explicit ClipboardService(Functions value);

    void setText(std::string_view text, HaylenCallback answer) override;
    [[nodiscard]] std::string_view getText() noexcept override;
    void readText(HaylenCallback contents) override;

  private:
    Functions functions;
    std::string lastText;
};

} // namespace haylen::platform
