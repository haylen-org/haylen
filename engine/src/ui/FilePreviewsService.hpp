#pragma once

#include <string_view>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/ui/FilePreviewsClient.hpp"
#include "haylen/ui/FilePreviewsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ui {

class Ui;

// The provider of `haylen.ui.FilePreviews`, which adds the views of a plugin of any language to the file previews of the UI, the same ones that C++ and scripts add to.
class FilePreviewsService final : public FilePreviewsProvider {
  public:
    explicit FilePreviewsService(Ui& owner) noexcept : ui(owner) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(std::string_view type, const FilePreviewsClient::View& view, HaylenOwner owner) override;
    void remove(HaylenHandle view) override;

  private:
    Ui& ui;
    core::Engine* engine = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::ui
