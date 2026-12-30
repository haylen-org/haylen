#include "haylen/2d/graphics/SceneTransition2D.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "haylen/2d/graphics/ImageBlend2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Sprite2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::graphics2d {

const DrawOrder2D& SceneTransition2D::kCapturedOrder = *new const DrawOrder2D{.blend = graphics::BlendMode::Type::Premultiplied};

math::Vec2 SceneTransition2D::getSteps(scenes::Direction direction) noexcept {
    switch (direction) {
    case scenes::Direction::Left:
        return {-1.0F, 0.0F};
    case scenes::Direction::Right:
        return {1.0F, 0.0F};
    case scenes::Direction::Up:
        return {0.0F, -1.0F};
    case scenes::Direction::Down:
        return {0.0F, 1.0F};
    case scenes::Direction::UpLeft:
        return {-1.0F, -1.0F};
    case scenes::Direction::UpRight:
        return {1.0F, -1.0F};
    case scenes::Direction::DownLeft:
        return {-1.0F, 1.0F};
    case scenes::Direction::DownRight:
        return {1.0F, 1.0F};
    }

    return {};
}

bool SceneTransition2D::isVertical(scenes::Direction direction) noexcept {
    return direction == scenes::Direction::Up || direction == scenes::Direction::Down;
}

math::Rect2D SceneTransition2D::getPlace(const math::Rect2D& area, const math::Rect2D& part) noexcept {
    return {area.x + part.x * area.width, area.y + part.y * area.height, part.width * area.width, part.height * area.height};
}

math::Rect2D SceneTransition2D::getSource(const graphics::Texture& texture, const math::Rect2D& part) noexcept {
    const math::Vec2 size = texture.getSize();
    return {part.x * size.x, part.y * size.y, part.width * size.x, part.height * size.y};
}

float SceneTransition2D::getHash(int index) noexcept {
    auto value = static_cast<std::uint32_t>(index) * 0x9E3779B1U + 0x7F4A7C15U;
    value ^= value >> 15U;
    value *= 0x2C1B3C6DU;
    value ^= value >> 12U;
    return static_cast<float>(value & 0xFFFFFFU) / static_cast<float>(0x1000000U);
}

float SceneTransition2D::getSwitchProgress() const noexcept {
    switch (kind) {
    case Kind::Fade:
    case Kind::FlipX:
    case Kind::FlipY:
    case Kind::ZoomFlip:
    case Kind::RotoZoom:
    case Kind::JumpZoom:
    case Kind::SplitColumns:
    case Kind::SplitRows:
    case Kind::Iris:
    case Kind::Pixelate:
        return 0.5F;
    case Kind::CrossFade:
    case Kind::MoveIn:
    case Kind::SlideIn:
    case Kind::Push:
    case Kind::ShrinkGrow:
    case Kind::TurnOffTiles:
    case Kind::FadeTiles:
    case Kind::PageTurn:
    case Kind::RadialClockwise:
    case Kind::RadialCounterclockwise:
    case Kind::Wipe:
    case Kind::InOut:
    case Kind::OutIn:
    case Kind::Dissolve:
        break;
    }

    return 0.0F;
}

float SceneTransition2D::getExitProgress() const noexcept {
    const float switchProgress = getSwitchProgress();
    return switchProgress > 0.0F ? switchProgress : 1.0F;
}

core::SceneManager::Transition SceneTransition2D::fade(float seconds, math::Color color) {
    return {.duration = seconds, .effect = std::make_shared<SceneTransition2D>(Kind::Fade, Options{.color = color})};
}

