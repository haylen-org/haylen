#pragma once

#include <cstdint>
#include <vector>

#include <imgui.h>

#include "haylen/input/Key.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/ui/layers/Layer.hpp"

namespace haylen::ui {

class ImGuiLayer;

// The layer of the debug tools, above every other layer. Dear ImGui still draws its windows, such as the statistics and the inspector, in the frame of the ImGui layer, and this layer draws them on top and feeds them through the ImGui layer the input that lands on them.
class DebugLayer final : public Layer {
  public:
    explicit DebugLayer(ImGuiLayer& imgui) noexcept : imguiLayer(imgui) {}

    // The debug tools begin their windows between these calls, in the frame of ImGui.
    void beginWindows();
    void endWindows();

    [[nodiscard]] int getOrder() const noexcept override {
        return kDebugOrder;
    }

    // Whether a window of the debug tools of the last frame covers a point.
    [[nodiscard]] bool hitTest(math::Vec2 point) const override;
    bool handlePointer(const PointerEvent& event) override;
    bool handleKey(const KeyEvent& event) override;
    bool handleText(const TextEvent& event) override;
    void draw(const DrawContext& context) override;

  private:
    struct Window {
        ImGuiID id = 0;
        math::Rect area{};
    };

    struct Pointer {
        PointerEvent::Device device = PointerEvent::Device::Mouse;
        std::uint64_t id = 0;
        bool taken = false;
    };

    // Whether a window of the debug tools has the keyboard focus of ImGui.
    [[nodiscard]] bool isFocused() const;
    [[nodiscard]] bool hasWindows() const;

    ImGuiLayer& imguiLayer;

    // The windows that the debug tools drew in the frame of ImGui that the count names, which the input of the next frame lands on.
    std::vector<Window> windows;
    int windowsFrame = -1;
    int firstWindow = 0;

    // The pointers that are down, and whether this layer took them, since a press that the game keeps reaches every layer without being theirs.
    std::vector<Pointer> pointers;
    std::vector<input::Key> keys;
};

} // namespace haylen::ui
