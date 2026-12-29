#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "haylen/2d/animation/AtlasBuilder2D.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/2d/graphics/Glass2D.hpp"
#include "haylen/2d/graphics/Material2D.hpp"
#include "haylen/2d/graphics/Path2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SpriteData2D.hpp"
#include "haylen/2d/graphics/SpriteInstance2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuAlgorithms.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/FontFace.hpp"
#include "haylen/text/FontFormat.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/KeyframeEffect.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/RichTextRegistry.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "haylen/text/Typesetter.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Placement.hpp"
#include "haylen/ui/Ui.hpp"
#include "support/BenchmarkApp.hpp"
#include "support/BenchmarkFrames.hpp"
#include "support/BenchmarkGpu.hpp"
#include "support/BenchmarkProgram.hpp"
#include "support/BenchmarkTable.hpp"

namespace haylen::bench {

// Times whole engine frames that draw sprites, shapes, paths, text, rich text, a screen of interface components and the algorithms over buffers on the headless platform, through its null device or offscreen through the device that `--graphics-api` names, with the columns of `BenchmarkFrames`, and the packing of the frames of an atlas.
class Render2DBenchmark final {
  public:
    static int run(BenchmarkGpu& gpu) {
        BenchmarkApp app(std::filesystem::temp_directory_path() / "haylen-render2d-benchmark");
        gpu.install(app.getDevice());
        std::map<std::string, std::vector<std::uint8_t>> files;
        files.emplace("haylen.json", bytes(R"({"name": "Render Benchmark", "identifier": "com.haylen.app.renderbenchmark", "design": {"width": 1920, "height": 1080}})"));
        files.emplace("source/main.lua", std::vector<std::uint8_t>{});
        const auto package = std::make_shared<io::MemoryPackage>("render-benchmark", std::move(files));
        core::Engine& engine = app.play(package, [] { return std::make_unique<lua::Application>(); });

        gpu.printDevice(engine);
        BenchmarkTable::printTitles("Scene", BenchmarkFrames::kColumns);
        BenchmarkFrames frames(engine, gpu);
        measureSprites(engine, frames);
        measureLayers(engine, frames);
        measureOverdraw(engine, frames);
        measureShapes(frames);
        measureGlass(frames);
        measurePaths(frames);
        measureText(engine, frames);
        measureRichText(engine, frames);
        measureInterface(engine, frames);
        measureAlgorithms(engine, frames);
        measurePacking();
        const bool failed = engine.getError() != nullptr;
        engine.stop();
        return failed ? 1 : 0;
    }

  private:
    // The packings that warm the packing up before the ones that the row times.
    static constexpr int kPackingWarmups = 5;
    static constexpr int kPackingRuns = 30;

    // The numbers that the algorithms over buffers work on, and the cells that they lie in.
    static constexpr std::size_t kNumbers = std::size_t{1} << 20U;
    static constexpr std::size_t kCells = 65536;

    // The sprites of 120 units, 16 across and 9 down, that cover the screen once.
    static constexpr std::size_t kLayerSprites = 144;

    // A face whose letters are strokes across and down, each a contour of its own, with the lines and the size that a Chinese character has on average.
    class StrokeFace final : public text::FontFace {
      public:
        static constexpr char32_t kFirst = U'\u4E00';
        static constexpr std::uint32_t kLetters = 500;

        [[nodiscard]] Metrics getMetrics() const override {
            return {.unitsPerEm = 1000, .glyphCount = kLetters + 1, .ascender = 880, .descender = -120, .lineGap = 0};
        }
        [[nodiscard]] std::uint32_t findGlyph(char32_t codePoint) const override {
            return codePoint >= kFirst && codePoint < kFirst + kLetters ? static_cast<std::uint32_t>(codePoint - kFirst) + 1U : 0U;
        }
        [[nodiscard]] Glyph measure(std::uint32_t) const override {
            return {.advance = 1000, .left = 50, .bottom = -80, .right = 950, .top = 820, .colored = false};
        }
        void drawOutline(std::uint32_t glyph, Pen& pen) const override {
            const auto shift = static_cast<float>(glyph % 7U) * 5.0F;
            for (int stroke = 0; stroke < 9; ++stroke) {
                const float place = static_cast<float>(stroke) * 95.0F;
                drawStroke(pen, {50.0F, place - 80.0F + shift}, {950.0F, place - 30.0F + shift});
                drawStroke(pen, {50.0F + place + shift, -80.0F}, {100.0F + place + shift, 820.0F});
            }
        }
        void paint(std::uint32_t, int, int, std::span<std::uint8_t>) const override {}

