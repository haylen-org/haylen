#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"

namespace {{SYMBOL}}_plugin {

// What the engine part and the process part of the {{TITLE}} plugin share to speak the plugin contract: the id of the plugin, the text of the contract, the failures that a call answers and the lines that they write to the log of the engine.
class {{NAME}}Contract final {
  public:
    static constexpr std::string_view kId = "{{ID}}";

    static HaylenString text(std::string_view value);
    static HaylenResult fail(HaylenError* error, std::string_view message);
    static HaylenResult write(const HaylenObject& log, std::string_view message, HaylenError* error);
};

} // namespace {{SYMBOL}}_plugin
