#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"

namespace haylen::core {

// The names of the process, which `HaylenKernel::intern` hands plugins, so a hot path compares integers instead of texts. A name lasts as long as the process and is never stored in files, and the empty text is the name 0.
class Names final {
  public:
    // Returns the name of a text, which is the same for every call with the same text from any thread.
    [[nodiscard]] static HaylenName intern(std::string_view text);

    // Returns the text of a name, or an empty text for a name that no call interned.
    [[nodiscard]] static std::string_view getText(HaylenName name) noexcept;

  private:
    struct Table;

    [[nodiscard]] static Table& getTable() noexcept;
};

} // namespace haylen::core
