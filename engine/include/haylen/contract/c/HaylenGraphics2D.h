// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `1de00c60455c5396978d7f54c468d47bee9a4962f26127c5be9d2cd0b8eb15a0`.
#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The 2D renderer of the engine, which the built-in plugin `haylen.graphics2d` provides: the canvases of each frame and the draw lists that plugins of every language record once and send to a canvas in one call, as the UI sends what its nodes paint.

// How the draws of a canvas sort.
enum HaylenGraphics2DCanvases2DSort { HAYLEN_GRAPHICS2D_CANVASES2D_SORT_LAYER = 0, HAYLEN_GRAPHICS2D_CANVASES2D_SORT_DEPTH = 1, HAYLEN_GRAPHICS2D_CANVASES2D_SORT_Y = 2 };

// The shape of a light.
enum HaylenGraphics2DCanvases2DLightType { HAYLEN_GRAPHICS2D_CANVASES2D_LIGHT_TYPE_POINT = 0, HAYLEN_GRAPHICS2D_CANVASES2D_LIGHT_TYPE_SPOT = 1, HAYLEN_GRAPHICS2D_CANVASES2D_LIGHT_TYPE_DIRECTIONAL = 2 };

// How a light joins the light that the ones before it left.
enum HaylenGraphics2DCanvases2DLightBlend { HAYLEN_GRAPHICS2D_CANVASES2D_LIGHT_BLEND_ADD = 0, HAYLEN_GRAPHICS2D_CANVASES2D_LIGHT_BLEND_SUBTRACT = 1, HAYLEN_GRAPHICS2D_CANVASES2D_LIGHT_BLEND_MIX = 2, HAYLEN_GRAPHICS2D_CANVASES2D_LIGHT_BLEND_MAX = 3 };

// How wide the edge of a shadow fades, in texels of the shadow map of its light.
enum HaylenGraphics2DCanvases2DShadowFilter { HAYLEN_GRAPHICS2D_CANVASES2D_SHADOW_FILTER_NONE = 0, HAYLEN_GRAPHICS2D_CANVASES2D_SHADOW_FILTER_PCF5 = 1, HAYLEN_GRAPHICS2D_CANVASES2D_SHADOW_FILTER_PCF13 = 2 };

// The edges of an occluder that cast no shadow, by how the light sees them wound on the screen.
enum HaylenGraphics2DCanvases2DOccluderCull { HAYLEN_GRAPHICS2D_CANVASES2D_OCCLUDER_CULL_DISABLED = 0, HAYLEN_GRAPHICS2D_CANVASES2D_OCCLUDER_CULL_CLOCKWISE = 1, HAYLEN_GRAPHICS2D_CANVASES2D_OCCLUDER_CULL_COUNTER_CLOCKWISE = 2 };

// Where a draw list stands among the other draws of a canvas and how it takes light there. A plugin starts from the order of `getDefaultPlacement` and changes what it needs.
typedef struct HaylenGraphics2DCanvases2DOrder {
    HaylenStruct header;
    int32_t layer;
    float depth;
    float sortOffset;
    uint32_t sortId;
    uint32_t visibility;
    float specular;
    float shininess;
    float emission;
    uint32_t lightMask;
    bool unshaded;
    float distortion;
} HaylenGraphics2DCanvases2DOrder;

// The id of the type of `HaylenGraphics2DCanvases2DOrder`, the hash of `haylen.graphics2d.Canvases2D.Order`.
static const uint64_t HAYLEN_GRAPHICS2D_CANVASES2D_ORDER_TYPE = 0xB0D5EF220ED02339ULL;

// Where and how a draw list draws in a canvas, so one list draws many things, or one thing that moves, without being recorded again. A plugin starts from the values of `getDefaultPlacement` and changes what it needs.
typedef struct HaylenGraphics2DCanvases2DPlacement {
    HaylenStruct header;
    HaylenVec2 position;
    float rotation;
    HaylenVec2 scale;
    HaylenColor tint;
    HaylenGraphics2DCanvases2DOrder order;
} HaylenGraphics2DCanvases2DPlacement;

// The id of the type of `HaylenGraphics2DCanvases2DPlacement`, the hash of `haylen.graphics2d.Canvases2D.Placement`.
static const uint64_t HAYLEN_GRAPHICS2D_CANVASES2D_PLACEMENT_TYPE = 0x91AA8EEF4DC8AC96ULL;

// How a canvas draws.
typedef struct HaylenGraphics2DCanvases2DCanvas {
    HaylenStruct header;
    int32_t order;
    uint32_t sort;
    HaylenColor clear;
    bool lit;
    HaylenColor ambientLight;
} HaylenGraphics2DCanvases2DCanvas;

// The id of the type of `HaylenGraphics2DCanvases2DCanvas`, the hash of `haylen.graphics2d.Canvases2D.Canvas`.
static const uint64_t HAYLEN_GRAPHICS2D_CANVASES2D_CANVAS_TYPE = 0x7A814F4210FA7383ULL;

// The view of a canvas of a world.
typedef struct HaylenGraphics2DCanvases2DCamera {
    HaylenStruct header;
    HaylenVec2 position;
    float zoom;
    float rotation;
} HaylenGraphics2DCanvases2DCamera;

// The id of the type of `HaylenGraphics2DCanvases2DCamera`, the hash of `haylen.graphics2d.Canvases2D.Camera`.
static const uint64_t HAYLEN_GRAPHICS2D_CANVASES2D_CAMERA_TYPE = 0xCBC9064D0ED773E8ULL;

// A light in the units of the canvas that draws it.
typedef struct HaylenGraphics2DCanvases2DLight {
    HaylenStruct header;
    uint32_t type;
    HaylenVec2 position;
    float radius;
    float rotation;
    HaylenVec2 scale;
    HaylenColor color;
    float intensity;
    float innerConeAngle;
    float outerConeAngle;
    float height;
    HaylenHandle texture;
    uint32_t blend;
    uint32_t itemMask;
    int32_t layerMin;
    int32_t layerMax;
    bool castsShadows;
    uint32_t shadowFilter;
    float shadowSmoothness;
    HaylenColor shadowColor;
    uint32_t shadowMask;
} HaylenGraphics2DCanvases2DLight;

// The id of the type of `HaylenGraphics2DCanvases2DLight`, the hash of `haylen.graphics2d.Canvases2D.Light`.
static const uint64_t HAYLEN_GRAPHICS2D_CANVASES2D_LIGHT_TYPE = 0x58B1983B43121EC1ULL;

// An outline that blocks lights with shadows, in the units of the canvas that draws it.
typedef struct HaylenGraphics2DCanvases2DOccluder {
    HaylenStruct header;
    const HaylenVec2* points;
    size_t pointsCount;
    bool closed;
    uint32_t cull;
    uint32_t mask;
    HaylenVec2 position;
    float rotation;
    HaylenVec2 scale;
} HaylenGraphics2DCanvases2DOccluder;

// The id of the type of `HaylenGraphics2DCanvases2DOccluder`, the hash of `haylen.graphics2d.Canvases2D.Occluder`.
static const uint64_t HAYLEN_GRAPHICS2D_CANVASES2D_OCCLUDER_TYPE = 0xC4193C3B06AEC984ULL;

// What a component shows. A plugin starts from the values of `getDefaultDrawing` and changes what it needs.
typedef struct HaylenGraphics2DDrawables2DDrawing {
    HaylenStruct header;
    HaylenHandle list;
    HaylenRect content;
    HaylenRect drawn;
    HaylenGraphics2DCanvases2DOrder order;
} HaylenGraphics2DDrawables2DDrawing;

