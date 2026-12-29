#pragma once

#include <array>

#include "haylen/2d/spatial/Stagger2D.hpp"
#include "haylen/2d/tiled/AutoMapper2D.hpp"
#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/2d/tiled/Object2D.hpp"
#include "haylen/2d/tiled/Tileset2D.hpp"
#include "haylen/2d/tiled/WangSet2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/BlendMode.hpp"

namespace haylen::tiled {

// The names that the JSON files of Tiled give the values of the engine, which the reader and the writer of maps use.
class TiledNames2D final {
  public:
    class Orientations final : public core::EnumTable<Map2D::Orientation, Orientations> {
      public:
        static constexpr std::array<Entry, 5> kNames{{{"orthogonal", Value::Orthogonal}, {"isometric", Value::Isometric}, {"staggered", Value::Staggered}, {"hexagonal", Value::Hexagonal}, {"oblique", Value::Oblique}}};
    };

    class RenderOrders final : public core::EnumTable<Map2D::RenderOrder, RenderOrders> {
      public:
        static constexpr std::array<Entry, 4> kNames{{{"right-down", Value::RightDown}, {"right-up", Value::RightUp}, {"left-down", Value::LeftDown}, {"left-up", Value::LeftUp}}};
    };

    // The `staggeraxis` and the `staggerindex` of staggered and hexagonal maps.
    class StaggerAxes final : public core::EnumTable<spatial2d::Stagger2D::Axis, StaggerAxes> {
      public:
        static constexpr std::array<Entry, 2> kNames{{{"x", Value::X}, {"y", Value::Y}}};
    };

    class StaggerIndices final : public core::EnumTable<spatial2d::Stagger2D::Index, StaggerIndices> {
      public:
        static constexpr std::array<Entry, 2> kNames{{{"odd", Value::Odd}, {"even", Value::Even}}};
    };

    // The blend modes of layers, where Tiled has no premultiplied or opaque mode.
    class BlendModes final : public core::EnumTable<graphics::BlendMode::Type, BlendModes> {
      public:
        static constexpr std::array<Entry, 13> kNames{{{"normal", Value::Alpha}, {"add", Value::Additive}, {"multiply", Value::Multiply}, {"screen", Value::Screen}, {"overlay", Value::Overlay}, {"darken", Value::Darken}, {"lighten", Value::Lighten}, {"color-dodge", Value::ColorDodge}, {"color-burn", Value::ColorBurn}, {"hard-light", Value::HardLight}, {"soft-light", Value::SoftLight}, {"difference", Value::Difference}, {"exclusion", Value::Exclusion}}};
    };

    // The `halign` and `valign` of the text of text objects.
    class HorizontalAligns final : public core::EnumTable<Object2D::HorizontalAlign, HorizontalAligns> {
      public:
        static constexpr std::array<Entry, 4> kNames{{{"left", Value::Left}, {"center", Value::Center}, {"right", Value::Right}, {"justify", Value::Justify}}};
    };

    class VerticalAligns final : public core::EnumTable<Object2D::VerticalAlign, VerticalAligns> {
      public:
        static constexpr std::array<Entry, 3> kNames{{{"top", Value::Top}, {"center", Value::Center}, {"bottom", Value::Bottom}}};
    };

    // The `objectalignment` of tilesets.
    class ObjectAlignments final : public core::EnumTable<Tileset2D::ObjectAlignment, ObjectAlignments> {
      public:
        static constexpr std::array<Entry, 10> kNames{{{"unspecified", Value::Unspecified}, {"topleft", Value::TopLeft}, {"top", Value::Top}, {"topright", Value::TopRight}, {"left", Value::Left}, {"center", Value::Center}, {"right", Value::Right}, {"bottomleft", Value::BottomLeft}, {"bottom", Value::Bottom}, {"bottomright", Value::BottomRight}}};
    };

    // The `type` of Wang sets.
    class WangKinds final : public core::EnumTable<WangSet2D::Kind, WangKinds> {
      public:
        static constexpr std::array<Entry, 3> kNames{{{"corner", Value::Corner}, {"edge", Value::Edge}, {"mixed", Value::Mixed}}};
    };

    // The `MatchType` of the tiles of automapping rules.
    class MatchTypes final : public core::EnumTable<AutoMapper2D::Match, MatchTypes> {
      public:
        static constexpr std::array<Entry, 5> kNames{{{"Empty", Value::Empty}, {"Ignore", Value::Ignore}, {"NonEmpty", Value::NonEmpty}, {"Other", Value::Other}, {"Negate", Value::Negate}}};
    };
};

} // namespace haylen::tiled
