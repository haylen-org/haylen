#include "text/ContractFontFace.hpp"

#include "haylen/core/ContractStruct.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::text {

ContractFontFace::~ContractFontFace() {
    client.release();
}

FontFace::Metrics ContractFontFace::getMetrics() const {
    const FontFaceClient::Metrics metrics = client.getMetrics();
    return {.unitsPerEm = metrics.unitsPerEm, .glyphCount = metrics.glyphCount, .ascender = metrics.ascender, .descender = metrics.descender, .lineGap = metrics.lineGap};
}

std::uint32_t ContractFontFace::findGlyph(char32_t codePoint) const {
    return client.findGlyph(codePoint);
}

FontFace::Glyph ContractFontFace::measure(std::uint32_t glyph) const {
    const FontFaceClient::Glyph measured = client.measure(glyph);
    return {.advance = measured.advance, .left = measured.left, .bottom = measured.bottom, .right = measured.right, .top = measured.top, .colored = measured.colored};
}

void ContractFontFace::drawOutline(std::uint32_t glyph, Pen& pen) const {
    client.drawOutline(glyph, HaylenSink{.write = &ContractFontFace::drawSegment, .user = &pen});
}

void ContractFontFace::paint(std::uint32_t glyph, int width, int height, std::span<std::uint8_t> pixels) const {
    const varn::dataview::DataView view = varn::dataview::DataView::wrap(pixels.data(), pixels.size(), {});
    client.paint(glyph, width, height, view.handle());
}

void ContractFontFace::drawSegment(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const FontFaceClient::Segment segment = core::ContractStruct::read<FontFaceClient::Segment>(item);
        auto& pen = *static_cast<Pen*>(user);
        switch (segment.curve) {
            case FontFaceClient::Curve::Move:
                pen.moveTo(segment.to);
                break;
            case FontFaceClient::Curve::Line:
                pen.lineTo(segment.to);
                break;
            case FontFaceClient::Curve::Quadratic:
                pen.quadraticTo(segment.first, segment.to);
                break;
            case FontFaceClient::Curve::Cubic:
                pen.cubicTo(segment.first, segment.second, segment.to);
                break;
        }
    });
    // clang-format on
}

} // namespace haylen::text
