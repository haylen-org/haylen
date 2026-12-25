#pragma once

#include <optional>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Owners.hpp"
#include "haylen/text/LanguageSegmenterClient.hpp"
#include "haylen/text/LanguageSegmentersProvider.hpp"

namespace haylen::text {

class FontLibrary;

// The provider of `haylen.text.LanguageSegmenters`, which adds the language segmenters of plugins of any language to the ones of the font library.
class LanguageSegmentersService final : public LanguageSegmentersProvider {
  public:
    explicit LanguageSegmentersService(FontLibrary& fonts) noexcept : library(fonts) {}

    // Takes the owners of the kernel, which turn the owners of the language segmenters into their lifetimes, once the engine starts the plugin.
    void start(const core::Owners& value) noexcept {
        owners = value;
    }

    HaylenHandle add(LanguageSegmenterClient segmenter, HaylenOwner owner) override;
    void remove(HaylenHandle segmenter) override;

  private:
    FontLibrary& library;
    std::optional<core::Owners> owners;
    core::ConnectionHandles handles;
};

} // namespace haylen::text