      private:
        static void drawStroke(Pen& pen, math::Vec2 least, math::Vec2 most) {
            pen.moveTo(least);
            pen.lineTo({least.x, most.y});
            pen.lineTo(most);
            pen.lineTo({most.x, least.y});
        }
    };

    [[nodiscard]] static std::vector<std::uint8_t> bytes(std::string_view text) {
        return {text.begin(), text.end()};
    }

    // Ten thousand sprites in runs of one texture each, as an atlas per layer draws them, then the same sprites alternating textures, which breaks every batch.
    static void measureSprites(core::Engine& engine, BenchmarkFrames& frames) {
        std::array<graphics::Texture, 4> textures;
        for (std::size_t index = 0; index < textures.size(); ++index) {
            textures[index] = engine.getGraphics().createTexture(graphics::Image(32, 32, math::Color{0.25F * static_cast<float>(index + 1), 0.5F, 0.8F, 1.0F}));
        }

        const graphics2d::Camera2D camera;
        for (const bool alternate : {false, true}) {
            // clang-format off
            frames.measure(alternate ? "Sprites, 10000 alternating 4 textures" : "Sprites, 10000 in runs of 4 textures", [&textures, &camera, alternate](core::Engine& current) {
                graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
                renderer.beginWorld(camera);

                for (int index = 0; index < 10000; ++index) {
                    const std::size_t texture = alternate ? static_cast<std::size_t>(index) % textures.size() : static_cast<std::size_t>(index) / 2500;
                    renderer.draw({.texture = textures[texture], .position = {static_cast<float>(index % 100) * 19.0F - 950.0F, static_cast<float>(index / 100) * 10.0F - 500.0F}, .size = {16.0F, 16.0F}, .rotation = static_cast<float>(index) * 0.01F});
                }
            });
            // clang-format on
        }

        // The same alternating sprites cut from one atlas that packs the four images at run time.
        animation2d::AtlasBuilder2D builder;
        for (std::size_t index = 0; index < textures.size(); ++index) {
            builder.add(std::to_string(index), std::make_shared<graphics::Image>(32, 32, math::Color{0.25F * static_cast<float>(index + 1), 0.5F, 0.8F, 1.0F}));
        }

        animation2d::AtlasBuilder2D::Packed packed = builder.pack({});
        graphics::Texture image = engine.getGraphics().createTexture(packed.image);
        const animation2d::SpriteAtlas2D atlas = animation2d::AtlasBuilder2D::finish(std::move(packed), image);
        // clang-format off
        frames.measure("Sprites, 10000 alternating 4 atlas frames", [&atlas, &camera](core::Engine& current) {
            graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginWorld(camera);

            for (int index = 0; index < 10000; ++index) {
                const math::Rect2D source = atlas.getFrame(atlas.getFrameNames()[static_cast<std::size_t>(index) % 4]).source;
                renderer.draw({.texture = atlas.getTexture(), .source = source, .position = {static_cast<float>(index % 100) * 19.0F - 950.0F, static_cast<float>(index / 100) * 10.0F - 500.0F}, .size = {16.0F, 16.0F}, .rotation = static_cast<float>(index) * 0.01F});
            }
        });
        // clang-format on
    }