void SceneTransition2D::render(core::Engine& engine, const Frames& frames, float progress) {
    Renderer2D& renderer = engine.getService<graphics2d::Renderer2D>();
    renderer.beginScreen();
    const math::Rect2D area = renderer.getCanvasBounds();
    const float first = std::clamp(progress * 2.0F, 0.0F, 1.0F);
    const float second = std::clamp(progress * 2.0F - 1.0F, 0.0F, 1.0F);
    const bool before = progress < 0.5F;
    const graphics::Texture& shown = before ? frames.outgoing.getTexture() : frames.incoming.getTexture();

    switch (kind) {
    case Kind::Fade:
        drawImage(renderer, shown, area);
        renderer.drawRect(area, options.color.withAlpha(options.color.a * (before ? first : 1.0F - second)));
        return;
    case Kind::CrossFade:
        drawImage(renderer, frames.outgoing.getTexture(), area);
        drawImage(renderer, frames.incoming.getTexture(), area, math::Color{progress, progress, progress, progress});
        return;
    case Kind::MoveIn:
    case Kind::SlideIn:
    case Kind::Push:
        drawMotion(renderer, area, frames, progress);
        return;
    case Kind::ShrinkGrow:
        renderer.drawRect(area, options.color);
        drawTransformed(renderer, area, frames.outgoing.getTexture(), {2.0F / 3.0F, 0.5F}, 1.0F - progress, 0.0F);
        drawTransformed(renderer, area, frames.incoming.getTexture(), {1.0F / 3.0F, 0.5F}, progress, 0.0F);
        return;
    case Kind::FlipX:
    case Kind::FlipY:
    case Kind::ZoomFlip: {
        // The outgoing scene turns until it is edge on, and the incoming one turns the rest of the way from edge on.
        const bool vertical = kind == Kind::FlipY || (kind == Kind::ZoomFlip && isVertical(options.direction));
        const math::Vec2 steps = getSteps(options.direction);
        const float sign = (vertical ? steps.y : steps.x) < 0.0F ? -1.0F : 1.0F;
        const float angle = sign * math::Math::kHalfPi * (before ? first : second - 1.0F);
        const float scale = kind == Kind::ZoomFlip ? 1.0F - 0.5F * std::sin(math::Math::kPi * progress) : 1.0F;
        renderer.drawRect(area, options.color);
        drawTurn(renderer, area, shown, angle, vertical, scale);
        return;
    }
    case Kind::RotoZoom: {
        const float scale = before ? 1.0F - first : second;
        const float turns = before ? first * 2.0F : (second - 1.0F) * 2.0F;
        renderer.drawRect(area, options.color);
        drawTransformed(renderer, area, shown, {0.5F, 0.5F}, scale, turns * math::Math::kTau);
        return;
    }
    case Kind::JumpZoom:
        drawJump(renderer, area, frames, progress);
        return;
    case Kind::SplitColumns:
    case Kind::SplitRows:
        drawSplit(renderer, area, frames, progress, kind == Kind::SplitColumns);
        return;
    case Kind::TurnOffTiles:
    case Kind::FadeTiles:
        drawImage(renderer, frames.incoming.getTexture(), area);
        drawGrid(renderer, area, frames.outgoing.getTexture(), progress, kind == Kind::FadeTiles);
        return;
    case Kind::Wipe: {
        // The uncovered part is the unit square behind an edge that crosses it toward the direction.
        const math::Vec2 normal = getSteps(options.direction).getNormalized();
        float low = math::Vec2::dot(kSquare[0], normal);
        float high = low;
        for (const math::Vec2 corner : kSquare) {
            low = std::min(low, math::Vec2::dot(corner, normal));
            high = std::max(high, math::Vec2::dot(corner, normal));
        }

        drawImage(renderer, frames.outgoing.getTexture(), area);
        drawRegion(renderer, area, frames.incoming.getTexture(), normal, math::Math::lerp(low, high, progress));
        return;
    }
    case Kind::InOut: {
        const math::Rect2D part = math::Rect2D::fromCenter({0.5F, 0.5F}, {progress, progress});
        drawImage(renderer, frames.outgoing.getTexture(), area);
        drawImage(renderer, frames.incoming.getTexture(), getPlace(area, part), math::Color::white(), part);
        return;
    }
    case Kind::OutIn: {
        const math::Rect2D part = math::Rect2D::fromCenter({0.5F, 0.5F}, {1.0F - progress, 1.0F - progress});
        drawImage(renderer, frames.incoming.getTexture(), area);
        drawImage(renderer, frames.outgoing.getTexture(), getPlace(area, part), math::Color::white(), part);
        return;
    }
    case Kind::PageTurn:
        drawBlend(renderer, area, frames, progress, ImageBlend2D::Pattern::PageTurn);
        return;
    case Kind::RadialClockwise:
    case Kind::RadialCounterclockwise:
        drawBlend(renderer, area, frames, progress, ImageBlend2D::Pattern::Radial);
        return;
    case Kind::Iris:
        drawBlend(renderer, area, frames, progress, ImageBlend2D::Pattern::Iris);
        return;
    case Kind::Dissolve:
        drawBlend(renderer, area, frames, progress, ImageBlend2D::Pattern::Dissolve);
        return;
    case Kind::Pixelate:
        drawBlend(renderer, area, frames, progress, ImageBlend2D::Pattern::Pixelate);
        return;
    }
}

