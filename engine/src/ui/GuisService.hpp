#pragma once

#include <cstdint>
#include <memory>
#include <string_view>
#include <unordered_map>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/GuisClient.hpp"
#include "haylen/ui/GuisProvider.hpp"

namespace haylen::core {
class LifetimesService;
} // namespace haylen::core

namespace haylen::ui {

class Gui;
class UiPlugin;

// The provider of `haylen.ui.Guis`, which mounts the GUIs that plugins build from trees of nodes into the UI plugin. The handle of a GUI goes stale once the GUI unmounted, whoever unmounted it.
class GuisService final : public GuisProvider {
  public:
    explicit GuisService(UiPlugin& owner) noexcept : ui(owner) {}

    // Takes the owners of the kernel once the engine starts the plugin.
    void start(core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }
    void clear() noexcept {
        made.clear();
    }

    [[nodiscard]] HaylenHandle mount(const core::Variant& tree, const GuisClient::Mount& options) override;
    void unmount(HaylenHandle gui) override;
    void set(HaylenHandle gui, std::string_view node, const core::Variant& properties) override;
    [[nodiscard]] math::Rect2D getBounds(HaylenHandle gui, std::string_view node) override;
    [[nodiscard]] std::uint32_t getCount() noexcept override;

  private:
    [[nodiscard]] std::shared_ptr<Gui> find(HaylenHandle gui) const;
    [[nodiscard]] static core::Json toJson(const core::Variant& value, std::string_view what);

    UiPlugin& ui;
    core::LifetimesService* lifetimes = nullptr;
    std::unordered_map<HaylenHandle, std::weak_ptr<Gui>> made;
    HaylenHandle next = 1;
};

} // namespace haylen::ui