    // Eight layers of half transparent sprites that each cover the whole screen, in one batch of one, two, four and eight textures, from two of eight textures, which the program of eight draws, and from two textures through a material, so the time of the GPU shows what the textures that a batch could read cost in every pixel. The first batch comes with the time of its first frame, which makes its pipelines.
    static void measureLayers(core::Engine& engine, BenchmarkFrames& frames) {
        struct Layers {
            std::string_view name;
            std::size_t held;
            std::size_t used;
            bool shaded;
        };

        static constexpr std::array<Layers, 6> kRows{{
            {"Layers, 8 full screens from 2 textures", 2, 2, false},
            {"Layers, 8 full screens from 1 texture", 1, 1, false},
            {"Layers, 8 full screens from 4 textures", 4, 4, false},
            {"Layers, 8 full screens from 8 textures", 8, 8, false},
            {"Layers, 8 full screens from 2 of 8 textures", 8, 2, false},
            {"Layers, 8 full screens from 2 textures, material", 2, 2, true},
        }};
        std::vector<graphics::Texture> textures;
        for (std::size_t index = 0; index < graphics2d::SpriteData2D::kMaxTextures; ++index) {
            textures.push_back(engine.getGraphics().createTexture(graphics::Image(128, 128, math::Color{0.125F * static_cast<float>(index + 1), 0.5F, 0.8F, 1.0F})));
        }

        graphics2d::Material2D material(graphics::Shader::parse(core::EmbeddedFiles::getBenchmarkLayerShader(), "benchmark-layer"));
        material.set("tint", math::Color{0.9F, 1.0F, 0.8F, 1.0F});

        const graphics2d::Camera2D camera;
        for (const Layers& row : kRows) {
            std::vector<graphics2d::SpriteInstance2D> sprites(kLayerSprites * 8);
            std::vector<graphics2d::SpriteData2D> data(sprites.size());
            for (std::size_t index = 0; index < sprites.size(); ++index) {
                const std::size_t place = index % kLayerSprites;
                sprites[index] = {.position = {static_cast<float>(place % 16) * 120.0F - 900.0F, static_cast<float>(place / 16) * 120.0F - 480.0F}, .size = {120.0F, 120.0F}, .color = {1.0F, 1.0F, 1.0F, 0.5F}};
                data[index].texture = static_cast<std::uint8_t>(index % row.used);
            }

            graphics2d::DrawOrder2D order;
            if (row.shaded) {
                order.material = material;
            }

            const std::span<const graphics::Texture> held = std::span(textures).first(row.held);
            std::vector<std::chrono::steady_clock::time_point> starts;
            // clang-format off
            frames.measure(row.name, [&camera, &sprites, &data, &order, &starts, held](core::Engine& current) {
                if (starts.size() < 2) {
                    starts.push_back(std::chrono::steady_clock::now());
                }

                graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
                renderer.beginWorld(camera);
                renderer.drawBatch(held, sprites, data, {.order = order});
            });
            // clang-format on
            if (&row == &kRows.front() && starts.size() == 2) {
                BenchmarkTable::printValue("Their first frame, ms", std::format("{:.1f}", std::chrono::duration<double, std::milli>(starts[1] - starts[0]).count()));
            }
        }
    }

    // Draws 400 gems of 256 pixels that overlap across the screen, from an atlas that draws their rectangles and from one that traced their outlines, so the time of the GPU shows the fill that the transparent corners cost.
    static void measureOverdraw(core::Engine& engine, BenchmarkFrames& frames) {
        auto gem = std::make_shared<graphics::Image>(256, 256);
        for (int row = 0; row < 256; ++row) {
            const int half = row < 128 ? row + 1 : 256 - row;
            gem->fill({128 - half, row, half * 2, 1}, math::Color::white());
        }

        const graphics2d::Camera2D camera;
        for (const std::size_t corners : {std::size_t{0}, std::size_t{8}}) {
            animation2d::AtlasBuilder2D builder;
            builder.add("gem", gem);
            animation2d::AtlasBuilder2D::Packed packed = builder.pack({.outlineCorners = corners});
            graphics::Texture image = engine.getGraphics().createTexture(packed.image);
            const auto atlas = std::make_shared<const animation2d::SpriteAtlas2D>(animation2d::AtlasBuilder2D::finish(std::move(packed), image));
            const std::string_view name = corners == 0 ? "Overdraw, 400 gems of 256 pixels as rectangles" : "Overdraw, 400 gems of 256 pixels through outlines";
            // clang-format off
            frames.measure(name, [atlas, &camera](core::Engine& current) {
                graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
                renderer.beginWorld(camera);
                const animation2d::SpriteFrame2D& frame = atlas->getFrame("gem");
                for (int index = 0; index < 400; ++index) {
                    renderer.draw({.texture = atlas->getTexture(), .source = frame.source, .position = {static_cast<float>(index % 20) * 96.0F - 912.0F, static_cast<float>(index / 20) * 54.0F - 513.0F}, .color = {1.0F, 1.0F, 1.0F, 0.5F}, .outline = frame.outline});
                }
            });
            // clang-format on
        }
    }