// The id of the type of `HaylenGraphics2DDrawables2DDrawing`, the hash of `haylen.graphics2d.Drawables2D.Drawing`.
static const uint64_t HAYLEN_GRAPHICS2D_DRAWABLES2D_DRAWING_TYPE = 0x6DDC26D7B69607E2ULL;

// What a drawing shows.
typedef struct HaylenGraphics2DTileMaps2DOptions {
    HaylenStruct header;
    HaylenHandle map;
} HaylenGraphics2DTileMaps2DOptions;

// The id of the type of `HaylenGraphics2DTileMaps2DOptions`, the hash of `haylen.graphics2d.TileMaps2D.Options`.
static const uint64_t HAYLEN_GRAPHICS2D_TILE_MAPS2D_OPTIONS_TYPE = 0xE02A4608B847D380ULL;

// What of the map draws and where.
typedef struct HaylenGraphics2DTileMaps2DDraw {
    HaylenStruct header;
    HaylenString mapLayer;
    HaylenVec2 position;
    int32_t layer;
    float depth;
    bool ySort;
} HaylenGraphics2DTileMaps2DDraw;

// The id of the type of `HaylenGraphics2DTileMaps2DDraw`, the hash of `haylen.graphics2d.TileMaps2D.Draw`.
static const uint64_t HAYLEN_GRAPHICS2D_TILE_MAPS2D_DRAW_TYPE = 0x43ECA79BE55F0898ULL;

// What a polygon is.
enum HaylenGraphics2DPolygonShapes2DKind { HAYLEN_GRAPHICS2D_POLYGON_SHAPES2D_KIND_REGULAR = 0, HAYLEN_GRAPHICS2D_POLYGON_SHAPES2D_KIND_STAR = 1, HAYLEN_GRAPHICS2D_POLYGON_SHAPES2D_KIND_CIRCLE = 2, HAYLEN_GRAPHICS2D_POLYGON_SHAPES2D_KIND_RECTANGLE = 3, HAYLEN_GRAPHICS2D_POLYGON_SHAPES2D_KIND_PILL = 4, HAYLEN_GRAPHICS2D_POLYGON_SHAPES2D_KIND_CUSTOM = 5 };

// A corner of a custom polygon.
typedef struct HaylenGraphics2DPolygonShapes2DVertex {
    HaylenStruct header;
    HaylenVec2 position;
    bool hasRounding;
    float rounding;
    bool hasSmoothing;
    float smoothing;
} HaylenGraphics2DPolygonShapes2DVertex;

// The id of the type of `HaylenGraphics2DPolygonShapes2DVertex`, the hash of `haylen.graphics2d.PolygonShapes2D.Vertex`.
static const uint64_t HAYLEN_GRAPHICS2D_POLYGON_SHAPES2D_VERTEX_TYPE = 0xD116C83D977B9CD3ULL;

// A polygon whose corners round into arcs, without a size of its own.
typedef struct HaylenGraphics2DPolygonShapes2DPolygon {
    HaylenStruct header;
    uint32_t kind;
    uint32_t points;
    float innerRadius;
    float rounding;
    bool hasInnerRounding;
    float innerRounding;
    float smoothing;
    float rotation;
    const HaylenGraphics2DPolygonShapes2DVertex* vertices;
    size_t verticesCount;
} HaylenGraphics2DPolygonShapes2DPolygon;

// The id of the type of `HaylenGraphics2DPolygonShapes2DPolygon`, the hash of `haylen.graphics2d.PolygonShapes2D.Polygon`.
static const uint64_t HAYLEN_GRAPHICS2D_POLYGON_SHAPES2D_POLYGON_TYPE = 0xD0D7B99A2A370F95ULL;

// How a morph is made.
typedef struct HaylenGraphics2DPolygonShapes2DMorph {
    HaylenStruct header;
    float progress;
} HaylenGraphics2DPolygonShapes2DMorph;

// The id of the type of `HaylenGraphics2DPolygonShapes2DMorph`, the hash of `haylen.graphics2d.PolygonShapes2D.Morph`.
static const uint64_t HAYLEN_GRAPHICS2D_POLYGON_SHAPES2D_MORPH_TYPE = 0x957CDF3F70E0EC09ULL;

// A command of a path. A line or a curve goes on from the end of the command before it, and after a close from the start of the outline that closed, as a new outline.
enum HaylenGraphics2DPaths2DVerb { HAYLEN_GRAPHICS2D_PATHS2D_VERB_MOVE = 0, HAYLEN_GRAPHICS2D_PATHS2D_VERB_LINE = 1, HAYLEN_GRAPHICS2D_PATHS2D_VERB_QUADRATIC = 2, HAYLEN_GRAPHICS2D_PATHS2D_VERB_CUBIC = 3, HAYLEN_GRAPHICS2D_PATHS2D_VERB_ARC = 4, HAYLEN_GRAPHICS2D_PATHS2D_VERB_CLOSE = 5 };

// A part of the circle around a center.
typedef struct HaylenGraphics2DPaths2DArc {
    HaylenStruct header;
    HaylenVec2 center;
    float radius;
    float startAngle;
    float sweep;
} HaylenGraphics2DPaths2DArc;

// The id of the type of `HaylenGraphics2DPaths2DArc`, the hash of `haylen.graphics2d.Paths2D.Arc`.
static const uint64_t HAYLEN_GRAPHICS2D_PATHS2D_ARC_TYPE = 0x4ABB37248ABE3113ULL;

// The outlines of a path.
typedef struct HaylenGraphics2DPaths2DCommands {
    HaylenStruct header;
    const uint32_t* verbs;
    size_t verbsCount;
    const HaylenVec2* points;
    size_t pointsCount;
    const HaylenGraphics2DPaths2DArc* arcs;
    size_t arcsCount;
} HaylenGraphics2DPaths2DCommands;

// The id of the type of `HaylenGraphics2DPaths2DCommands`, the hash of `haylen.graphics2d.Paths2D.Commands`.
static const uint64_t HAYLEN_GRAPHICS2D_PATHS2D_COMMANDS_TYPE = 0xD930395B72B5D2BBULL;

// An outline of a path as lines.
typedef struct HaylenGraphics2DPaths2DOutline {
    HaylenStruct header;
    const HaylenVec2* points;
    size_t pointsCount;
    bool closed;
} HaylenGraphics2DPaths2DOutline;

// The id of the type of `HaylenGraphics2DPaths2DOutline`, the hash of `haylen.graphics2d.Paths2D.Outline`.
static const uint64_t HAYLEN_GRAPHICS2D_PATHS2D_OUTLINE_TYPE = 0x31DA6A01C2BDC515ULL;

// The outline of a shape.
enum HaylenGraphics2DDrawLists2DShapeKind { HAYLEN_GRAPHICS2D_DRAW_LISTS2D_SHAPE_KIND_RECTANGLE = 0, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_SHAPE_KIND_ELLIPSE = 1 };

// How a draw mixes with what lies below it.
enum HaylenGraphics2DDrawLists2DBlend { HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLEND_ALPHA = 0, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLEND_ADDITIVE = 1, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLEND_MULTIPLY = 2, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLEND_SCREEN = 3, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLEND_PREMULTIPLIED = 4, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLEND_ERASE = 5, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLEND_OPAQUE = 6, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLEND_OVERLAY = 7, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLEND_DARKEN = 8, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLEND_LIGHTEN = 9, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLEND_COLOR_DODGE = 10, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLEND_COLOR_BURN = 11, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLEND_HARD_LIGHT = 12, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLEND_SOFT_LIGHT = 13, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLEND_DIFFERENCE = 14, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLEND_EXCLUSION = 15 };

