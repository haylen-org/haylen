#pragma once

#include <string_view>

#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/PainterProvider.hpp"

namespace haylen::ui {

class Context;
class Painter;

// The painter of `haylen.ui.Painter` that a kind of node or a layer of a plugin draws with during one call, which records into the painter of the UI.
class ContractPainter final : public PainterProvider {
  public:
    ContractPainter(Painter& target, Context& owner) noexcept : painter(target), context(owner) {}

    // Ends the clips that the plugin left open, so its clips never reach what draws after its call.
    ~ContractPainter() override;

    ContractPainter(const ContractPainter&) = delete;
    ContractPainter& operator=(const ContractPainter&) = delete;
    ContractPainter(ContractPainter&&) = delete;
    ContractPainter& operator=(ContractPainter&&) = delete;

    void fillRect(math::Rect2D bounds, float radius, math::Color color) noexcept override;
    void strokeRect(math::Rect2D bounds, float radius, float width, math::Color color) noexcept override;
    void fillCircle(math::Vec2 center, float radius, math::Color color) noexcept override;
    void drawLine(math::Vec2 from, math::Vec2 to, float width, math::Color color) noexcept override;
    void drawText(math::Rect2D bounds, std::string_view text, math::Color color) override;
    void drawImage(std::string_view path, math::Rect2D bounds, math::Color tint) override;
    void pushClip(math::Rect2D bounds, float radius) noexcept override;
    void popClip() override;

  private:
    Painter& painter;
    Context& context;
    int clips = 0;
};

} // namespace haylen::ui