    // The algorithms over a million random numbers of a storage buffer: the three sorts with a value for each key, the counting one over the cells of a grid, a scan and a compaction. Each frame copies the numbers into place first, since a sort leaves them in order.
    static void measureAlgorithms(core::Engine& engine, BenchmarkFrames& frames) {
        using graphics::Buffer;
        using graphics::GpuAlgorithms;
        graphics::Device& device = engine.getGraphics();
        if (const std::optional<std::string> refusal = GpuAlgorithms::getRefusal(device.getGpu().getCapabilities())) {
            std::puts(refusal->c_str());
            return;
        }

        std::vector<std::uint32_t> numbers(kNumbers);
        std::mt19937 random(48);
        std::ranges::generate(numbers, [&random] { return static_cast<std::uint32_t>(random() % kCells); });
        const std::span<const std::byte> data = std::as_bytes(std::span(numbers));
        const Buffer source = device.createBuffer(data, {.usage = {.storage = true, .copySource = true}, .label = "haylen-benchmark-numbers"});
        const Buffer::Options written{.usage = {.storage = true, .copyDestination = true}, .update = Buffer::Update::Dynamic, .label = "haylen-benchmark-keys"};
        const Buffer keys = device.createBuffer(data, written);
        const Buffer values = device.createBuffer(data, written);
        GpuAlgorithms& algorithms = engine.getFrameComposer().getAlgorithms();
        // clang-format off
        const auto sort = [&](const GpuAlgorithms::SortOptions& options) {
            device.copyBuffer(source, 0, keys, 0, data.size());
            algorithms.sort(keys, options);
        };
        // clang-format on

        frames.measure("Radix sort, 1048576 keys", [&](core::Engine&) { sort({.values = values}); });
        frames.measure("Bitonic sort, 1048576 keys", [&](core::Engine&) { sort({.values = values, .method = GpuAlgorithms::SortMethod::Bitonic}); });
        frames.measure("Counting sort, 1048576 keys in 65536 cells", [&](core::Engine&) { sort({.values = values, .method = GpuAlgorithms::SortMethod::Counting, .keyCount = kCells}); });
        frames.measure("Scan, 1048576 numbers", [&](core::Engine&) { algorithms.scan(source, {.target = keys}); });
        frames.measure("Compaction, 1048576 numbers", [&](core::Engine&) { algorithms.compact(source, keys, {}); });
    }

    // Packs 400 images of 8 to 72 pixels a side, trimmed, padded and extruded, as a game packs its art when it starts. The packing repeats after a few runs that warm it up, as the frames of the other rows do, so its time is that of the packing and not of the state that the rows before left the processor in, which a single run of a few milliseconds takes in.
    static void measurePacking() {
        animation2d::AtlasBuilder2D builder;
        for (int index = 0; index < 400; ++index) {
            const int width = 8 + (index * 37) % 65;
            const int height = 8 + (index * 53) % 65;
            auto image = std::make_shared<graphics::Image>(width, height);
            image->fill({1, 1, width - 2, height - 2}, math::Color::white());
            builder.add(std::to_string(index), std::move(image));
        }

        const animation2d::AtlasBuilder2D::Options options{.texture = {.filter = graphics::Texture::Filter::Linear}};
        for (int run = 0; run < kPackingWarmups; ++run) {
            static_cast<void>(builder.pack(options));
        }

        BenchmarkTable::measureCold("Packing 400 images into a linear atlas", kPackingRuns, [&builder, &options] { static_cast<void>(builder.pack(options)); });
        const animation2d::AtlasBuilder2D::Packed packed = builder.pack(options);
        BenchmarkTable::printValue("Size of the atlas in pixels", std::format("{} by {}", packed.image.getWidth(), packed.image.getHeight()));
    }

