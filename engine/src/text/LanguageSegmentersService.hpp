#pragma once

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/text/LanguageSegmenterClient.hpp"
#include "haylen/text/LanguageSegmentersProvider.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::text {

class FontLibrary;

// The provider of `haylen.text.LanguageSegmenters`, which adds the language segmenters of plugins of any language to the ones of the font library.
class LanguageSegmentersService final : public LanguageSegmentersProvider {
  public:
    explicit LanguageSegmentersService(FontLibrary& fonts) noexcept : library(fonts) {}

    // Takes the owners of the kernel, which turn the owners of the language segmenters into their lifetimes, once the engine starts the plugin.
    void start(core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    [[nodiscard]] HaylenHandle add(LanguageSegmenterClient segmenter, HaylenOwner owner) override;
    void remove(HaylenHandle segmenter) override;

  private:
    FontLibrary& library;
    core::LifetimesService* lifetimes = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::text