// How the segments of a line meet.
enum HaylenGraphics2DDrawLists2DJoin { HAYLEN_GRAPHICS2D_DRAW_LISTS2D_JOIN_MITER = 0, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_JOIN_ROUND = 1, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_JOIN_BEVEL = 2 };

// How a line that is not closed ends.
enum HaylenGraphics2DDrawLists2DCap { HAYLEN_GRAPHICS2D_DRAW_LISTS2D_CAP_BUTT = 0, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_CAP_ROUND = 1, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_CAP_SQUARE = 2 };

// What lies inside the outlines of a path that cross, overlap or hold each other.
enum HaylenGraphics2DDrawLists2DFillRule { HAYLEN_GRAPHICS2D_DRAW_LISTS2D_FILL_RULE_NON_ZERO = 0, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_FILL_RULE_EVEN_ODD = 1 };

// How the texture of a line follows its length.
enum HaylenGraphics2DDrawLists2DTextureMode { HAYLEN_GRAPHICS2D_DRAW_LISTS2D_TEXTURE_MODE_STRETCH = 0, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_TEXTURE_MODE_TILE = 1 };

// The curve of the corners of a box.
enum HaylenGraphics2DDrawLists2DCornerShape { HAYLEN_GRAPHICS2D_DRAW_LISTS2D_CORNER_SHAPE_ROUND = 0, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_CORNER_SHAPE_CUT = 1, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_CORNER_SHAPE_SUPERELLIPSE = 2, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_CORNER_SHAPE_CONTINUOUS = 3 };

// How a border or an outline draws.
enum HaylenGraphics2DDrawLists2DBorderStyle { HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BORDER_STYLE_SOLID = 0, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BORDER_STYLE_DASHED = 1, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BORDER_STYLE_DOTTED = 2 };

// Where the border of a box lies against its rectangle.
enum HaylenGraphics2DDrawLists2DBorderAlign { HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BORDER_ALIGN_INSIDE = 0, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BORDER_ALIGN_CENTER = 1, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BORDER_ALIGN_OUTSIDE = 2 };

// Where the position of a pixel along a progressive blur comes from.
enum HaylenGraphics2DDrawLists2DBlurKind { HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLUR_KIND_LINEAR = 0, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLUR_KIND_RADIAL = 1, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLUR_KIND_MAP = 2 };

// What a progressive blur does at the edges of the shape.
enum HaylenGraphics2DDrawLists2DBlurEdge { HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLUR_EDGE_UNBOUNDED = 0, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLUR_EDGE_BOUNDED = 1 };

// Where each line of a block of text stands.
enum HaylenGraphics2DDrawLists2DTextAlignment { HAYLEN_GRAPHICS2D_DRAW_LISTS2D_TEXT_ALIGNMENT_START = 0, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_TEXT_ALIGNMENT_END = 1, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_TEXT_ALIGNMENT_LEFT = 2, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_TEXT_ALIGNMENT_CENTER = 3, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_TEXT_ALIGNMENT_RIGHT = 4, HAYLEN_GRAPHICS2D_DRAW_LISTS2D_TEXT_ALIGNMENT_FILL = 5 };

// How a list is made.
typedef struct HaylenGraphics2DDrawLists2DOptions {
    HaylenStruct header;
    uint32_t capacity;
} HaylenGraphics2DDrawLists2DOptions;

// The id of the type of `HaylenGraphics2DDrawLists2DOptions`, the hash of `haylen.graphics2d.DrawLists2D.Options`.
static const uint64_t HAYLEN_GRAPHICS2D_DRAW_LISTS2D_OPTIONS_TYPE = 0x7289CFE455726B66ULL;

// A rectangle with rounded corners or an ellipse, turned around its center, whose edge fades over one pixel of the screen at any size, zoom and rotation, such as a circle, a capsule, a ring or an arc, or a rounded polygon.
typedef struct HaylenGraphics2DDrawLists2DShape {
    HaylenStruct header;
    uint32_t kind;
    HaylenRect bounds;
    HaylenVec4 radii;
    float rotation;
    float startAngle;
    float sweep;
    HaylenColor color;
    float borderWidth;
    HaylenColor borderColor;
    float softness;
    uint32_t blend;
    HaylenHandle polygon;
    HaylenHandle material;
} HaylenGraphics2DDrawLists2DShape;

// The id of the type of `HaylenGraphics2DDrawLists2DShape`, the hash of `haylen.graphics2d.DrawLists2D.Shape`.
static const uint64_t HAYLEN_GRAPHICS2D_DRAW_LISTS2D_SHAPE_TYPE = 0x8EADE3469B264EADULL;

// The radius of a progressive blur at a position.
typedef struct HaylenGraphics2DDrawLists2DBlurStop {
    HaylenStruct header;
    float offset;
    float radius;
} HaylenGraphics2DDrawLists2DBlurStop;

// The id of the type of `HaylenGraphics2DDrawLists2DBlurStop`, the hash of `haylen.graphics2d.DrawLists2D.BlurStop`.
static const uint64_t HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLUR_STOP_TYPE = 0x916975337C491521ULL;

// How the radius of a blur changes over a shape. Its points are shares of the bounds of the shape, from (0, 0) at the top left to (1, 1) at the bottom right.
typedef struct HaylenGraphics2DDrawLists2DBlurMap {
    HaylenStruct header;
    uint32_t kind;
    uint32_t edge;
    HaylenVec2 from;
    HaylenVec2 to;
    HaylenVec2 center;
    HaylenVec2 reach;
    const HaylenGraphics2DDrawLists2DBlurStop* stops;
    size_t stopsCount;
    HaylenString plugin;
    HaylenString stream;
} HaylenGraphics2DDrawLists2DBlurMap;

// The id of the type of `HaylenGraphics2DDrawLists2DBlurMap`, the hash of `haylen.graphics2d.DrawLists2D.BlurMap`.
static const uint64_t HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLUR_MAP_TYPE = 0xE04051F600A51CBDULL;

// How a glass shape shows what its canvas and the canvases before it drew behind it in this frame.
typedef struct HaylenGraphics2DDrawLists2DGlass {
    HaylenStruct header;
    float blur;
    float saturation;
    float brightness;
    const float* colors;
    size_t colorsCount;
    HaylenColor tint;
    float rim;
    float rimWidth;
    float refraction;
    HaylenGraphics2DDrawLists2DBlurMap blurMap;
} HaylenGraphics2DDrawLists2DGlass;

// The id of the type of `HaylenGraphics2DDrawLists2DGlass`, the hash of `haylen.graphics2d.DrawLists2D.Glass`.
static const uint64_t HAYLEN_GRAPHICS2D_DRAW_LISTS2D_GLASS_TYPE = 0xBA21B3EF36F4C184ULL;

// A shadow of a box, blurred by a Gaussian whose deviation is half the blur.
typedef struct HaylenGraphics2DDrawLists2DShadow {
    HaylenStruct header;
    HaylenVec2 offset;
    float blur;
    float spread;
    HaylenColor color;
    bool inset;
} HaylenGraphics2DDrawLists2DShadow;

// The id of the type of `HaylenGraphics2DDrawLists2DShadow`, the hash of `haylen.graphics2d.DrawLists2D.Shadow`.
static const uint64_t HAYLEN_GRAPHICS2D_DRAW_LISTS2D_SHADOW_TYPE = 0xEA4CC6F93FC34B7CULL;