    static void measureShapes(BenchmarkFrames& frames) {
        // clang-format off
        frames.measure("Shapes, 3000 circles, panels and lines", [](core::Engine& current) {
            graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginScreen();

            for (int index = 0; index < 1000; ++index) {
                const math::Vec2 place{static_cast<float>(index % 40) * 48.0F, static_cast<float>(index / 40) * 42.0F};
                renderer.drawCircle(place + math::Vec2{12.0F, 12.0F}, 10.0F, math::Color{0.9F, 0.4F, 0.2F, 1.0F});
                renderer.drawShape({.bounds = {place.x + 24.0F, place.y, 20.0F, 20.0F}, .radii = {4.0F, 4.0F, 4.0F, 4.0F}, .color = math::Color{0.2F, 0.3F, 0.5F, 1.0F}, .borderWidth = 1.0F, .borderColor = math::Color::white()});
                renderer.drawLine(place + math::Vec2{0.0F, 30.0F}, place + math::Vec2{44.0F, 36.0F}, 2.0F, math::Color{0.6F, 0.9F, 0.6F, 1.0F});
            }
        });
        // clang-format on
    }

    // A screen of circles under a bar, a card and a sheet of glass, and the same screen without the glass, so the difference is what the glass costs: the copy of the screen and the passes of each glass over its own region.
    static void measureGlass(BenchmarkFrames& frames) {
        for (const bool glass : {false, true}) {
            // clang-format off
            frames.measure(glass ? "Glass, a bar, a card and a sheet over shapes" : "Glass, the same shapes without the glass", [glass](core::Engine& current) {
                graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
                renderer.beginScreen();
                for (int index = 0; index < 400; ++index) {
                    const math::Vec2 place{static_cast<float>(index % 20) * 96.0F + 48.0F, static_cast<float>(index / 20) * 54.0F + 27.0F};
                    renderer.drawCircle(place, 22.0F, math::Color{0.9F, 0.5F, 0.2F + static_cast<float>(index % 5) * 0.15F, 1.0F});
                }

                if (!glass) {
                    return;
                }

                const graphics2d::Glass2D look{.blur = 24.0F, .saturation = 1.6F, .tint = math::Color{1.0F, 1.0F, 1.0F, 0.2F}, .rim = 0.6F, .refraction = 12.0F};
                renderer.drawGlass({.bounds = {60.0F, 40.0F, 1800.0F, 140.0F}, .radii = {70.0F, 70.0F, 70.0F, 70.0F}}, look);
                renderer.drawGlass({.bounds = {660.0F, 300.0F, 600.0F, 360.0F}, .radii = {40.0F, 40.0F, 40.0F, 40.0F}}, look);
                renderer.drawGlass({.bounds = {0.0F, 680.0F, 1920.0F, 400.0F}, .radii = {40.0F, 40.0F, 0.0F, 0.0F}}, look);
            });
            // clang-format on
        }

        // One glass over the whole screen that only blurs, and one that also bends and lights the image along its edge, so the difference is what the band of the edge costs in every pixel.
        for (const bool edge : {false, true}) {
            // clang-format off
            frames.measure(edge ? "Glass, the whole screen with an edge" : "Glass, the whole screen", [edge](core::Engine& current) {
                graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
                renderer.beginScreen();
                renderer.drawRect({0.0F, 0.0F, 960.0F, 1080.0F}, math::Color{0.9F, 0.5F, 0.2F, 1.0F});
                renderer.drawGlass({.bounds = {0.0F, 0.0F, 1920.0F, 1080.0F}, .radii = {40.0F, 40.0F, 40.0F, 40.0F}}, {.blur = 24.0F, .rim = edge ? 0.6F : 0.0F, .refraction = edge ? 12.0F : 0.0F});
            });
            // clang-format on
        }
    }

