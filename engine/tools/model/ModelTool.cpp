#include "model/ModelTool.hpp"

#include <filesystem>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"
#include "model/BooleanBaker.hpp"
#include "model/CollisionBaker.hpp"
#include "model/FractureBaker.hpp"
#include "model/IconDrawer.hpp"
#include "model/ImagePreparer.hpp"
#include "model/ImpostorBaker.hpp"
#include "model/LightmapBaker.hpp"
#include "model/LightmapCopies.hpp"
#include "model/LightmapPages.hpp"
#include "model/ModelPreparer.hpp"
#include "model/NavMeshBaker.hpp"
#include "model/OutputFile.hpp"
#include "model/TextureEncoder.hpp"
#include "model/VertexAnimationBaker.hpp"

namespace haylen::tools::model {

ModelTool::ModelTool(std::ostream& standardOutput, std::ostream& errorOutput) : output(standardOutput), errors(errorOutput) {}

int ModelTool::run(std::span<const std::string> arguments) {
    return common::CommandLine::run(errors, [&] { dispatch(arguments); });
}

void ModelTool::dispatch(std::span<const std::string> arguments) {
    if (arguments.empty()) {
        throw std::invalid_argument("Name a command: \"boolean\", \"collision\", \"fracture\", \"icon\", \"impostors\", \"lightmaps\", \"navmesh\", \"prepare\", \"texture\" or \"vertex-animation\".");
    }

    const std::string& command = arguments.front();
    common::CommandLine rest(arguments.subspan(1));
    if (command == "boolean") {
        runBoolean(rest);
    } else if (command == "collision") {
        runCollision(rest);
    } else if (command == "fracture") {
        runFracture(rest);
    } else if (command == "icon") {
        runIcon(rest);
    } else if (command == "impostors") {
        runImpostors(rest);
    } else if (command == "lightmaps") {
        runLightmaps(rest);
    } else if (command == "navmesh") {
        runNavMesh(rest);
    } else if (command == "prepare") {
        runPrepare(rest);
    } else if (command == "texture") {
        runTexture(rest);
    } else if (command == "vertex-animation") {
        runVertexAnimation(rest);
    } else {
        throw std::invalid_argument("The command \"" + command + "\" is unknown. The commands are \"boolean\", \"collision\", \"fracture\", \"icon\", \"impostors\", \"lightmaps\", \"navmesh\", \"prepare\", \"texture\" and \"vertex-animation\".");
    }
}

void ModelTool::runBoolean(common::CommandLine& arguments) {
    BooleanBaker::Request request;
    request.app = arguments.takeOption("app");
    request.model = arguments.takeOption("model");
    request.node = arguments.takeOption("node");
    request.with = arguments.takeOption("with");
    request.output = arguments.takeOptional("output").value_or(request.model);
    request.options = arguments.takeOptions<BooleanBaker::Options>();
    arguments.finish();

    const BooleanBaker::Result result = BooleanBaker::bake(request);
    reportDropped(result.droppedExtensions);
    output << std::format("Combined {} triangles of the nodes \"{}\" and \"{}\" into {}.\n", result.trianglesBefore, request.node, request.with, result.triangles);
    output << std::format("Wrote the mesh into \"{}\".\n", request.output);
}

void ModelTool::runCollision(common::CommandLine& arguments) {
    const std::filesystem::path app = arguments.takeOption("app");
    const std::string model = arguments.takeOption("model");
    const std::string target = arguments.takeOptional("output").value_or(model);
    const auto options = arguments.takeOptions<CollisionBaker::Options>();
    arguments.finish();

    for (const CollisionBaker::Split& split : CollisionBaker::bake(app, model, target, options)) {
        output << std::format("Split the collider of the node {} into {} convex hulls.\n", split.node, split.hulls);
    }

    output << std::format("Wrote the hulls into \"{}\".\n", target);
}

void ModelTool::runFracture(common::CommandLine& arguments) {
    const std::filesystem::path app = arguments.takeOption("app");
    const std::string model = arguments.takeOption("model");
    const std::string node = arguments.takeOption("node");
    const std::string target = arguments.takeOptional("output").value_or(model);
    const auto options = arguments.takeOptions<FractureBaker::Options>();
    arguments.finish();

    const FractureBaker::Result result = FractureBaker::bake(app, model, target, node, options);
    output << std::format("Split the node {} into {} pieces.\n", result.node, result.pieces);
    output << std::format("Wrote the pieces into \"{}\".\n", target);
}

void ModelTool::runIcon(common::CommandLine& arguments) {
    const std::filesystem::path target = arguments.takeOption("output");
    IconDrawer::Request request;
    request.cover = arguments.takeOptional("cover").value_or("");
    request.icon = arguments.takeOptional("icon").value_or("");
    if (const std::optional<std::string> color = arguments.takeOptional("color")) {
        request.color = takeColor("color", *color);
    }

    request.options = arguments.takeOptions<IconDrawer::Options>();
    arguments.finish();

    const graphics::Image picture = IconDrawer::draw(request);
    OutputFile::write(target, picture.encodePng());
    output << std::format("Drew the icon of {} by {} pixels into \"{}\".\n", picture.getWidth(), picture.getHeight(), target.generic_string());
}

void ModelTool::runImpostors(common::CommandLine& arguments) {
    ImpostorBaker::Request request;
    request.app = arguments.takeOption("app");
    request.model = arguments.takeOption("model");
    request.output = arguments.takeOption("output");
    request.node = arguments.takeOptional("node").value_or("");
    request.options = arguments.takeOptions<ImpostorBaker::Options>();
    arguments.finish();

    const ImpostorBaker::Result result = ImpostorBaker::bake(request);
    output << std::format("Baked {} triangles into {} views on images of {} pixels along each side.\n", result.triangles, result.views, result.imageSize);
    output << std::format("Wrote the impostor into \"{}\" in {} bytes.\n", request.output, result.bytes);
}

// A bake may take long, so each line of its progress leaves at once for the program that shows it.
void ModelTool::runLightmaps(common::CommandLine& arguments) {
    LightmapBaker::Request request;
    request.app = arguments.takeOption("app");
    request.model = arguments.takeOption("model");
    request.output = arguments.takeOption("output");
    request.sky = arguments.takeOptional("sky").value_or("");
    if (const std::optional<std::string> color = arguments.takeOptional("sky-color")) {
        request.skyColor = takeColor("sky-color", *color);
    }

    request.moving = arguments.takeList("moving");
    request.rooms = arguments.takeList("room");
    request.realTime = arguments.takeList("real-time");
    request.mixed = arguments.takeList("mixed");
    request.options = arguments.takeOptions<LightmapBaker::Options>();
    request.progress = [this](int percent) { output << std::format("Progress: {} percent of the light.\n", percent) << std::flush; };
    arguments.finish();

    const LightmapBaker::Result result = LightmapBaker::bake(request);
    reportDropped(result.droppedExtensions);
    for (const LightmapCopies::Skipped& node : result.skipped) {
        output << std::format("Left out the node \"{}\", since {}.\n", node.name, node.reason);
    }

    for (const std::string& node : result.crowded) {
        output << std::format("The light of the node \"{}\" may run from one part of its mesh into another, since the parts lie too close in the second texture coordinates that its material reads. Raise \"--density\", or give the parts more room in that set.\n", node);
    }

    output << std::format("Baked {} lights into {} texels for {} copies of meshes.\n", result.lights, result.texels, result.copies);
    if (result.mixed > 0) {
        output << std::format("Baked the shadows and the bounced light of {} mixed lights.\n", result.mixed);
    }

    for (const LightmapPages::Size& page : result.pages) {
        output << std::format("Packed a lightmap of {} by {} texels.\n", page.width, page.height);
    }

    for (const ProbeBaker::Grid& grid : result.grids) {
        output << std::format("Baked {} by {} by {} light probes {}.\n", grid.counts[0], grid.counts[1], grid.counts[2], describeRoom(grid.room));
    }

    for (const ProbeBaker::Reflection& reflection : result.reflections) {
        output << std::format("Baked a reflection probe with faces of {} pixels {}.\n", reflection.resolution, describeRoom(reflection.room));
    }

    output << std::format("Wrote the scene into \"{}\" in {} bytes.\n", request.output, result.bytes);
}

std::string ModelTool::describeRoom(const ProbeRooms::Room& room) {
    const std::string place = room.name.empty() ? std::string("around the scene") : std::format("in the room \"{}\"", room.name);
    return std::format("{}, a box of {:.1f} by {:.1f} by {:.1f} meters", place, room.size.x, room.size.y, room.size.z);
}

void ModelTool::runNavMesh(common::CommandLine& arguments) {
    NavMeshBaker::Request request;
    request.app = arguments.takeOption("app");
    request.model = arguments.takeOption("model");
    request.output = arguments.takeOption("output");
    request.moving = arguments.takeList("moving");
    request.areas = takeAreas(arguments);
    request.options = arguments.takeOptions<NavMeshBaker::Options>();
    request.options.settings.bounds = takeBounds(arguments);
    arguments.finish();

    const NavMeshBaker::Result result = NavMeshBaker::bake(request);
    for (const std::string& node : result.leftOut) {
        output << std::format("Left out the node \"{}\", since it moves or the file hides it.\n", node);
    }

    output << std::format("Baked {} triangles into {} tiles with {} polygons.\n", result.triangles, result.tiles, result.polygons);
    output << std::format("Wrote the navigation mesh into \"{}\" in {} bytes.\n", request.output, result.bytes);
}

void ModelTool::runPrepare(common::CommandLine& arguments) {
    ModelPreparer::Request request;
    request.app = arguments.takeOption("app");
    request.model = arguments.takeOption("model");
    const std::optional<std::string> target = arguments.takeOptional("output");
    request.output = target ? std::filesystem::path(*target) : request.app / "content" / std::filesystem::path(request.model);
    request.source = arguments.takeOptional("source").value_or(request.model);
    request.options = arguments.takeOptions<ModelPreparer::Options>();
    request.automaticLevels = arguments.takeFlag("automatic-levels");
    request.levels = arguments.takeDecimals("levels");
    request.octreeAbove = arguments.takeOptionalNumber("octree-above");
    request.clips = arguments.takeOptions<ClipPreparer::Options>();
    request.clips.clips = takeClips(arguments);
    request.clips.tracks = arguments.takeNames<ClipPreparer::Transform>("tracks");
    std::vector<TextureEncoder::Format> formats = arguments.takeNames<TextureEncoder::Format>("texture-formats");
    if (!formats.empty()) {
        request.images = arguments.takeOptions<ImagePreparer::Options>();
        request.images->formats = std::move(formats);
    }
    arguments.finish();

    const ModelPreparer::Result result = ModelPreparer::prepare(request);
    reportDropped(result.droppedExtensions);
    for (const ModelPreparer::Mesh& mesh : result.meshes) {
        if (!mesh.kept.empty()) {
            output << std::format("Kept the mesh {} as it is, since {}.\n", mesh.mesh, mesh.kept);
            continue;
        }

        const std::string levelsText = mesh.levels == 0 ? "" : std::format(", with {} levels of detail", mesh.levels);
        const std::string lightmapText = mesh.lightmapWidth == 0 ? "" : std::format(", with a lightmap of {} by {} texels", mesh.lightmapWidth, mesh.lightmapHeight);
        output << std::format("Prepared the mesh {} from {} to {} vertices and from {} to {} triangles{}{}.\n", mesh.mesh, mesh.verticesBefore, mesh.vertices, mesh.trianglesBefore, mesh.triangles, levelsText, lightmapText);
    }

    // One line tells of the heaviest mesh, since the person who made the model changes the model.
    const auto heaviest = std::ranges::max_element(result.meshes, {}, &ModelPreparer::Mesh::heavy);
    if (heaviest != result.meshes.end() && heaviest->heavy > 0) {
        output << std::format("Heavy from far away: the mesh {} keeps {} triangles at every distance, since each simpler shape of it would show. Make the model with fewer triangles.\n", heaviest->mesh, heaviest->heavy);
    }

    for (const PointPreparer::Cloud& cloud : result.clouds) {
        output << std::format("Split the {} points of the mesh {} into an octree of {} points in {} nodes.\n", cloud.pointsBefore, cloud.mesh, cloud.points, cloud.nodes);
    }

    if (request.clips.changesClips()) {
        output << std::format("Wrote {} animations.\n", result.animations);
    }

    for (const ImagePreparer::Image& image : result.images) {
        if (!image.kept.empty()) {
            output << std::format("Kept the image {} as it is, since {}.\n", image.image, image.kept);
            continue;
        }

        output << std::format("Encoded the image {} of {} by {} pixels in {}.\n", image.image, image.width, image.height, image.encoding);
    }

    for (const MaterialShaderWriter::Material& material : result.materials) {
        if (!material.kept.empty()) {
            output << std::format("Kept the procedural textures of the material {} as they are, since {}.\n", material.material, material.kept);
            continue;
        }

        if (material.isCompiled) {
            output << std::format("Turned the material {} into a material graph.\n", material.material);
        }

        for (const MaterialShaderWriter::Material::Painted& painted : material.painted) {
            output << std::format("Kept the {} texture of the material {} as it is, since {} in the procedural graph {}.\n", painted.slot, material.material, painted.reason, painted.graph);
        }
    }

    output << std::format("Wrote \"{}\" in {} bytes, which were {}.\n", target.value_or(request.model), result.bytes, result.bytesBefore);
}

void ModelTool::reportDropped(std::span<const std::string> extensions) {
    for (const std::string& extension : extensions) {
        output << std::format("Left out the extension \"{}\", which Haylen does not read, since its data may name parts of the file that moved.\n", extension);
    }
}

// A name may hold colons of its own, so the numbers are the last two parts.
std::vector<ClipPreparer::Cut> ModelTool::takeClips(common::CommandLine& arguments) {
    std::vector<ClipPreparer::Cut> clips;
    for (const std::string& text : arguments.takeList("clips")) {
        const std::size_t end = text.rfind(':');
        const std::size_t start = end == std::string::npos || end == 0 ? std::string::npos : text.rfind(':', end - 1);
        if (start == std::string::npos || start == 0) {
            throw std::invalid_argument(std::format("The option \"--clips\" takes clips such as \"walk:0:1.2\", a name, a start and an end in seconds, not \"{}\".", text));
        }

        clips.push_back({.name = text.substr(0, start), .start = common::CommandLine::parseDecimal("clips", text.substr(start + 1, end - start - 1)), .end = common::CommandLine::parseDecimal("clips", text.substr(end + 1))});
    }
    return clips;
}

// The name of a node may hold an equals sign, so the area is what follows the last one.
std::vector<NavMeshBaker::Area> ModelTool::takeAreas(common::CommandLine& arguments) {
    std::vector<NavMeshBaker::Area> areas;
    for (const std::string& text : arguments.takeList("areas")) {
        const std::size_t middle = text.rfind('=');
        if (middle == std::string::npos || middle == 0 || middle + 1 == text.size()) {
            throw std::invalid_argument(std::format("The option \"--areas\" takes nodes with their areas such as \"Lake=water\", not \"{}\".", text));
        }

        areas.push_back({.node = text.substr(0, middle), .name = text.substr(middle + 1)});
    }

    return areas;
}

std::optional<math::Box3D> ModelTool::takeBounds(common::CommandLine& arguments) {
    const std::vector<double> numbers = arguments.takeDecimals("bounds");
    if (numbers.empty()) {
        return std::nullopt;
    }

    if (numbers.size() != 6) {
        throw std::invalid_argument(std::format("The option \"--bounds\" takes the smallest and the largest corner of a box in meters, six numbers such as \"-20,0,-20,20,3,20\", not {}.", numbers.size()));
    }

    const auto read = [&numbers](std::size_t first) { return math::Vec3{static_cast<float>(numbers[first]), static_cast<float>(numbers[first + 1]), static_cast<float>(numbers[first + 2])}; };
    return math::Box3D{read(0), read(3)};
}

void ModelTool::runTexture(common::CommandLine& arguments) {
    const std::filesystem::path input = arguments.takeOption("input");
    const std::filesystem::path target = arguments.takeOption("output");
    std::vector<TextureEncoder::Format> formats = arguments.takeNames<TextureEncoder::Format>("formats");
    if (formats.empty()) {
        formats.assign(TextureEncoder::kPlain.begin(), TextureEncoder::kPlain.end());
    }

    const auto options = arguments.takeOptions<TextureEncoder::Options>();
    arguments.finish();

    const TextureEncoder::Result result = TextureEncoder::write(input, target, formats, options);
    output << std::format("Wrote the texture of {} by {} pixels in {} with {} levels into \"{}\".\n", result.width, result.height, result.encoding, result.levels, target.generic_string());
}

void ModelTool::runVertexAnimation(common::CommandLine& arguments) {
    VertexAnimationBaker::Request request;
    request.app = arguments.takeOption("app");
    request.model = arguments.takeOption("model");
    request.output = arguments.takeOption("output");
    request.node = arguments.takeOptional("node").value_or("");
    request.clips = arguments.takeList("clips");
    request.heldClips = arguments.takeList("held-clips");
    request.options = arguments.takeOptions<VertexAnimationBaker::Options>();
    arguments.finish();

    const VertexAnimationBaker::Result result = VertexAnimationBaker::bake(request);
    for (const VertexAnimationBaker::Clip& clip : result.clips) {
        output << std::format("Baked the clip \"{}\" of {:.2f} seconds into {} frames.\n", clip.name, clip.duration, clip.frames);
    }

    output << std::format("Wrote the animation of {} vertices into \"{}\" in {} bytes.\n", result.vertices, request.output, result.bytes);
}

math::Color ModelTool::takeColor(std::string_view name, const std::string& text) {
    const std::optional<math::Color> color = math::Color::parse(text);
    if (!color) {
        throw std::invalid_argument(std::format("The option \"--{}\" takes a color such as \"#87B5E0\", not \"{}\".", name, text));
    }

    return *color;
}

} // namespace haylen::tools::model