// A sprite without a size or a source draws the whole texture at its own size, so an image that shrank to nothing draws nothing.
void SceneTransition2D::drawImage(Renderer2D& renderer, const graphics::Texture& texture, const math::Rect2D& target, math::Color tint, const math::Rect2D& part) {
    if (target.width <= 0.0F || target.height <= 0.0F) {
        return;
    }

    renderer.draw({.texture = texture, .source = getSource(texture, part), .position = target.getMin(), .size = target.getSize(), .pivot = {}, .color = tint, .order = kCapturedOrder});
}

void SceneTransition2D::drawTransformed(Renderer2D& renderer, const math::Rect2D& area, const graphics::Texture& texture, math::Vec2 pivot, float scale, float rotation) {
    if (scale <= 0.0F) {
        return;
    }

    const math::Vec2 center = area.getMin() + area.getSize() * pivot;
    renderer.draw({.texture = texture, .source = getSource(texture, {0.0F, 0.0F, 1.0F, 1.0F}), .position = center, .size = area.getSize() * scale, .pivot = pivot, .rotation = rotation, .order = kCapturedOrder});
}

// Rotates the image in depth around its middle and projects it with a camera placed well in front of it, as a grid fine enough that each cell stays straight.
void SceneTransition2D::drawTurn(Renderer2D& renderer, const math::Rect2D& area, const graphics::Texture& texture, float angle, bool vertical, float scale) {
    const math::Vec2 half = area.getSize() * 0.5F;
    const math::Vec2 center = area.getCenter();
    const float distance = std::max(area.width, area.height) * 1.5F;
    const float cosine = std::cos(angle);
    const float sine = std::sin(angle);

    vertices.clear();
    indices.clear();
    vertices.reserve(static_cast<std::size_t>((kTurnColumns + 1) * (kTurnRows + 1)));
    for (int column = 0; column <= kTurnColumns; ++column) {
        const float along = static_cast<float>(column) / static_cast<float>(kTurnColumns);
        const float reach = (along * 2.0F - 1.0F) * (vertical ? half.y : half.x);
        const float perspective = distance / (distance + reach * sine) * scale;
        for (int row = 0; row <= kTurnRows; ++row) {
            const float across = static_cast<float>(row) / static_cast<float>(kTurnRows);
            const float side = (across * 2.0F - 1.0F) * (vertical ? half.x : half.y);
            const math::Vec2 local = vertical ? math::Vec2{side, reach * cosine} : math::Vec2{reach * cosine, side};
            vertices.push_back({.position = center + local * perspective, .uv = vertical ? math::Vec2{across, along} : math::Vec2{along, across}});

            if (column > 0 && row > 0) {
                const auto corner = static_cast<std::uint32_t>(column * (kTurnRows + 1) + row);
                const auto before = corner - static_cast<std::uint32_t>(kTurnRows + 1);
                indices.insert(indices.end(), {before - 1U, before, corner, before - 1U, corner, corner - 1U});
            }
        }
    }

    // The captured scene reaches the edges of the screen, so its pieces keep hard edges.
    renderer.drawMesh(texture, vertices, indices, {.order = kCapturedOrder, .fadeEdges = false});
}