    // Two hundred kept paths of curves, arcs and a hole, filled by the even-odd rule and stroked with round joins, and then one path whose commands change every frame, which tessellates every frame.
    static void measurePaths(BenchmarkFrames& frames) {
        std::vector<graphics2d::Path2D> paths(200);
        for (std::size_t index = 0; index < paths.size(); ++index) {
            graphics2d::Path2D& path = paths[index];
            const float bend = 10.0F + static_cast<float>(index % 7) * 4.0F;
            path.moveTo({0.0F, -40.0F});
            path.cubicTo({bend + 30.0F, -40.0F}, {40.0F, -bend}, {40.0F, 0.0F});
            path.quadraticTo({40.0F, 40.0F}, {0.0F, 40.0F});
            path.arc({0.0F, 0.0F}, 40.0F, math::Math::kHalfPi, math::Math::kPi);
            path.close();
            path.arc({0.0F, 0.0F}, 12.0F + bend * 0.5F, 0.0F, math::Math::kTau);
            path.close();
        }

        // clang-format off
        frames.measure("Paths, 200 kept, filled and stroked", [&paths](core::Engine& current) {
            graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginScreen();

            for (std::size_t index = 0; index < paths.size(); ++index) {
                const math::Transform2D place = math::Transform2D::compose({static_cast<float>(index % 20) * 92.0F + 50.0F, static_cast<float>(index / 20) * 100.0F + 60.0F}, 0.0F, {1.0F, 1.0F});
                renderer.fillPath(paths[index], {.color = math::Color{0.3F, 0.5F, 0.9F, 1.0F}, .rule = math::Polygon2D::FillRule::EvenOdd}, {.transform = place});
                renderer.strokePath(paths[index], {.width = 3.0F, .color = math::Color::white(), .join = graphics2d::Stroke2D::Join::Round}, {.transform = place});
            }
        });
        // clang-format on

        float zoomed = 0.0F;
        // clang-format off
        frames.measure("Paths, 200 filled under a camera that zooms", [&paths, &zoomed](core::Engine& current) {
            zoomed += 1.0F / 60.0F;
            graphics2d::Camera2D camera;
            const float zoom = 1.0F + 0.5F * std::sin(zoomed);
            camera.setZoom({zoom, zoom});
            graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginWorld(camera);

            for (std::size_t index = 0; index < paths.size(); ++index) {
                const math::Transform2D place = math::Transform2D::compose({static_cast<float>(index % 20) * 92.0F - 910.0F, static_cast<float>(index / 20) * 100.0F - 480.0F}, 0.0F, {1.0F, 1.0F});
                renderer.fillPath(paths[index], {.color = math::Color{0.3F, 0.5F, 0.9F, 1.0F}, .rule = math::Polygon2D::FillRule::EvenOdd}, {.transform = place});
            }
        });
        // clang-format on

        graphics2d::Path2D wave;
        float time = 0.0F;
        // clang-format off
        frames.measure("Paths, 1 changing every frame", [&wave, &time](core::Engine& current) {
            time += 1.0F / 60.0F;
            wave.clear();
            wave.moveTo({100.0F, 540.0F});

            for (int step = 0; step < 16; ++step) {
                const float x = 100.0F + static_cast<float>(step) * 110.0F;
                wave.quadraticTo({x + 55.0F, 540.0F + std::sin(time * 3.0F + static_cast<float>(step)) * 200.0F}, {x + 110.0F, 540.0F});
            }

            wave.lineTo({1860.0F, 1000.0F});
            wave.lineTo({100.0F, 1000.0F});
            wave.close();
            graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginScreen();
            renderer.fillPath(wave, {.color = math::Color{0.2F, 0.7F, 0.5F, 1.0F}});
            renderer.strokePath(wave, {.width = 4.0F, .color = math::Color::white(), .join = graphics2d::Stroke2D::Join::Round});
        });
        // clang-format on
    }

