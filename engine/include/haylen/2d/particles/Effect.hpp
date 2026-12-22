#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/particles/EmitterConfig.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/EasingCurve.hpp"
#include "haylen/math/FloatRange.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::particles2d {

// A particle effect file holds the options of `particles2d.newEmitter` as JSON, with the files it names relative to the effect file, or a composite of several emitters under `emitters`, each its own options or another effect file. Colors use `#AARRGGBB` and ranges take a number or `[min, max]`. The `modules` of an emitter name the modules of plugins, which `resolveModules` finds once the file is read.
struct Effect {
    // The files an emitter of the effect names, which the loader turns into textures, in the shape of its sub-emitters.
    struct Files {
        std::string texture;
        std::string trailTexture;

        // The `filter` and `wrap` the file gives its textures.
        core::Json textureOptions = core::Json::object();
        std::vector<Files> subEmitters;
    };

    // One emitter of a composite effect, placed at its offset from the system and scaled with it.
    struct Part {
        std::string name;
        math::Vec2 offset{};
        float scale = 1.0F;
        EmitterConfig config;
        Files files{};
    };

    // Reads a file of the package by its path, for the effect files and images that a file names.
    using Reader = std::function<std::vector<std::uint8_t>(const std::string& path)>;

    // Finds the module of a plugin by its name, which throws for a name that no module holds.
    using ModuleFinder = std::function<EmitterConfig::Module(std::string_view name)>;

    // Hands out the texture of a path with the options the file gives it.
    using TextureMaker = std::function<graphics::Texture(const std::string& path, const core::Json& options)>;

    // An image the effect names with the options the file gives it.
    struct TextureFile {
        std::string path;
        core::Json options;
    };

    EmitterConfig config;
    Files files;
    std::vector<Part> parts;

    [[nodiscard]] bool isComposite() const noexcept {
        return !parts.empty();
    }

    // Reads the text of an effect file, whose path names the files it refers to and every mistake of its values, decoding the images of its shapes through the decoders.
    [[nodiscard]] static Effect parse(std::string_view text, std::string_view path, const Reader& read, const graphics::ImageDecoders& decoders);

    // Gives every emitter of the effect and of its sub-emitters the textures of the files they name.
    void applyTextures(const TextureMaker& make);

    // Gives every emitter of the effect and of its sub-emitters the modules that their names find.
    void resolveModules(const ModuleFinder& find);

    // Lists the images of the effect once each with their options, which the loader loads as textures.
    [[nodiscard]] std::vector<TextureFile> getTextureFiles() const;

  private:
    // What reading a file needs: the reader, the decoders of its images and the files being read, which tells an effect that refers to itself apart.
    struct Context {
        const Reader& read;
        const graphics::ImageDecoders& decoders;
        std::vector<std::string> reading;
    };

    static constexpr std::array<std::string_view, 7> kPartFields{"name", "effect", "offset", "scale", "delay", "layerOffset", "overrides"};
    static constexpr std::array<std::string_view, 8> kSubEmitterFields{"effect", "trigger", "count", "rate", "probability", "inheritVelocity", "inheritColor", "overrides"};

    static void readEmitter(const core::JsonReader& options, std::string_view path, std::span<const std::string_view> ignored, EmitterConfig& config, Files& files, Context& context);
    static void readKey(const std::string& key, const core::JsonReader& value, std::string_view path, EmitterConfig& config, Files& files, Context& context);
    static void readMotion(const std::string& key, const core::JsonReader& value, EmitterConfig& config);
    static void readLook(const std::string& key, const core::JsonReader& value, EmitterConfig& config);
    static void readShape(const std::string& key, const core::JsonReader& value, std::string_view path, EmitterConfig& config, Context& context);
    static void readOrder(const std::string& key, const core::JsonReader& value, EmitterConfig& config);
    [[nodiscard]] static bool isEmitterKey(std::string_view key) noexcept;

    // Reads a referenced effect file, applies the overrides on top of it and checks that the result has a texture.
    static void readReference(const core::JsonReader& entry, std::string_view path, EmitterConfig& config, Files& files, Context& context);
    static EmitterConfig::SubEmitter readSubEmitter(const core::JsonReader& entry, std::string_view path, Files& files, Context& context);
    static Part readPart(const core::JsonReader& entry, std::string_view path, Context& context);

    [[nodiscard]] static math::FloatRange readRange(const core::JsonReader& value);
    [[nodiscard]] static math::Rect2D readRect(const core::JsonReader& value);
    [[nodiscard]] static std::size_t readCount(const core::JsonReader& value);
    [[nodiscard]] static int readInt(const core::JsonReader& value);
    [[nodiscard]] static EmitterConfig::CountRange readCountRange(const core::JsonReader& value);
    [[nodiscard]] static std::vector<math::Color> readColors(const core::JsonReader& value);
    [[nodiscard]] static math::EasingCurve readCurve(const core::JsonReader& value);

    // Reads every item of a list with the reader of one item.
    template <typename Item, typename Read> [[nodiscard]] static std::vector<Item> readList(const core::JsonReader& value, Read read) {
        value.requireList();
        std::vector<Item> items;
        items.reserve(value.size());
        for (std::size_t index = 0; index < value.size(); ++index) {
            items.push_back(read(value.item(index)));
        }

        return items;
    }

    static void resolveModules(EmitterConfig& config, const ModuleFinder& find);
    static void applyTextures(EmitterConfig& config, const Files& files, const TextureMaker& make);
    static void collectTextures(const Files& files, std::vector<TextureFile>& found);
};

} // namespace haylen::particles2d
