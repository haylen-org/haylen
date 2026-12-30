#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/PainterClient.hpp"
#include "haylen/ui/PainterProvider.hpp"
#include "haylen/ui/style/ResolvedStyle.hpp"
#include "haylen/ui/style/StyleProperty.hpp"

namespace haylen::ui {

class Component;
class Context;
class Painter;

// The painter of `haylen.ui.Painter` that a kind of node or a layer of a plugin draws with during one call, which records into the painter of the UI. The painter of a kind of node reads the style of its node, which a layer does not have.
class ContractPainter final : public PainterProvider {
  public:
    ContractPainter(Painter& target, Context& owner, const Component* styled) noexcept : painter(target), context(owner), node(styled) {}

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
    void drawBox(std::string_view part, math::Rect2D bounds) override;
    [[nodiscard]] math::Color getTextColor(std::string_view part) override;
    [[nodiscard]] math::Color getStyleColor(std::string_view part, std::string_view property) override;
    [[nodiscard]] float getStyleNumber(std::string_view part, std::string_view property) override;
    void drawParagraph(math::Rect2D bounds, std::string_view text, PainterClient::FontRole font, math::Color color, PainterClient::TextAlignment align) override;
    [[nodiscard]] PainterClient::Font getFont(PainterClient::FontRole font) override;
    void drawList(HaylenHandle list, math::Vec2 origin) override;

  private:
    [[nodiscard]] const ResolvedStyle::Part& findPart(std::string_view part) const;
    [[nodiscard]] const StyleProperty::Resolved& findProperty(std::string_view part, std::string_view property, bool color) const;

    Painter& painter;
    Context& context;
    const Component* node;
    int clips = 0;
};

} // namespace haylen::ui