void SceneTransition2D::drawRegion(Renderer2D& renderer, const math::Rect2D& area, const graphics::Texture& texture, math::Vec2 normal, float limit) {
    vertices.clear();
    indices.clear();

    // The edge cuts the sides of the square that it crosses, which leaves a convex polygon.
    for (std::size_t index = 0; index < kSquare.size(); ++index) {
        const math::Vec2 current = kSquare[index];
        const math::Vec2 next = kSquare[(index + 1) % kSquare.size()];
        const float currentSide = math::Vec2::dot(current, normal) - limit;
        const float nextSide = math::Vec2::dot(next, normal) - limit;

        if (currentSide <= 0.0F) {
            vertices.push_back({.position = area.getMin() + current * area.getSize(), .uv = current});
        }

        if ((currentSide < 0.0F) != (nextSide < 0.0F) && currentSide != nextSide) {
            const math::Vec2 cut = math::Vec2::lerp(current, next, currentSide / (currentSide - nextSide));
            vertices.push_back({.position = area.getMin() + cut * area.getSize(), .uv = cut});
        }
    }

    if (vertices.size() < 3) {
        return;
    }

    for (std::uint32_t corner = 2; corner < vertices.size(); ++corner) {
        indices.insert(indices.end(), {0U, corner - 1U, corner});
    }

    // The captured scene reaches the edges of the screen, so its pieces keep hard edges.
    renderer.drawMesh(texture, vertices, indices, {.order = kCapturedOrder, .fadeEdges = false});
}

// Tiles turn off in random order, or shrink in a wave that crosses the screen toward the direction.
void SceneTransition2D::drawGrid(Renderer2D& renderer, const math::Rect2D& area, const graphics::Texture& texture, float progress, bool wave) {
    const int columns = kTileColumns;
    const int rows = std::max(1, static_cast<int>(std::lround(static_cast<float>(columns) * area.height / area.width)));
    const math::Vec2 tile{1.0F / static_cast<float>(columns), 1.0F / static_cast<float>(rows)};
    const math::Vec2 normal = getSteps(options.direction).getNormalized();
    const float low = std::min(0.0F, normal.x) + std::min(0.0F, normal.y);
    const float span = std::abs(normal.x) + std::abs(normal.y);

    pieces.clear();
    for (int row = 0; row < rows; ++row) {
        for (int column = 0; column < columns; ++column) {
            const math::Rect2D part{static_cast<float>(column) * tile.x, static_cast<float>(row) * tile.y, tile.x, tile.y};
            float scale = 1.0F;
            if (wave) {
                const float place = (math::Vec2::dot(part.getCenter(), normal) - low) / span;
                scale = 1.0F - math::Math::saturate((progress - place * 0.65F) / 0.35F);
            } else if (getHash(row * columns + column) < progress) {
                scale = 0.0F;
            }

            if (scale <= 0.0F) {
                continue;
            }

            const math::Vec2 center = area.getMin() + part.getCenter() * area.getSize();
            pieces.push_back({.position = center, .size = part.getSize() * area.getSize() * scale, .source = getSource(texture, part)});
        }
    }

    renderer.drawBatch(texture, pieces, {.order = kCapturedOrder});
}

