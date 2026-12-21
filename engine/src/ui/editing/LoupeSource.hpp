#pragma once

#include "haylen/math/Vec2.hpp"

namespace haylen::ui {

class Context;
class Painter;

// A field being edited that the loupe of touch editing magnifies, a field of text or an editor of documents: it paints itself as it shows, with its selection and its carets in the same list, in the coordinates its node paints in, whose origin lies at its offset in UI coordinates.
class LoupeSource {
  public:
    virtual ~LoupeSource() = default;

    [[nodiscard]] virtual math::Vec2 getLoupeOffset() const noexcept = 0;
    virtual void paintLoupe(Painter& painter, Context& context) const = 0;

  protected:
    LoupeSource() = default;
    LoupeSource(const LoupeSource&) = default;
    LoupeSource(LoupeSource&&) = default;
    LoupeSource& operator=(const LoupeSource&) = default;
    LoupeSource& operator=(LoupeSource&&) = default;
};

} // namespace haylen::ui