    // Labels that stay find their layouts in the cache of the font, and labels whose numbers change every frame lay out every frame.
    static void measureText(core::Engine& engine, BenchmarkFrames& frames) {
        std::vector<std::string> labels;
        for (int index = 0; index < 200; ++index) {
            labels.push_back(std::format("Label number {} of the screen", index + 1));
        }

        // clang-format off
        frames.measure("Text, 200 labels that stay", [&labels](core::Engine& current) {
            graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginScreen();

            for (std::size_t index = 0; index < labels.size(); ++index) {
                renderer.drawText(*current.getService<text::FontLibrary>().getDefaultFont(), labels[index], {static_cast<float>(index % 5) * 380.0F, static_cast<float>(index / 5) * 26.0F}, {.size = 20.0F});
            }
        });
        std::string changing;
        frames.measure("Text, 200 labels that change every frame", [&changing](core::Engine& current) {
            graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginScreen();

            for (int index = 0; index < 200; ++index) {
                changing.clear();
                std::format_to(std::back_inserter(changing), "Score {} of player {}", current.getClock().getFrameIndex() * 7 + static_cast<std::uint64_t>(index), index);
                renderer.drawText(*current.getService<text::FontLibrary>().getDefaultFont(), changing, {static_cast<float>(index % 5) * 380.0F, static_cast<float>(index / 5) * 26.0F}, {.size = 20.0F});
            }
        });

        // Every frame draws a character that the font has not drawn before, as text that shows new characters does, so its atlas sends the GPU the region of one glyph.
        const std::span<const std::uint8_t> data = core::EmbeddedFiles::getDefaultFont();
        const std::shared_ptr<text::Typesetter>& typesetter = engine.getService<text::FontLibrary>().getTypesetter();
        text::TrueTypeFont font(engine.getGraphics(), {.bytes = std::vector<std::uint8_t>(data.begin(), data.end())}, {}, typesetter);
        char32_t next = U'!';
        std::string character;
        frames.measure("Text, a new glyph every frame", [&font, &next, &character](core::Engine& current) {
            while (next < U'\U0000FFFF' && !font.hasGlyph(next)) {
                ++next;
            }

            character.clear();
            core::Utf8::append(character, next++);
            graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginScreen();
            renderer.drawText(font, character, {20.0F, 20.0F}, {.size = 32.0F});
        });

        // Every frame opens a page of characters that its font has not drawn before, as a chapter of a book in Chinese does, whose glyphs take their first pictures in that frame.
        std::string page;
        for (std::uint32_t index = 0; index < StrokeFace::kLetters; ++index) {
            core::Utf8::append(page, StrokeFace::kFirst + index);
        }

        const auto face = std::make_shared<const StrokeFace>();
        std::unique_ptr<text::TrueTypeFont> chapter;
        frames.measure("Text, 500 new glyphs of many strokes every frame", [&typesetter, &page, &face, &chapter](core::Engine& current) {
            chapter = std::make_unique<text::TrueTypeFont>(current.getGraphics(), text::FontFormat::Decoded{.bytes = {}, .face = face}, text::TrueTypeFont::Options{}, typesetter);
            graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginScreen();
            renderer.drawText(*chapter, page, {20.0F, 20.0F}, {.size = 48.0F, .maxWidth = 1880.0F});
        });
        // clang-format on
    }

    // Blocks of markup with colors, styles and an effect that moves every character every frame.
    static void measureRichText(core::Engine& engine, BenchmarkFrames& frames) {
        const std::shared_ptr<text::RichTextRegistry> registry = engine.getService<text::TextPlugin>().getRegistry();
        measureBlocks(engine, frames, "Rich text, 20 blocks with a wave", "A [b]bold[/b] word, a [color=#ff8040]colored[/color] one, [i]italics[/i] and a [wave]wave that moves[/wave] in a block that wraps its lines.");

        const text::KeyframeEffect hop({.keys = {{.time = 0.0F}, {.time = 0.25F, .offset = {0.0F, -8.0F}}, {.time = 0.5F}, {.time = 1.0F}}, .stagger = 0.05F});
        const core::Connection hopping = registry->addEffect("hop", [hop](const text::Effect::Run& run, const text::Effect::Parameters& parameters) { hop.apply(run, parameters); });
        measureBlocks(engine, frames, "Rich text, 20 blocks hopping by keys", "[hop]A [b]bold[/b] word, a [color=#ff8040]colored[/color] one, [i]italics[/i] and letters that hop in a block that wraps its lines.[/hop]");
    }

    // Draws 20 blocks of the markup every frame, each moved forward by the time of a frame.
    static void measureBlocks(core::Engine& engine, BenchmarkFrames& frames, std::string_view name, const std::string& markup) {
        const std::shared_ptr<text::RichTextRegistry> registry = engine.getService<text::TextPlugin>().getRegistry();
        std::vector<std::unique_ptr<text::RichText>> blocks;
        for (int index = 0; index < 20; ++index) {
            blocks.push_back(std::make_unique<text::RichText>(markup, text::RichTextOptions{.family = engine.getService<text::FontLibrary>().getDefaultFamily(), .size = 22.0F, .maxWidth = 420.0F}, registry));
        }

        // clang-format off
        frames.measure(name, [&blocks](core::Engine& current) {
            graphics2d::Renderer2D& renderer = current.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginScreen();

            for (std::size_t index = 0; index < blocks.size(); ++index) {
                blocks[index]->update(static_cast<float>(BenchmarkFrames::kFrameSeconds));
                renderer.drawRichText(*blocks[index], {static_cast<float>(index % 4) * 460.0F, static_cast<float>(index / 4) * 200.0F});
            }
        });
        // clang-format on
    }

