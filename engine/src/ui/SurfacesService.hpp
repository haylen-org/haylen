#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/OwnedEntries.hpp"
#include "haylen/graphics/RenderTargetsClient.hpp"
#include "haylen/ui/LayerClient.hpp"
#include "haylen/ui/Surface.hpp"
#include "haylen/ui/SurfacesClient.hpp"
#include "haylen/ui/SurfacesProvider.hpp"
#include "haylen/ui/input/PointerEvent.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ui {

class Ui;

// The provider of `haylen.ui.Surfaces`, which makes the surfaces of plugins of any language in the UI, the same ones that C++ and scripts make, and shares the ones that others made. A surface that the service made closes with its handle, whoever ends it.
class SurfacesService final : public SurfacesProvider {
  public:
    explicit SurfacesService(Ui& owner) noexcept : ui(owner) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, and the service that hands out the targets, once the plugin starts.
    void start(core::Engine& owner, graphics::RenderTargetsClient renderTargets) noexcept;
    void stop();

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const SurfacesClient::Options& options) override;
    [[nodiscard]] HaylenHandle createOnOutput(HaylenOwner owner, std::uint32_t output, const SurfacesClient::OutputOptions& options) override;
    void reshape(HaylenHandle surface, const SurfacesClient::Options& options) override;
    [[nodiscard]] SurfacesClient::Description describe(HaylenHandle surface) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle surface) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    [[nodiscard]] HaylenHandle getTarget(HaylenHandle surface, HaylenOwner owner) override;
    void setSharedTarget(HaylenHandle surface, HaylenHandle target) override;
    void show(HaylenHandle surface) override;
    void hide(HaylenHandle surface) override;
    void focus(HaylenHandle surface) override;
    void setScreenCorners(HaylenHandle surface, std::span<const HaylenVec2> corners) override;
    [[nodiscard]] bool sendPointer(HaylenHandle surface, const LayerClient::Pointer& pointer) override;
    void release(HaylenHandle surface) override;

    // The surface of a handle, which throws as stale once the surface closed.
    [[nodiscard]] Surface& get(HaylenHandle surface) const;

  private:
    // A surface of a handle, which the service made or only shares.
    struct Entry {
        std::shared_ptr<Surface> surface;
        bool made = false;
    };

    [[nodiscard]] static Surface::Options toOptions(const SurfacesClient::Options& options);
    [[nodiscard]] static PointerEvent toPointer(const LayerClient::Pointer& pointer);
    static void leave(const Entry& entry) noexcept;
    static void setLabels(Surface& surface, std::string_view name, bool decorative);

    // Runs the call and fails as invalid with the sentence of the UI for what the UI refuses, such as a side without pixels or a new size for the surface of an output.
    template <typename Call> static auto refuseInvalid(Call&& call);

    Ui& ui;
    core::Engine* engine = nullptr;
    graphics::RenderTargetsClient targets;
    core::OwnedEntries<Entry> surfaces{[](const Entry& entry) { leave(entry); }};
};

} // namespace haylen::ui