// The look of a box of an interface, such as a card, a button or a panel, whose edges fade over one pixel at any size and zoom.
typedef struct HaylenGraphics2DDrawLists2DBox {
    HaylenStruct header;
    HaylenColor color;
    HaylenVec4 radii;
    uint32_t corner;
    float exponent;
    HaylenVec4 borderWidths;
    HaylenColor borderColor;
    uint32_t borderStyle;
    uint32_t borderAlign;
    float dash;
    float gap;
    float outlineWidth;
    HaylenColor outlineColor;
    float outlineOffset;
    const HaylenGraphics2DDrawLists2DShadow* shadows;
    size_t shadowsCount;
    HaylenHandle polygon;
} HaylenGraphics2DDrawLists2DBox;

// The id of the type of `HaylenGraphics2DDrawLists2DBox`, the hash of `haylen.graphics2d.DrawLists2D.Box`.
static const uint64_t HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BOX_TYPE = 0x0E07605564402B31ULL;

// How a line through points draws, whose edges fade over one pixel.
typedef struct HaylenGraphics2DDrawLists2DLine {
    HaylenStruct header;
    float width;
    HaylenColor color;
    uint32_t join;
    uint32_t cap;
    bool closed;
} HaylenGraphics2DDrawLists2DLine;

// The id of the type of `HaylenGraphics2DDrawLists2DLine`, the hash of `haylen.graphics2d.DrawLists2D.Line`.
static const uint64_t HAYLEN_GRAPHICS2D_DRAW_LISTS2D_LINE_TYPE = 0x37AD7AE4FE973EE2ULL;

// How the inside of a path draws, whose outlines all close.
typedef struct HaylenGraphics2DDrawLists2DPathFill {
    HaylenStruct header;
    HaylenColor color;
    uint32_t fillRule;
    HaylenHandle texture;
    HaylenVec2 position;
    float rotation;
    HaylenVec2 scale;
    uint32_t blend;
    HaylenHandle material;
} HaylenGraphics2DDrawLists2DPathFill;

// The id of the type of `HaylenGraphics2DDrawLists2DPathFill`, the hash of `haylen.graphics2d.DrawLists2D.PathFill`.
static const uint64_t HAYLEN_GRAPHICS2D_DRAW_LISTS2D_PATH_FILL_TYPE = 0x112CAAB23638ADF6ULL;

// How the outlines of a path draw as lines, each closed where the path closes it.
typedef struct HaylenGraphics2DDrawLists2DPathStroke {
    HaylenStruct header;
    float width;
    HaylenColor color;
    uint32_t join;
    uint32_t cap;
    float miterLimit;
    HaylenHandle texture;
    uint32_t textureMode;
    float textureLength;
    const float* dashes;
    size_t dashesCount;
    float dashOffset;
    HaylenVec2 position;
    float rotation;
    HaylenVec2 scale;
    uint32_t blend;
    HaylenHandle material;
} HaylenGraphics2DDrawLists2DPathStroke;

// The id of the type of `HaylenGraphics2DDrawLists2DPathStroke`, the hash of `haylen.graphics2d.DrawLists2D.PathStroke`.
static const uint64_t HAYLEN_GRAPHICS2D_DRAW_LISTS2D_PATH_STROKE_TYPE = 0xBAEDF1CDC8FA37CFULL;

// How a block of text draws.
typedef struct HaylenGraphics2DDrawLists2DText {
    HaylenStruct header;
    HaylenString family;
    float size;
    HaylenColor color;
    HaylenVec2 position;
    float maxWidth;
    bool bold;
    bool italic;
    uint32_t align;
    float lineSpacing;
    float outlineWidth;
    HaylenColor outlineColor;
    bool shadow;
    HaylenVec2 shadowOffset;
    HaylenColor shadowColor;
    float shadowBlur;
    bool underline;
    bool strike;
    HaylenVec2 anchor;
    float rotation;
    HaylenString language;
} HaylenGraphics2DDrawLists2DText;

// The id of the type of `HaylenGraphics2DDrawLists2DText`, the hash of `haylen.graphics2d.DrawLists2D.Text`.
static const uint64_t HAYLEN_GRAPHICS2D_DRAW_LISTS2D_TEXT_TYPE = 0x5A925BA2609A8E7FULL;

// How a texture draws, stretched over a rectangle, whose edges stay where its pixels end.
typedef struct HaylenGraphics2DDrawLists2DImage {
    HaylenStruct header;
    HaylenRect area;
    HaylenRect source;
    HaylenColor tint;
    HaylenHandle material;
    HaylenHandle normalMap;
} HaylenGraphics2DDrawLists2DImage;

// The id of the type of `HaylenGraphics2DDrawLists2DImage`, the hash of `haylen.graphics2d.DrawLists2D.Image`.
static const uint64_t HAYLEN_GRAPHICS2D_DRAW_LISTS2D_IMAGE_TYPE = 0xA6BD4A3244A1EF05ULL;

// Triangles of a texture or of plain colors.
typedef struct HaylenGraphics2DDrawLists2DMesh {
    HaylenStruct header;
    const HaylenVec2* points;
    size_t pointsCount;
    const HaylenVec2* coordinates;
    size_t coordinatesCount;
    const HaylenColor* colors;
    size_t colorsCount;
    const uint32_t* indices;
    size_t indicesCount;
    HaylenColor tint;
    uint32_t blend;
    bool hardEdges;
    HaylenHandle material;
    HaylenHandle normalMap;
} HaylenGraphics2DDrawLists2DMesh;

// The id of the type of `HaylenGraphics2DDrawLists2DMesh`, the hash of `haylen.graphics2d.DrawLists2D.Mesh`.
static const uint64_t HAYLEN_GRAPHICS2D_DRAW_LISTS2D_MESH_TYPE = 0x3DAEAFEFD2941A0DULL;

// How a video stream of a plugin draws, such as the frames of a camera, a player of video or a renderer of a plugin that hands its images to `haylen.platform.VideoStream`.
typedef struct HaylenGraphics2DDrawLists2DStream {
    HaylenStruct header;
    HaylenString plugin;
    HaylenString name;
    HaylenRect area;
    HaylenRect source;
    HaylenColor tint;
} HaylenGraphics2DDrawLists2DStream;

// The id of the type of `HaylenGraphics2DDrawLists2DStream`, the hash of `haylen.graphics2d.DrawLists2D.Stream`.
static const uint64_t HAYLEN_GRAPHICS2D_DRAW_LISTS2D_STREAM_TYPE = 0x6EE3261AF13EBCE8ULL;

// How the draws fade out toward the edges of a rectangle, over a length inward from each edge, from the strength of that edge at the edge to nothing at the length.
typedef struct HaylenGraphics2DDrawLists2DFade {
    HaylenStruct header;
    HaylenRect rect;
    float length;
    float left;
    float top;
    float right;
    float bottom;
} HaylenGraphics2DDrawLists2DFade;

// The id of the type of `HaylenGraphics2DDrawLists2DFade`, the hash of `haylen.graphics2d.DrawLists2D.Fade`.
static const uint64_t HAYLEN_GRAPHICS2D_DRAW_LISTS2D_FADE_TYPE = 0xBB4E2F3882B2E8AEULL;

// How a material shades.
typedef struct HaylenGraphics2DMaterials2DOptions {
    HaylenStruct header;
    HaylenBytes shader;
} HaylenGraphics2DMaterials2DOptions;

// The id of the type of `HaylenGraphics2DMaterials2DOptions`, the hash of `haylen.graphics2d.Materials2D.Options`.
static const uint64_t HAYLEN_GRAPHICS2D_MATERIALS2D_OPTIONS_TYPE = 0xCFEA2D14E470824FULL;

