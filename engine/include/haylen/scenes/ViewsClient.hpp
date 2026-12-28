// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `089668b39293d41ba147f3aa699120ab53f8aa7252f934b84694bdd4dbaea3e9`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenScenes.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::scenes {

// The client of the service `haylen.scenes.Views`, which calls the table of its provider. The views that the frame of the engine renders, in order, each with the scenes that it shows and the image that it renders into, which the frame reads in every frame that draws and hands to the stages `haylen.stage.render` and `haylen.stage.ui` in the `view` of their context. The built-in plugin `haylen.scenes` provides it, and a plugin that runs the scenes of an app itself provides it in place of that plugin. Without a provider the frame renders one view, the current one, onto the screen.
class ViewsClient final {
  public:
    // One view of the frame.
    struct View {
        static constexpr std::uint64_t kType = HAYLEN_SCENES_VIEWS_VIEW_TYPE;
        static constexpr std::string_view kTypeName = "haylen.scenes.Views.View";

        std::uint32_t index{};
        bool current{};
        bool effect{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenScenesViewsView toC(const View& value) noexcept {
            HaylenScenesViewsView result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.index = value.index;
            result.current = value.current;
            result.effect = value.effect;
            return result;
        }
        [[nodiscard]] static View fromC(const HaylenScenesViewsView& value) noexcept {
            View result;
            result.index = value.index;
            result.current = value.current;
            result.effect = value.effect;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.scenes.Views";

    ViewsClient() = default;
    explicit ViewsClient(HaylenObject object) noexcept : table(static_cast<const HaylenScenesViewsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::uint32_t getCount() const noexcept {
        return table->getCount(self);
    }

    [[nodiscard]] ViewsClient::View beginView(std::uint32_t index) const {
        HaylenScenesViewsView result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->beginView(self, index, &result, failure.getError());
        failure.check(code, kName, "beginView");
        return ViewsClient::View::fromC(result);
    }

    void endView(std::uint32_t index) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->endView(self, index, failure.getError());
        failure.check(code, kName, "endView");
    }

  private:
    const HaylenScenesViewsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::scenes