// The outgoing strips leave in alternating directions and the incoming strips come back the same way.
void SceneTransition2D::drawSplit(Renderer2D& renderer, const math::Rect2D& area, const Frames& frames, float progress, bool columns) {
    const bool before = progress < 0.5F;
    const graphics::Texture& texture = before ? frames.outgoing.getTexture() : frames.incoming.getTexture();
    const float travel = before ? progress * 2.0F : 2.0F - progress * 2.0F;
    const math::Vec2 steps = getSteps(options.direction);
    const float first = (columns ? steps.y : steps.x) < 0.0F ? -1.0F : 1.0F;

    pieces.clear();
    for (int index = 0; index < kSplits; ++index) {
        const float start = static_cast<float>(index) / static_cast<float>(kSplits);
        const float length = 1.0F / static_cast<float>(kSplits);
        const math::Rect2D part = columns ? math::Rect2D{start, 0.0F, length, 1.0F} : math::Rect2D{0.0F, start, 1.0F, length};
        const float sign = index % 2 == 0 ? first : -first;
        const math::Vec2 shift = columns ? math::Vec2{0.0F, sign * travel * area.height} : math::Vec2{sign * travel * area.width, 0.0F};
        pieces.push_back({.position = area.getMin() + part.getMin() * area.getSize() + shift, .size = part.getSize() * area.getSize(), .source = getSource(texture, part), .pivot = {}});
    }

    renderer.drawRect(area, options.color);
    renderer.drawBatch(texture, pieces, {.order = kCapturedOrder});
}

// A quarter to shrink the outgoing scene, a quarter for it to jump out, a quarter for the incoming scene to jump in and a quarter to grow it.
void SceneTransition2D::drawJump(Renderer2D& renderer, const math::Rect2D& area, const Frames& frames, float progress) const {
    const bool before = progress < 0.5F;
    const graphics::Texture& texture = before ? frames.outgoing.getTexture() : frames.incoming.getTexture();
    renderer.drawRect(area, options.color);
    drawImage(renderer, texture, getPlace(area, getJumpPlace(progress)));
}

math::Rect2D SceneTransition2D::getJumpPlace(float progress) const noexcept {
    const float phase = std::clamp(progress * 4.0F, 0.0F, 4.0F);
    float scale = 0.5F;
    float travel = 0.0F;
    if (phase < 1.0F) {
        scale = 1.0F - phase * 0.5F;
    } else if (phase < 2.0F) {
        travel = phase - 1.0F;
    } else if (phase < 3.0F) {
        travel = phase - 3.0F;
    } else {
        scale = 0.5F + (phase - 3.0F) * 0.5F;
    }

    const float hop = std::abs(std::sin(travel * math::Math::kTau)) * 0.25F;
    return math::Rect2D::fromCenter(math::Vec2{0.5F, 0.5F - hop} + getSteps(options.direction) * travel, {scale, scale});
}

math::Rect2D SceneTransition2D::getPassed(math::Vec2 steps, float progress) noexcept {
    if (steps.x != 0.0F) {
        return {steps.x < 0.0F ? 1.0F - progress : 0.0F, 0.0F, progress, 1.0F};
    }

    return {0.0F, steps.y < 0.0F ? 1.0F - progress : 0.0F, 1.0F, progress};
}

math::Rect2D SceneTransition2D::getAhead(math::Vec2 steps, float progress) noexcept {
    return getPassed(-steps, 1.0F - progress);
}