// A number of a sprite that `writeFields` and `readFields` move. The frame that a sprite shows writes its size, its pivot and its source again.
enum HaylenGraphics2DAnimatedBatches2DField { HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_X = 0, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_Y = 1, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_WIDTH = 2, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_HEIGHT = 3, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_ROTATION = 4, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_TILT = 5, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_PIVOT_X = 6, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_PIVOT_Y = 7, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_RED = 8, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_GREEN = 9, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_BLUE = 10, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_ALPHA = 11, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_SOURCE_X = 12, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_SOURCE_Y = 13, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_SOURCE_WIDTH = 14, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_SOURCE_HEIGHT = 15, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_TEXTURE = 16, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_DATA1 = 17, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_DATA2 = 18, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_DATA3 = 19, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_FIELD_DATA4 = 20 };

// What a batch starts with, which is an atlas or a texture.
typedef struct HaylenGraphics2DAnimatedBatches2DOptions {
    HaylenStruct header;
    HaylenHandle atlas;
    HaylenHandle texture;
} HaylenGraphics2DAnimatedBatches2DOptions;

// The id of the type of `HaylenGraphics2DAnimatedBatches2DOptions`, the hash of `haylen.graphics2d.AnimatedBatches2D.Options`.
static const uint64_t HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_OPTIONS_TYPE = 0xEDED442380986A3EULL;

// An animation of a batch.
typedef struct HaylenGraphics2DAnimatedBatches2DAnimation {
    HaylenStruct header;
    HaylenString name;
} HaylenGraphics2DAnimatedBatches2DAnimation;

// The id of the type of `HaylenGraphics2DAnimatedBatches2DAnimation`, the hash of `haylen.graphics2d.AnimatedBatches2D.Animation`.
static const uint64_t HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_ANIMATION_TYPE = 0xA8211986A9E6EF2EULL;

// How a sprite of a batch plays and draws. A plugin starts from the sprite of `getDefaults` and changes what it needs.
typedef struct HaylenGraphics2DAnimatedBatches2DSprite {
    HaylenStruct header;
    HaylenString animation;
    float speed;
    HaylenVec2 scale;
    HaylenVec2 position;
    float rotation;
    float tilt;
    HaylenColor color;
    HaylenColor flash;
    bool flipHorizontal;
    bool flipVertical;
    bool flipDiagonal;
} HaylenGraphics2DAnimatedBatches2DSprite;

// The id of the type of `HaylenGraphics2DAnimatedBatches2DSprite`, the hash of `haylen.graphics2d.AnimatedBatches2D.Sprite`.
static const uint64_t HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_SPRITE_TYPE = 0x14E4570676E66B89ULL;

// What a sprite of a batch shows.
typedef struct HaylenGraphics2DAnimatedBatches2DState {
    HaylenStruct header;
    HaylenString animation;
    uint32_t frame;
    double time;
    HaylenRect source;
    HaylenVec2 size;
    HaylenVec2 pivot;
} HaylenGraphics2DAnimatedBatches2DState;

// The id of the type of `HaylenGraphics2DAnimatedBatches2DState`, the hash of `haylen.graphics2d.AnimatedBatches2D.State`.
static const uint64_t HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_STATE_TYPE = 0xE1D715EF1EB6A435ULL;

// The colors that the parts of a sprite take in a draw with a part mask, where white keeps a part as it is.
typedef struct HaylenGraphics2DAnimatedBatches2DPartColors {
    HaylenStruct header;
    HaylenColor red;
    HaylenColor green;
    HaylenColor blue;
    HaylenColor yellow;
} HaylenGraphics2DAnimatedBatches2DPartColors;

// The id of the type of `HaylenGraphics2DAnimatedBatches2DPartColors`, the hash of `haylen.graphics2d.AnimatedBatches2D.PartColors`.
static const uint64_t HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_PART_COLORS_TYPE = 0x1417C79653756661ULL;

// How a batch draws in a canvas. A plugin starts from the values of `getDefaultDraw` and changes what it needs.
typedef struct HaylenGraphics2DAnimatedBatches2DDraw {
    HaylenStruct header;
    int32_t layer;
    float depth;
    float sortOffset;
    uint32_t sortId;
    uint32_t visibility;
    uint32_t blend;
    HaylenHandle material;
    HaylenHandle partMask;
    HaylenHandle normalMap;
    float specular;
    float shininess;
    float emission;
    uint32_t lightMask;
    bool unshaded;
    float distortion;
} HaylenGraphics2DAnimatedBatches2DDraw;

// The id of the type of `HaylenGraphics2DAnimatedBatches2DDraw`, the hash of `haylen.graphics2d.AnimatedBatches2D.Draw`.
static const uint64_t HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_DRAW_TYPE = 0x2A7D150BFD995522ULL;

// The sprites whose animation ended.
typedef struct HaylenGraphics2DAnimatedBatches2DCompleted {
    HaylenStruct header;
    const uint32_t* sprites;
    size_t spritesCount;
} HaylenGraphics2DAnimatedBatches2DCompleted;

// The id of the type of `HaylenGraphics2DAnimatedBatches2DCompleted`, the hash of `haylen.graphics2d.AnimatedBatches2D.Completed`.
static const uint64_t HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_COMPLETED_TYPE = 0x61F85DCAB9B7E249ULL;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics2DCanvases2DTable`.
static const char HAYLEN_GRAPHICS2D_CANVASES2D_SERVICE[] = "haylen.graphics2d.Canvases2D";

// The canvases of the 2D renderer that a frame draws, which plugins of every language begin while the app draws a frame, such as in a hook of the stage `haylen.stage.render`. A canvas lasts until the next one begins or the frame ends, and canvases reach the screen by their order, lowest first.
typedef struct HaylenGraphics2DCanvases2DTable {
    // Begins a canvas in the units of the screen, with the origin at the top left of the visible screen.
    HaylenResult (*beginScreen)(void* self, const HaylenGraphics2DCanvases2DCanvas* canvas, HaylenError* error);
    // Begins a canvas of a world, seen through a camera.
    HaylenResult (*beginWorld)(void* self, const HaylenGraphics2DCanvases2DCamera* camera, const HaylenGraphics2DCanvases2DCanvas* canvas, HaylenError* error);
    // Begins a canvas that draws into a render target in its pixels, with the origin at its top left. Fails with `invalid` for a target whose first color the device does not blend into.
    HaylenResult (*beginTarget)(void* self, HaylenHandle target, const HaylenGraphics2DCanvases2DCanvas* canvas, HaylenError* error);
    // Begins a canvas that draws the world that a camera sees into the whole of a render target. Fails with `invalid` for a camera whose zoom is not above 0 and for a target whose first color the device does not blend into.
    HaylenResult (*beginTargetWorld)(void* self, HaylenHandle target, const HaylenGraphics2DCanvases2DCamera* camera, const HaylenGraphics2DCanvases2DCanvas* canvas, HaylenError* error);
    // Draws a list into the canvas that is open, in one call, in the order it recorded its draws.
    HaylenResult (*draw)(void* self, HaylenHandle list, HaylenError* error);
    // Returns the placement of a list at the origin of its canvas, at its own size and colors, in the layer 0 with the light that every draw takes.
    // The pointer may be null. The placement is empty, so a list shows nothing until the plugin gives it a scale, a tint and a visibility.
    void (*getDefaultPlacement)(void* self, HaylenGraphics2DCanvases2DPlacement* result);
    // Draws a list into the canvas that is open, in one call, as one thing among the draws of the canvas, such as a character made of many images. The list keeps the order that it recorded inside, and it draws over and under what else the canvas draws by the order of the placement. Fails with `invalid` when no canvas is open and for a light mask past 255.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The canvases draw a list only in the order that it recorded."
    HaylenResult (*drawPlaced)(void* self, HaylenHandle list, const HaylenGraphics2DCanvases2DPlacement* placement, HaylenError* error);
    // Shines a light in the lit canvas that is open. Fails with `invalid` in a canvas that is not lit and for a light whose values are out of their range, such as a radius of 0, with the sentence that names the value.
    HaylenResult (*drawLight)(void* self, const HaylenGraphics2DCanvases2DLight* light, HaylenError* error);
    // Blocks the lights with shadows of the lit canvas that is open with an outline, whichever draws first. Fails with `invalid` in a canvas that is not lit and for an outline with too few points.
    HaylenResult (*drawOccluder)(void* self, const HaylenGraphics2DCanvases2DOccluder* occluder, HaylenError* error);
} HaylenGraphics2DCanvases2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics2DDrawables2DTable`.
static const char HAYLEN_GRAPHICS2D_DRAWABLES2D_SERVICE[] = "haylen.graphics2d.Drawables2D";

