// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `22455cffeab836862b511046ca5b3eee107fada89e490c84f2dff01b535b3c8d`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenScenes.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::scenes {

// The client of the interface `haylen.scenes.LoadingView`, which calls the table of its provider. A view that its maker built whole, which shows while the next scene of a change loads, such as a view of scripts. The service of the engine takes back the views that the engine lends as they are.
class LoadingViewClient final {
  public:
    static constexpr std::string_view kName = "haylen.scenes.LoadingView";

    LoadingViewClient() = default;
    explicit LoadingViewClient(HaylenObject object) noexcept : table(static_cast<const HaylenScenesLoadingViewTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenScenesLoadingViewTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::scenes