    // A settings screen with a component of every common kind.
    static void measureInterface(core::Engine& engine, BenchmarkFrames& frames) {
        auto& plugin = engine.getService<ui::Ui>();
        // clang-format off
        const std::shared_ptr<ui::Gui> gui = plugin.createGui(core::Json::parse(R"({"kind": "scroll", "children": [{"kind": "column", "padding": 20, "gap": 8, "children": [
            {"kind": "pageHeader", "title": "Settings of the whole app", "caption": "Everything that the app lets you change"},
            {"kind": "label", "text": "A label that wraps its text over the lines it needs to show it all"},
            {"kind": "row", "gap": 8, "children": [{"kind": "button", "text": "Accept everything"}, {"kind": "button", "text": "Cancel"}, {"kind": "chip", "text": "Filter chip"}, {"kind": "badge", "text": "12"}]},
            {"kind": "panel", "children": [{"kind": "slider", "value": 0.4}, {"kind": "rangeSlider", "low": 0.2, "high": 0.6}, {"kind": "progress", "value": 0.3, "text": "Downloading the new levels"}]},
            {"kind": "toggle", "text": "Music and sound effects", "checked": true}, {"kind": "checkbox", "text": "Show the hints of every level", "checked": true},
            {"kind": "textField", "value": "Typed text in the field", "placeholder": "Name"}, {"kind": "numberField", "value": 42}, {"kind": "stepper", "value": 3},
            {"kind": "combo", "items": [{"id": "a", "text": "Alpha channel"}, {"id": "b", "text": "Beta"}], "selected": "a"},
            {"kind": "segmentedControl", "items": [{"id": "a", "text": "Alpha"}, {"id": "b", "text": "Beta"}, {"id": "c", "text": "Gamma"}], "selected": "a"},
            {"kind": "radioGroup", "items": [{"id": "a", "text": "Alpha channel only"}, {"id": "b", "text": "Beta"}], "selected": "a"},
            {"kind": "circularProgress", "value": 0.6, "text": "60%"},
            {"kind": "tabs", "items": [{"id": "a", "text": "General settings"}, {"id": "b", "text": "Audio"}], "selected": "a", "children": [{"kind": "label", "text": "Tab one"}, {"kind": "label", "text": "Tab two"}]},
            {"kind": "list", "items": [{"id": "a", "text": "First row of the list"}, {"id": "b", "text": "Second row of the list"}, {"id": "c", "text": "Third row of the list"}]},
            {"kind": "card", "children": [{"kind": "richText", "text": "Some [b]bold[/b] and [color=#ff0000]red[/color] text inside a card"}]},
            {"kind": "settingsRow", "label": "Volume of the music", "caption": "Applies to every scene", "children": [{"kind": "slider", "value": 0.5}]},
            {"kind": "alert", "title": "Heads up", "message": "Something needs your attention right now"},
            {"kind": "table", "columns": [{"text": "Name of the player"}, {"text": "Score"}], "rows": [{"id": "one", "cells": ["Player number one", "120"]}, {"id": "two", "cells": ["Player number two", "95"]}]},
            {"kind": "divider"}, {"kind": "statusIndicator", "text": "Online and ready", "tone": "success"}, {"kind": "avatar", "name": "Ana Lima"}
        ]}]})"), ui::Placement::Screen);
        // clang-format on
        plugin.mount(gui);
        frames.measure("Interface, a screen of 40 components", [](core::Engine&) {});
        plugin.unmount(*gui);
    }
};

int BenchmarkProgram::run(int argc, char** argv) {
    return BenchmarkGpu::run(argc, argv, &Render2DBenchmark::run);
}

} // namespace haylen::bench