// What the 2D nodes of a tree show through the components of plugins, such as the character of a runtime of skeletons that stands between the sprites of the app. A component type of `haylen.nodes.ComponentTypes` in the group `drawable2d` shows the draw list that its plugin gives each component. The plugin records the list when what it shows changes, and the tree replays it in the order of its nodes, under their transforms and colors, so no frame calls the plugin to draw.
typedef struct HaylenGraphics2DDrawables2DTable {
    // Returns a drawing without a list, which stands where its node stands and takes the light that every draw takes.
    void (*getDefaultDrawing)(void* self, HaylenGraphics2DDrawables2DDrawing* result);
    // Shows a drawing in a component from the next draw of its tree on, in the place of the one before. A plugin gives it as it makes the values of the component in `create` of its component type, which the engine calls for every component that comes to life, of a new node, a copy, a prefab or a tree that rolls back, so none of them draws without it. The setters of the type then hear the values that the component takes. Fails with `notFound` for an object that is the values of no component in a tree of 2D nodes of a type in the group `drawable2d`, with `stale` for a list that was released and with `invalid` for a light mask past 255.
    HaylenResult (*setDrawing)(void* self, HaylenInstance component, const HaylenGraphics2DDrawables2DDrawing* drawing, HaylenError* error);
} HaylenGraphics2DDrawables2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics2DTileMaps2DTable`.
static const char HAYLEN_GRAPHICS2D_TILE_MAPS2D_SERVICE[] = "haylen.graphics2d.TileMaps2D";

// The drawings of the Tiled maps that plugins hold through `haylen.tiled.Maps2D`, each kept until it is released or its owner ends. A drawing bakes the tiles of its map once, draws them in few calls and catches up with every change of a cell by itself, so a plugin draws a map of any size in every frame with one call.
typedef struct HaylenGraphics2DTileMaps2DTable {
    // Makes a drawing of a map.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenGraphics2DTileMaps2DOptions* options, HaylenHandle* result, HaylenError* error);
    // Moves the animated tiles on, which stand still between the calls, such as while the plugin pauses its level. Fails with `invalid` for seconds below 0 or that are not finite.
    HaylenResult (*update)(void* self, HaylenHandle drawing, float seconds, HaylenError* error);
    // Draws the map, or one of its layers, into the canvas that is open, such as one that `Canvases2D.beginWorld` began. Only what the canvas shows draws, and a layer with a parallax moves with the middle of a world canvas. It fails with `notFound` for a layer that the map lacks and with `invalid` when no canvas is open.
    HaylenResult (*draw)(void* self, HaylenHandle drawing, const HaylenGraphics2DTileMaps2DDraw* options, HaylenError* error);
    // Lets a drawing and its hold on the map go.
    HaylenResult (*release)(void* self, HaylenHandle drawing, HaylenError* error);
} HaylenGraphics2DTileMaps2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics2DPolygonShapes2DTable`.
static const char HAYLEN_GRAPHICS2D_POLYGON_SHAPES2D_SERVICE[] = "haylen.graphics2d.PolygonShapes2D";

// The rounded polygons of plugins and the morphs between them, each kept with its triangles until it is released or its owner ends. The shapes and boxes of `DrawLists2D` take one as their form by its handle, and a morph shows its progress as its list draws, so a plugin that moves it records nothing again.
typedef struct HaylenGraphics2DPolygonShapes2DTable {
    // Makes a polygon, kept until it is released or the owner ends.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenGraphics2DPolygonShapes2DPolygon* options, HaylenHandle* result, HaylenError* error);
    // Makes the morph from what one shape shows to what another one shows.
    HaylenResult (*createMorph)(void* self, HaylenOwner owner, HaylenHandle start, HaylenHandle finish, const HaylenGraphics2DPolygonShapes2DMorph* options, HaylenHandle* result, HaylenError* error);
    // Lets go of a shape, which the draws that hold it keep until their list clears.
    HaylenResult (*release)(void* self, HaylenHandle shape, HaylenError* error);
    // Moves a morph, which every draw that holds it follows. A shape that does not morph keeps its form at any progress.
    HaylenResult (*setProgress)(void* self, HaylenHandle shape, float progress, HaylenError* error);
    // Tells whether a point lies inside the shape that fills an area.
    HaylenResult (*contains)(void* self, HaylenHandle shape, HaylenRect area, HaylenVec2 point, bool* result, HaylenError* error);
} HaylenGraphics2DPolygonShapes2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics2DPaths2DTable`.
static const char HAYLEN_GRAPHICS2D_PATHS2D_SERVICE[] = "haylen.graphics2d.Paths2D";

// The paths of plugins, shapes of outlines made of lines, curves and arcs, which may cross themselves, overlap each other and cut holes. Each one is kept with its triangles until it is released or its owner ends, so `DrawLists2D` fills and strokes it in many lists and frames and builds triangles only for a path, a size of a pixel or a look that changed.
typedef struct HaylenGraphics2DPaths2DTable {
    // Makes a path, kept until it is released or the owner ends. Fails with `invalid` for a line or a curve without a point to go on from, a close without an open outline, a value that is not finite, and points or arcs of another count than the commands take.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenGraphics2DPaths2DCommands* options, HaylenHandle* result, HaylenError* error);
    // Lets go of a path, which the draws that hold it keep until their list clears.
    HaylenResult (*release)(void* self, HaylenHandle path, HaylenError* error);
    // Replaces the outlines of a path, which every draw that holds it follows. The path keeps its storage, and it keeps its triangles too when the commands are the ones it has. Fails as `create` does and leaves the path as it was then.
    HaylenResult (*setCommands)(void* self, HaylenHandle path, const HaylenGraphics2DPaths2DCommands* commands, HaylenError* error);
    // Adds the outline of a shape of `PolygonShapes2D` that fills an area to a path, as one closed outline of curves. A morph gives the outline of its progress now, and an area without a size, or one so thin for its length that the shape draws nothing in it, adds nothing. Fails with `invalid` for an area that is not finite.
    HaylenResult (*trace)(void* self, HaylenHandle path, HaylenHandle shape, HaylenRect area, HaylenError* error);
    // Returns the smallest rectangle that holds every line, curve and arc of a path, without the width of a stroke.
    HaylenResult (*getBounds)(void* self, HaylenHandle path, HaylenRect* result, HaylenError* error);
    // Writes the outlines of a path as lines into the sink, such as for the bodies of a physics world. Points that repeat the point before them are left out, and so is an outline without a line. Fails with `invalid` for a tolerance that is not above 0.
    HaylenResult (*readOutlines)(void* self, HaylenHandle path, float tolerance, HaylenSink outlines, HaylenError* error);
} HaylenGraphics2DPaths2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics2DDrawLists2DTable`.
static const char HAYLEN_GRAPHICS2D_DRAW_LISTS2D_SERVICE[] = "haylen.graphics2d.DrawLists2D";