// A native view lies over both images, so the one of a scene that another scene comes over shows only through the part that is still free of it, and hides where that part is no rectangle.
std::optional<core::TransitionEffect::Placement> SceneTransition2D::getPlacement(Image image, float progress) const {
    const bool outgoing = image == Image::Outgoing;
    const bool alone = outgoing == (progress < 0.5F);
    const float part = math::Math::saturate(progress);
    const math::Vec2 steps = getSteps(options.direction);
    const bool straight = steps.x == 0.0F || steps.y == 0.0F;
    const math::Rect2D whole{0.0F, 0.0F, 1.0F, 1.0F};

    switch (kind) {
    case Kind::Fade:
        return alone ? std::optional(Placement{.opacity = 1.0F - options.color.a * (outgoing ? part : 1.0F - part) * 2.0F}) : std::nullopt;
    case Kind::CrossFade:
        return Placement{.opacity = outgoing ? 1.0F - part : part};
    case Kind::MoveIn:
    case Kind::SlideIn: {
        if (!outgoing) {
            return Placement{.area = whole.translated(-steps * (1.0F - progress))};
        }

        if (!straight) {
            return std::nullopt;
        }

        const bool slides = kind == Kind::SlideIn;
        return Placement{.area = slides ? whole.translated(steps * progress / 3.0F) : whole, .shown = getAhead(steps, part), .opacity = slides ? 1.0F - 0.5F * part : 1.0F};
    }
    case Kind::Push:
        return Placement{.area = whole.translated(outgoing ? steps * progress : -steps * (1.0F - progress))};
    case Kind::ShrinkGrow:
        return outgoing || progress <= 0.0F ? std::nullopt : std::optional(Placement{.area = {(1.0F - progress) / 3.0F, (1.0F - progress) * 0.5F, progress, progress}});
    case Kind::JumpZoom:
        return alone ? std::optional(Placement{.area = getJumpPlace(progress)}) : std::nullopt;
    case Kind::Wipe:
        return straight ? std::optional(Placement{.shown = outgoing ? getAhead(steps, part) : getPassed(steps, part)}) : std::nullopt;
    case Kind::InOut:
        return outgoing ? std::nullopt : std::optional(Placement{.shown = math::Rect2D::fromCenter({0.5F, 0.5F}, {part, part})});
    case Kind::OutIn:
        return outgoing ? std::optional(Placement{.shown = math::Rect2D::fromCenter({0.5F, 0.5F}, {1.0F - part, 1.0F - part})}) : std::nullopt;
    case Kind::FlipX:
    case Kind::FlipY:
    case Kind::ZoomFlip:
    case Kind::RotoZoom:
    case Kind::SplitColumns:
    case Kind::SplitRows:
    case Kind::TurnOffTiles:
    case Kind::FadeTiles:
    case Kind::PageTurn:
    case Kind::RadialClockwise:
    case Kind::RadialCounterclockwise:
    case Kind::Iris:
    case Kind::Dissolve:
    case Kind::Pixelate:
        break;
    }

    return std::nullopt;
}

void SceneTransition2D::drawMotion(Renderer2D& renderer, const math::Rect2D& area, const Frames& frames, float progress) const {
    const math::Vec2 travel = getSteps(options.direction) * area.getSize();
    const math::Rect2D incoming = area.translated(-travel * (1.0F - progress));

    if (kind == Kind::MoveIn) {
        drawImage(renderer, frames.outgoing.getTexture(), area);
    } else if (kind == Kind::SlideIn) {
        const float shade = 1.0F - 0.5F * progress;
        drawImage(renderer, frames.outgoing.getTexture(), area.translated(travel * progress / 3.0F), math::Color{shade, shade, shade, 1.0F});
    } else {
        drawImage(renderer, frames.outgoing.getTexture(), area.translated(travel * progress));
    }

    drawImage(renderer, frames.incoming.getTexture(), incoming);
}

// Every pattern reads only its own settings, so the blend carries all of them sized to the image.
void SceneTransition2D::drawBlend(Renderer2D& renderer, const math::Rect2D& area, const Frames& frames, float progress, ImageBlend2D::Pattern pattern) const {
    const auto height = static_cast<float>(frames.outgoing.getHeight());
    renderer.drawImageBlend(
        {
            .pattern = pattern,
            .from = frames.outgoing.getTexture(),
            .to = frames.incoming.getTexture(),
            .area = area,
            .progress = progress,
            .cellSize = std::max(1.0F, height / 360.0F),
            .blockSize = std::max(4.0F, height / 12.0F),
            .color = options.color,
            .reversed = kind == Kind::RadialCounterclockwise,
            .angle = getSteps(options.direction).getAngle(),
        },
        kCapturedOrder);
}

} // namespace haylen::graphics2d
