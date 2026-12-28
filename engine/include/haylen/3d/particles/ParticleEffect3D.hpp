#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/MeshShape3D.hpp"
#include "haylen/assets/SharedAsset.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::particles3d {

// A particle effect file of 3D holds the options of `particles3d.newEmitter` as JSON, with the files it names relative to the effect file, or a composite of several emitters under `emitters`, each its own options or another effect file. Colors use `#AARRGGBB`, ranges take a number or `[min, max]`, a rotation takes `[x, y, z, w]` and a box `{"min", "max"}`. The `modules` of an emitter name the modules of plugins, which `resolveModules` finds once the file is read, and `applyAssets` gives the emitters what their files name.
struct ParticleEffect3D : assets::SharedAsset<ParticleEffect3D> {
    // A mesh of a glTF file by its place among the meshes of the file, counted from 0.
    struct MeshFile {
        std::string path;
        std::size_t mesh = 0;
    };

    // The files an emitter of the effect names, which the loader brings, in the shape of its sub-emitters and its observers. An observer that plays a sound names it in `sound`, and one that emits holds the files of its effect.
    struct Files {
        std::string texture;
        std::string trailTexture;

        // The `filter` and `wrap` the file gives its textures.
        core::Json textureOptions = core::Json::object();
        MeshFile mesh{};
        std::string sound;
        std::vector<Files> subEmitters;
        std::vector<Files> observers;
    };

    // One emitter of a composite effect, placed at its offset from the system and scaled with it.
    struct Part {
        std::string name;
        math::Vec3 offset{};
        float scale = 1.0F;
        EmitterConfig3D config;
        Files files{};
    };

    // Reads a file of the package by its path, for the effect files that a file names.
    using Reader = std::function<std::vector<std::uint8_t>(const std::string& path)>;

    // Reads the shape of a mesh of a glTF file, once, while the effect loads.
    using ShapeReader = std::function<std::shared_ptr<MeshShape3D>(const MeshFile& file, const MeshShape3D::Options& options)>;

    // Finds the module of a plugin by its name, which throws for a name that no module holds.
    using ModuleFinder = std::function<EmitterConfig3D::Module(std::string_view name)>;

    // Hands out what the files of the effect hold: the texture of a path with the options that the file gives it, a model and a sound.
    struct Loader {
        std::function<graphics::Texture(const std::string& path, const core::Json& options)> texture;
        std::function<graphics3d::Model3D(const std::string& path)> model;
        std::function<audio::Sound(const std::string& path)> sound;
    };

    // A file that the effect names, by the asset type that loads it and the options the file gives it.
    struct AssetFile {
        std::string type;
        std::string path;
        core::Json options = core::Json::object();

        friend bool operator==(const AssetFile&, const AssetFile&) = default;
    };

    EmitterConfig3D config;
    Files files;
    std::vector<Part> parts;

    // Registers the type as `ParticleEffect3D`, the name that scripts and plugins know it by.
    static void describe(core::TypeBuilder<ParticleEffect3D>& type);

    [[nodiscard]] bool isComposite() const noexcept {
        return !parts.empty();
    }

    // Reads the text of an effect file, whose path names the files it refers to and every mistake of its values. Throws `std::invalid_argument` for a mistake.
    [[nodiscard]] static ParticleEffect3D parse(std::string_view text, std::string_view path, const Reader& read, const ShapeReader& readShape);

    // Gives every emitter of the effect, of its sub-emitters and of its observers the textures, the mesh with its materials and the sounds of the files they name. Throws `std::invalid_argument` for a mesh that its file lacks.
    void applyAssets(const Loader& loader);

    // Gives the same emitters the modules that their names find.
    void resolveModules(const ModuleFinder& find);

    // Lists the files of the effect once each, which the loader of the asset loads as dependencies.
    [[nodiscard]] std::vector<AssetFile> getAssetFiles() const;

  private:
    // What reading a file needs: its readers and the files being read, which tell an effect that refers to itself apart.
    struct Context {
        const Reader& read;
        const ShapeReader& readShape;
        std::vector<std::string> reading;

        // How many effects the file has joined, counting one each time a file names it.
        std::size_t joined = 0;
    };

    // How deep the effects of sub-emitters and observers hold effects of their own.
    static constexpr std::size_t kMaxNesting = 16;

    // The most effects that one file joins, since the files that name each other twice would otherwise double them at each level.
    static constexpr std::size_t kMaxEffects = 256;
    static constexpr std::array<std::string_view, 6> kPartFields{"name", "effect", "offset", "scale", "delay", "overrides"};
    static constexpr std::array<std::string_view, 3> kPlaceFields{"name", "offset", "scale"};

    static void readEmitter(const core::JsonReader& options, std::string_view path, std::span<const std::string_view> ignored, EmitterConfig3D& config, Files& files, Context& context);
    static void readEmission(const core::JsonReader& options, EmitterConfig3D& config);
    static void readMotion(const core::JsonReader& options, EmitterConfig3D& config);
    static void readCollision(const core::JsonReader& options, EmitterConfig3D& config);
    static void readLook(const core::JsonReader& options, EmitterConfig3D& config);
    static void readLights(const core::JsonReader& options, EmitterConfig3D& config);
    static void readSurface(const core::JsonReader& options, std::string_view path, EmitterConfig3D& config, Files& files);
    static void readTrail(const core::JsonReader& options, std::string_view path, EmitterConfig3D& config, Files& files);
    static void readShape(const core::JsonReader& options, std::string_view path, EmitterConfig3D& config, Context& context);
    static void readChildren(const core::JsonReader& options, std::string_view path, EmitterConfig3D& config, Files& files, Context& context);
    [[nodiscard]] static std::span<const std::string_view> getEmitterKeys() noexcept;

    // Reads a referenced effect file and applies the overrides on top of it.
    static void readReference(const core::JsonReader& entry, std::string_view path, EmitterConfig3D& config, Files& files, Context& context);
    [[nodiscard]] static EmitterConfig3D::SubEmitter readSubEmitter(const core::JsonReader& entry, std::string_view path, Files& files, Context& context);
    [[nodiscard]] static EmitterConfig3D::Observer readObserver(const core::JsonReader& entry, std::string_view path, Files& files, Context& context);
    [[nodiscard]] static EmitterConfig3D::Observer::Change readChange(const core::JsonReader& entry);
    [[nodiscard]] static Part readPart(const core::JsonReader& entry, std::string_view path, Context& context);

    [[nodiscard]] static EmitterConfig3D::CountRange readCountRange(const core::JsonReader& value);
    static void readTurbulence(const core::JsonReader& value, EmitterConfig3D::Turbulence& turbulence);
    [[nodiscard]] static std::vector<math::Color> readColors(const core::JsonReader& value);
    [[nodiscard]] static math::Rect2D readRect(const core::JsonReader& value);
    [[nodiscard]] static math::Box3D readBox(const core::JsonReader& value);
    [[nodiscard]] static std::string joinPath(std::string_view path, const core::JsonReader& value);

    static void applyAssets(EmitterConfig3D& config, const Files& files, const Loader& loader);
    static void resolveModules(EmitterConfig3D& config, const ModuleFinder& find);
    static void collectFiles(const Files& files, std::vector<AssetFile>& found);
};

} // namespace haylen::particles3d