// The draw lists of plugins, each a command buffer of 2D draws in units of the canvas that draws it, kept until it is released or its owner ends. A list records once and draws every frame through `Canvases2D.draw` until what it draws changes, and clearing it keeps its storage, so a list that records the same draws again allocates nothing.
typedef struct HaylenGraphics2DDrawLists2DTable {
    // Makes an empty list, kept until it is released or the owner ends.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenGraphics2DDrawLists2DOptions* options, HaylenHandle* result, HaylenError* error);
    // Lets go of a list.
    HaylenResult (*release)(void* self, HaylenHandle list, HaylenError* error);
    // Forgets the draws of a list and keeps its storage, so the draws that it records next reuse it.
    HaylenResult (*clear)(void* self, HaylenHandle list, HaylenError* error);
    // Records a shape.
    HaylenResult (*addShape)(void* self, HaylenHandle list, const HaylenGraphics2DDrawLists2DShape* shape, HaylenError* error);
    // Records a glass shape, which blurs and grades what lies behind it. The material of the shape shades the glass, whose shader reads the image behind as `haylen_backdrop`, so a glass over the whole screen on a canvas above the others is an effect of the screen, such as a heat haze.
    HaylenResult (*addGlass)(void* self, HaylenHandle list, const HaylenGraphics2DDrawLists2DShape* shape, const HaylenGraphics2DDrawLists2DGlass* glass, HaylenError* error);
    // Records a box.
    HaylenResult (*addBox)(void* self, HaylenHandle list, HaylenRect rect, const HaylenGraphics2DDrawLists2DBox* box, HaylenError* error);
    // Records a filled polygon, whose outline fades over a fringe one pixel wide.
    HaylenResult (*addPolygon)(void* self, HaylenHandle list, const HaylenVec2* points, size_t pointsCount, HaylenColor color, HaylenError* error);
    // Records a line through points, whose segments meet in the joins of one stroke.
    HaylenResult (*addPolyline)(void* self, HaylenHandle list, const HaylenVec2* points, size_t pointsCount, const HaylenGraphics2DDrawLists2DLine* line, HaylenError* error);
    // Records the inside of a path, whose edges fade over one pixel, those of its holes and crossings included. The list draws the commands that the path has when it draws, so a path that changes needs no new recording.
    HaylenResult (*addPathFill)(void* self, HaylenHandle list, HaylenHandle path, const HaylenGraphics2DDrawLists2DPathFill* fill, HaylenError* error);
    // Records the outlines of a path as lines, solid or dashed, as `addPathFill` records its inside. Fails with `invalid` for a width, a limit, a texture length or dashes that no line can have.
    HaylenResult (*addPathStroke)(void* self, HaylenHandle list, HaylenHandle path, const HaylenGraphics2DDrawLists2DPathStroke* stroke, HaylenError* error);
    // Returns the size that a block of text takes, its lines wrapped at the width of the text, before a list records it.
    HaylenResult (*measureText)(void* self, HaylenString content, const HaylenGraphics2DDrawLists2DText* text, HaylenVec2* result, HaylenError* error);
    // Records a block of text, which the list lays out once as it records it.
    HaylenResult (*addText)(void* self, HaylenHandle list, HaylenString content, const HaylenGraphics2DDrawLists2DText* text, HaylenError* error);
    // Records a texture, which the list keeps after its handle ends and which shows every later change of its pixels without recording it again. The texture of a render target blends its colors as its canvases left them.
    HaylenResult (*addImage)(void* self, HaylenHandle list, HaylenHandle texture, const HaylenGraphics2DDrawLists2DImage* image, HaylenError* error);
    // Records triangles, whose outline fades over one pixel. Fails with `invalid` for indices that name no vertex or make no whole triangle, and for coordinates or colors of another count than the points.
    HaylenResult (*addMesh)(void* self, HaylenHandle list, HaylenHandle texture, const HaylenGraphics2DDrawLists2DMesh* mesh, HaylenError* error);
    // Records the newest frame of a video stream of a plugin, which the list draws as the stream changes, without recording it again. The stream uploads its newest frame at the start of every frame of the app from then on. Fails with `invalid` for a stream that no native part opened.
    HaylenResult (*addStream)(void* self, HaylenHandle list, const HaylenGraphics2DDrawLists2DStream* stream, HaylenError* error);
    // Clips what the list draws after the call to a rectangle whose corners round by a radius, inside the clip before it, until `popClip`.
    HaylenResult (*pushClip)(void* self, HaylenHandle list, HaylenRect rect, float radius, HaylenError* error);
    // Ends the clip that the last `pushClip` began.
    HaylenResult (*popClip)(void* self, HaylenHandle list, HaylenError* error);
    // Fades what the list draws after the call toward the edges of a rectangle, until `popFade`.
    HaylenResult (*pushFade)(void* self, HaylenHandle list, const HaylenGraphics2DDrawLists2DFade* fade, HaylenError* error);
    // Ends the fade that the last `pushFade` began.
    HaylenResult (*popFade)(void* self, HaylenHandle list, HaylenError* error);
    // Grades the colors of what the list draws after the call through a color matrix, as one group, until `popFilter`.
    HaylenResult (*pushFilter)(void* self, HaylenHandle list, const float* colors, size_t colorsCount, HaylenError* error);
    // Ends the filter that the last `pushFilter` began.
    HaylenResult (*popFilter)(void* self, HaylenHandle list, HaylenError* error);
} HaylenGraphics2DDrawLists2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics2DMaterials2DTable`.
static const char HAYLEN_GRAPHICS2D_MATERIALS2D_SERVICE[] = "haylen.graphics2d.Materials2D";

// The materials of plugins, each one a shader of its own with values for its uniforms and textures, which the shapes, images, paths and meshes of `DrawLists2D` draw with, such as the flames of an effects runtime. A material is kept until it is released or its owner ends, and a list that draws with it keeps what it needs.
typedef struct HaylenGraphics2DMaterials2DTable {
    // Makes a material, whose uniforms are zero and whose textures are empty until `set` and `setTexture` fill them.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenGraphics2DMaterials2DOptions* options, HaylenHandle* result, HaylenError* error);
    // Releases a material, which no list takes anymore.
    HaylenResult (*release)(void* self, HaylenHandle material, HaylenError* error);
    // Sets a uniform of the shader by name: one number fills a `float` or an `int`, two a `vec2`, three a `vec3`, four a `vec4`, and every number at once an array or a matrix in column order.
    HaylenResult (*set)(void* self, HaylenHandle material, HaylenString name, const float* values, size_t valuesCount, HaylenError* error);
    // Sets a texture of the shader by name.
    HaylenResult (*setTexture)(void* self, HaylenHandle material, HaylenString name, HaylenHandle texture, HaylenError* error);
} HaylenGraphics2DMaterials2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenGraphics2DAnimatedBatches2DTable`.
static const char HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_SERVICE[] = "haylen.graphics2d.AnimatedBatches2D";

// The animated batches, each a crowd of sprites of one texture that play animations of a shared set, such as villagers, bullets or coins, with their own time, speed and scale. One call moves the whole crowd, one call places its sprites from floats and one call draws them, so a crowd of thousands costs a plugin a few calls in each frame. The sprites count from 0, and removing one moves the sprites after it down. A batch lives until it is released or its owner ends, and for as long as a state graph player or a script holds it.
typedef struct HaylenGraphics2DAnimatedBatches2DTable {
    // Returns a sprite at the origin at the speed and the scale 1, white and without an animation.
    void (*getDefaults)(void* self, HaylenGraphics2DAnimatedBatches2DSprite* result);
    // Returns the draw of a batch in the layer 0 with its own colors.
    void (*getDefaultDraw)(void* self, HaylenGraphics2DAnimatedBatches2DDraw* result);
    // Makes an empty batch. Fails with `invalid` without an atlas and a texture, with both, and for an atlas where some animations count seconds and others ticks.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenGraphics2DAnimatedBatches2DOptions* options, HaylenHandle* result, HaylenError* error);
    // Gives a batch an animation of an atlas under a name, in place of the one of that name. Fails with `invalid` for an animation that the atlas lacks, for one of another texture and for one that counts ticks among animations that count seconds, or the other way around.
    HaylenResult (*addAnimation)(void* self, HaylenHandle batch, HaylenString name, HaylenHandle atlas, HaylenString animation, HaylenError* error);
    // Hands over the animations of a batch in the order that they were added.
    HaylenResult (*getAnimations)(void* self, HaylenHandle batch, HaylenSink animations, HaylenError* error);
    // Makes room for a number of sprites, so adding them allocates nothing.
    HaylenResult (*reserve)(void* self, HaylenHandle batch, uint32_t count, HaylenError* error);
    // Adds sprites that all start as one sprite, which `writeFields`, `setSpeeds`, `setScales` and `seek` then tell apart. Fails with `invalid` for an animation that the batch lacks and for more sprites than a batch holds, and then adds none.
    HaylenResult (*add)(void* self, HaylenHandle batch, const HaylenGraphics2DAnimatedBatches2DSprite* sprite, uint32_t count, uint32_t* result, HaylenError* error);
    // Changes a sprite. Fails with `invalid` for a sprite or an animation that the batch lacks.
    HaylenResult (*set)(void* self, HaylenHandle batch, uint32_t sprite, const HaylenGraphics2DAnimatedBatches2DSprite* value, HaylenError* error);
    // Returns how a sprite plays and draws, whose text is valid until the batch changes. Fails with `invalid` for a sprite that the batch lacks.
    HaylenResult (*get)(void* self, HaylenHandle batch, uint32_t sprite, HaylenGraphics2DAnimatedBatches2DSprite* result, HaylenError* error);
    // Returns what a sprite shows, for a plugin that draws or collides by itself. Fails with `invalid` for a sprite that the batch lacks.
    HaylenResult (*getState)(void* self, HaylenHandle batch, uint32_t sprite, HaylenGraphics2DAnimatedBatches2DState* result, HaylenError* error);
    // Returns how many sprites a batch holds.
    HaylenResult (*getCount)(void* self, HaylenHandle batch, uint32_t* result, HaylenError* error);
    // Removes sprites, and the sprites after each one move down. Fails with `invalid` for a sprite that the batch lacks, and then removes none.
    HaylenResult (*remove)(void* self, HaylenHandle batch, const uint32_t* sprites, size_t spritesCount, HaylenError* error);
    // Removes every sprite and keeps the animations.
    HaylenResult (*clear)(void* self, HaylenHandle batch, HaylenError* error);
    // Moves numbers of many sprites from floats into a batch, one float for each field of each sprite, for as many whole sprites as the floats and the batch hold. Fails with `invalid` without fields, for a field that comes twice and for a first sprite past the end.
    HaylenResult (*writeFields)(void* self, HaylenHandle batch, const uint32_t* fields, size_t fieldsCount, uint32_t first, varn_dataview* values, HaylenError* error);
    // Copies numbers of many sprites of a batch into floats, as `writeFields` moves them the other way.
    HaylenResult (*readFields)(void* self, HaylenHandle batch, const uint32_t* fields, size_t fieldsCount, uint32_t first, varn_dataview* values, HaylenError* error);
    // Sets how fast sprites play. Fails with `invalid` for a speed that is not finite and for sprites that the batch lacks, and then changes none.
    HaylenResult (*setSpeeds)(void* self, HaylenHandle batch, uint32_t first, const float* speeds, size_t speedsCount, HaylenError* error);
    // Sets the scales of the frames of sprites. Fails with `invalid` for a scale that is not finite and for sprites that the batch lacks, and then changes none.
    HaylenResult (*setScales)(void* self, HaylenHandle batch, uint32_t first, const HaylenVec2* scales, size_t scalesCount, HaylenError* error);
    // Sets the colors that the parts of sprites take in a draw with a part mask. Fails with `invalid` for sprites that the batch lacks, and then changes none.
    HaylenResult (*setPartColors)(void* self, HaylenHandle batch, uint32_t first, const HaylenGraphics2DAnimatedBatches2DPartColors* colors, size_t colorsCount, HaylenError* error);
    // Switches sprites to an animation from its start, besides those that play it already. Fails with `invalid` for a sprite or an animation that the batch lacks, and then changes none.
    HaylenResult (*play)(void* self, HaylenHandle batch, const uint32_t* sprites, size_t spritesCount, HaylenString animation, HaylenError* error);
    // Plays an animation of sprites from its start, also on those that play it already. Fails as `play` does.
    HaylenResult (*restart)(void* self, HaylenHandle batch, const uint32_t* sprites, size_t spritesCount, HaylenString animation, HaylenError* error);
    // Moves sprites to times of their animations, such as to start a crowd out of step, and shows their frames there. Fails with `invalid` for a time that is not finite and for sprites that the batch lacks, and then changes none.
    HaylenResult (*seek)(void* self, HaylenHandle batch, uint32_t first, const double* times, size_t timesCount, HaylenError* error);
    // Moves every sprite on by seconds times its speed, on the workers of the app for a large batch. Fails with `invalid` for animations that count ticks and for seconds that are not finite, and with `failed` for a listener that fails.
    HaylenResult (*update)(void* self, HaylenHandle batch, float deltaSeconds, HaylenError* error);
    // Moves every sprite on by ticks times its speed. Fails with `invalid` for animations that count seconds, and with `failed` for a listener that fails.
    HaylenResult (*step)(void* self, HaylenHandle batch, uint32_t ticks, HaylenError* error);
    // Calls a listener once for each update in which one-shot animations ended, inside the call that moves the batch, until the batch is gone or the owner ends. An error of the listener reaches the caller that moves the batch.
    HaylenResult (*listen)(void* self, HaylenHandle batch, HaylenCallback heard, HaylenOwner owner, HaylenError* error);
    // Draws every sprite into the canvas that is open in one call, such as one that `Canvases2D.beginWorld` began. Fails with `invalid` when no canvas is open and for a material with a part mask.
    HaylenResult (*draw)(void* self, HaylenHandle batch, const HaylenGraphics2DAnimatedBatches2DDraw* options, HaylenError* error);
    // Makes a player that plays a state graph on a sprite, whose animations switch at once. It enters the initial state, and it stays on its sprite as others leave the batch. Once the sprite itself left, `update` of the player fails with `failed` and moves nothing. Fails with `invalid` for a sprite or an animation that the batch lacks and for a blend tree.
    HaylenResult (*makeStateGraphPlayer)(void* self, HaylenHandle batch, uint32_t sprite, HaylenHandle graph, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Returns a handle of the texture of a batch.
    HaylenResult (*getTexture)(void* self, HaylenHandle batch, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Returns a batch as an object of the registered type `AnimatedBatch2D`, which an event, a result of a method or a value of a module hands to scripts, where it is the `AnimatedBatch2D` of `haylen.animation2d`. The object is valid while the handle is.
    HaylenResult (*getInstance)(void* self, HaylenHandle batch, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a batch that a script or C++ handed over as an object of the registered type `AnimatedBatch2D`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps it takes its handle here. Fails with `invalid` for an object of another type.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets a batch go.
    HaylenResult (*release)(void* self, HaylenHandle batch, HaylenError* error);
} HaylenGraphics2DAnimatedBatches2DTable;

#ifdef __cplusplus
}
#endif
