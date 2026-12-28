// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `8b344e744321cd56fe73e36561acb823593319a1812b7d6180d33ba92bd89ce1`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The client of the interface `haylen.graphics3d.ViewEffect3D`, which calls the table of its provider. An effect of the screen that a plugin runs on the surfaces of the 3D views whose cameras name it, before those surfaces light themselves, as the built-in ambient occlusion, contact shadows, reflections and global illumination do. A view draws its opaque and masked surfaces into a depth image and an image of their normals and roughness, and then runs its effects, which write the light of the screen that the lit surfaces read: how much of the light of the sky reaches each pixel, the contact shadows, the reflections and the indirect light. The effect records its work between the passes of the view on the device that `getGraphicsDevice` of `haylen.gpu.Device` hands out, or through the native scopes of `haylen.gpu.NativeInterop`, and both take the images that the frame names by their ids. Every function runs on the frame thread, and a function that fails ends the frame as a draw that fails does.
class ViewEffect3DClient final {
  public:
    // The level of the 3D renderer on a device.
    enum class Tier : std::uint32_t {
        Portable,
        Modern,
    };

    // How an effect runs on a device.
    enum class State : std::uint32_t {
        Supported,
        Fallback,
        Unsupported,
    };

    // How the effect runs on a device.
    struct Support {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_SUPPORT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.ViewEffect3D.Support";

        ViewEffect3DClient::State state{};
        std::string_view reason{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DViewEffect3DSupport toC(const Support& value) noexcept {
            HaylenGraphics3DViewEffect3DSupport result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.state = static_cast<std::uint32_t>(value.state);
            result.reason = haylen::core::ContractValues::toC(value.reason);
            return result;
        }
        [[nodiscard]] static Support fromC(const HaylenGraphics3DViewEffect3DSupport& value) noexcept {
            Support result;
            result.state = static_cast<ViewEffect3DClient::State>(value.state);
            result.reason = haylen::core::ContractValues::fromC(value.reason);
            result.next = value.header.next;
            return result;
        }
    };

    // What the effect reads of a view beyond its depth and normals.
    struct Needs {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_NEEDS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.ViewEffect3D.Needs";

        bool motion{};
        bool previousLight{};
        float voxelSize{};
        float voxelCenterDistance{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DViewEffect3DNeeds toC(const Needs& value) noexcept {
            HaylenGraphics3DViewEffect3DNeeds result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.motion = value.motion;
            result.previousLight = value.previousLight;
            result.voxelSize = value.voxelSize;
            result.voxelCenterDistance = value.voxelCenterDistance;
            return result;
        }
        [[nodiscard]] static Needs fromC(const HaylenGraphics3DViewEffect3DNeeds& value) noexcept {
            Needs result;
            result.motion = value.motion;
            result.previousLight = value.previousLight;
            result.voxelSize = value.voxelSize;
            result.voxelCenterDistance = value.voxelCenterDistance;
            result.next = value.header.next;
            return result;
        }
    };

    // The images of the light of the screen that the effect writes. An effect writes every pixel of them, and keeps what an effect before it wrote by drawing over or under it.
    struct Outputs {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_OUTPUTS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.ViewEffect3D.Outputs";

        std::uint32_t occlusion{};
        bool reflections{};
        bool indirect{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DViewEffect3DOutputs toC(const Outputs& value) noexcept {
            HaylenGraphics3DViewEffect3DOutputs result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.occlusion = value.occlusion;
            result.reflections = value.reflections;
            result.indirect = value.indirect;
            return result;
        }
        [[nodiscard]] static Outputs fromC(const HaylenGraphics3DViewEffect3DOutputs& value) noexcept {
            Outputs result;
            result.occlusion = value.occlusion;
            result.reflections = value.reflections;
            result.indirect = value.indirect;
            result.next = value.header.next;
            return result;
        }
    };

    // The matrices of one eye of a view and the numbers that turn a pixel and a depth of its depth image into a point in the space of the camera and back, which the functions of `haylen/3d/view3d.glsl` of the shader library take as four rows.
    struct Eye {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_EYE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.ViewEffect3D.Eye";

        haylen::math::Mat4 viewMatrix{};
        haylen::math::Mat4 projection{};
        haylen::math::Vec4 size{};
        haylen::math::Vec4 scales{};
        haylen::math::Vec4 offsets{};
        haylen::math::Vec4 depth{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DViewEffect3DEye toC(const Eye& value) noexcept {
            HaylenGraphics3DViewEffect3DEye result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.viewMatrix = haylen::core::ContractValues::toC(value.viewMatrix);
            result.projection = haylen::core::ContractValues::toC(value.projection);
            result.size = haylen::core::ContractValues::toC(value.size);
            result.scales = haylen::core::ContractValues::toC(value.scales);
            result.offsets = haylen::core::ContractValues::toC(value.offsets);
            result.depth = haylen::core::ContractValues::toC(value.depth);
            return result;
        }
        [[nodiscard]] static Eye fromC(const HaylenGraphics3DViewEffect3DEye& value) noexcept {
            Eye result;
            result.viewMatrix = haylen::core::ContractValues::fromC(value.viewMatrix);
            result.projection = haylen::core::ContractValues::fromC(value.projection);
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.scales = haylen::core::ContractValues::fromC(value.scales);
            result.offsets = haylen::core::ContractValues::fromC(value.offsets);
            result.depth = haylen::core::ContractValues::fromC(value.depth);
            result.next = value.header.next;
            return result;
        }
    };

    // A light of the view that asks for contact shadows, in the space of the camera.
    struct ContactLight {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_CONTACT_LIGHT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.ViewEffect3D.ContactLight";

        haylen::math::Vec3 direction{};
        haylen::math::Vec3 position{};
        bool positional{};
        float range{};
        std::uint32_t channel{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DViewEffect3DContactLight toC(const ContactLight& value) noexcept {
            HaylenGraphics3DViewEffect3DContactLight result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.direction = haylen::core::ContractValues::toC(value.direction);
            result.position = haylen::core::ContractValues::toC(value.position);
            result.positional = value.positional;
            result.range = value.range;
            result.channel = value.channel;
            return result;
        }
        [[nodiscard]] static ContactLight fromC(const HaylenGraphics3DViewEffect3DContactLight& value) noexcept {
            ContactLight result;
            result.direction = haylen::core::ContractValues::fromC(value.direction);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.positional = value.positional;
            result.range = value.range;
            result.channel = value.channel;
            result.next = value.header.next;
            return result;
        }
    };

    // A level of the volume of voxels, whose voxels are twice as large as those of the level before. Its four numbers are those of the block `haylen_voxels` of `haylen/3d/voxels3d.glsl`.
    struct VoxelLevel {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_VOXEL_LEVEL_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.ViewEffect3D.VoxelLevel";

        std::uint64_t light{};
        std::uint64_t surfaces{};
        std::uint64_t normals{};
        haylen::math::Vec4 place{};
        haylen::math::Vec4 lowest{};
        haylen::math::Vec4 highest{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DViewEffect3DVoxelLevel toC(const VoxelLevel& value) noexcept {
            HaylenGraphics3DViewEffect3DVoxelLevel result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.light = value.light;
            result.surfaces = value.surfaces;
            result.normals = value.normals;
            result.place = haylen::core::ContractValues::toC(value.place);
            result.lowest = haylen::core::ContractValues::toC(value.lowest);
            result.highest = haylen::core::ContractValues::toC(value.highest);
            return result;
        }
        [[nodiscard]] static VoxelLevel fromC(const HaylenGraphics3DViewEffect3DVoxelLevel& value) noexcept {
            VoxelLevel result;
            result.light = value.light;
            result.surfaces = value.surfaces;
            result.normals = value.normals;
            result.place = haylen::core::ContractValues::fromC(value.place);
            result.lowest = haylen::core::ContractValues::fromC(value.lowest);
            result.highest = haylen::core::ContractValues::fromC(value.highest);
            result.next = value.header.next;
            return result;
        }
    };

    // The volume of voxels around the camera, with the light of the world.
    struct Voxels {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_VOXELS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.ViewEffect3D.Voxels";

        std::span<const HaylenGraphics3DViewEffect3DVoxelLevel> levels{};
        haylen::math::Vec4 counts{};
        std::uint64_t sampler{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DViewEffect3DVoxels toC(const Voxels& value) noexcept {
            HaylenGraphics3DViewEffect3DVoxels result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.levels = value.levels.data();
            result.levelsCount = value.levels.size();
            result.counts = haylen::core::ContractValues::toC(value.counts);
            result.sampler = value.sampler;
            return result;
        }
        [[nodiscard]] static Voxels fromC(const HaylenGraphics3DViewEffect3DVoxels& value) noexcept {
            Voxels result;
            result.levels = value.levelsCount == 0 ? std::span<const HaylenGraphics3DViewEffect3DVoxelLevel>() : std::span<const HaylenGraphics3DViewEffect3DVoxelLevel>(value.levels, value.levelsCount);
            result.counts = haylen::core::ContractValues::fromC(value.counts);
            result.sampler = value.sampler;
            result.next = value.header.next;
            return result;
        }
    };

    // The place of the view in the larger image that it draws a part of, as each tile of a capture does, in pixels.
    struct Tile {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_TILE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.ViewEffect3D.Tile";

        std::int32_t x{};
        std::int32_t y{};
        std::int32_t width{};
        std::int32_t height{};
        std::int32_t reach{};
        std::uint64_t capture{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DViewEffect3DTile toC(const Tile& value) noexcept {
            HaylenGraphics3DViewEffect3DTile result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.x = value.x;
            result.y = value.y;
            result.width = value.width;
            result.height = value.height;
            result.reach = value.reach;
            result.capture = value.capture;
            return result;
        }
        [[nodiscard]] static Tile fromC(const HaylenGraphics3DViewEffect3DTile& value) noexcept {
            Tile result;
            result.x = value.x;
            result.y = value.y;
            result.width = value.width;
            result.height = value.height;
            result.reach = value.reach;
            result.capture = value.capture;
            result.next = value.header.next;
            return result;
        }
    };

    // The view that the effect draws for. Images are the ids of `haylen.gpu.NativeInterop`, which `haylen.gpu.GraphicsDevice` takes as its images too, 0 where the view has none, and an image of a view of two eyes is an array of two layers, one for each eye. The lists stay valid until `render` returns.
    struct Frame {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_FRAME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.ViewEffect3D.Frame";

        std::uint64_t view{};
        std::uint64_t frame{};
        std::uint64_t stillFrames{};
        ViewEffect3DClient::Tier tier{};
        haylen::math::Vec2 size{};
        std::span<const HaylenGraphics3DViewEffect3DEye> eyes{};
        std::uint64_t depth{};
        float farDepth{};
        std::uint64_t normals{};
        std::uint64_t motion{};
        bool history{};
        std::uint64_t previousDepth{};
        std::span<const HaylenGraphics3DViewEffect3DEye> previousEyes{};
        std::uint64_t previousLight{};
        ViewEffect3DClient::Voxels voxels{};
        std::uint64_t occlusion{};
        std::uint64_t reflections{};
        std::uint64_t indirect{};
        ViewEffect3DClient::Outputs written{};
        std::span<const HaylenGraphics3DViewEffect3DContactLight> contactLights{};
        float pixelsPerPoint{};
        ViewEffect3DClient::Tile tile{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DViewEffect3DFrame toC(const Frame& value) noexcept {
            HaylenGraphics3DViewEffect3DFrame result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.view = value.view;
            result.frame = value.frame;
            result.stillFrames = value.stillFrames;
            result.tier = static_cast<std::uint32_t>(value.tier);
            result.size = haylen::core::ContractValues::toC(value.size);
            result.eyes = value.eyes.data();
            result.eyesCount = value.eyes.size();
            result.depth = value.depth;
            result.farDepth = value.farDepth;
            result.normals = value.normals;
            result.motion = value.motion;
            result.history = value.history;
            result.previousDepth = value.previousDepth;
            result.previousEyes = value.previousEyes.data();
            result.previousEyesCount = value.previousEyes.size();
            result.previousLight = value.previousLight;
            result.voxels = ViewEffect3DClient::Voxels::toC(value.voxels);
            result.occlusion = value.occlusion;
            result.reflections = value.reflections;
            result.indirect = value.indirect;
            result.written = ViewEffect3DClient::Outputs::toC(value.written);
            result.contactLights = value.contactLights.data();
            result.contactLightsCount = value.contactLights.size();
            result.pixelsPerPoint = value.pixelsPerPoint;
            result.tile = ViewEffect3DClient::Tile::toC(value.tile);
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenGraphics3DViewEffect3DFrame& value) noexcept {
            Frame result;
            result.view = value.view;
            result.frame = value.frame;
            result.stillFrames = value.stillFrames;
            result.tier = static_cast<ViewEffect3DClient::Tier>(value.tier);
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.eyes = value.eyesCount == 0 ? std::span<const HaylenGraphics3DViewEffect3DEye>() : std::span<const HaylenGraphics3DViewEffect3DEye>(value.eyes, value.eyesCount);
            result.depth = value.depth;
            result.farDepth = value.farDepth;
            result.normals = value.normals;
            result.motion = value.motion;
            result.history = value.history;
            result.previousDepth = value.previousDepth;
            result.previousEyes = value.previousEyesCount == 0 ? std::span<const HaylenGraphics3DViewEffect3DEye>() : std::span<const HaylenGraphics3DViewEffect3DEye>(value.previousEyes, value.previousEyesCount);
            result.previousLight = value.previousLight;
            result.voxels = ViewEffect3DClient::Voxels::fromC(value.voxels);
            result.occlusion = value.occlusion;
            result.reflections = value.reflections;
            result.indirect = value.indirect;
            result.written = ViewEffect3DClient::Outputs::fromC(value.written);
            result.contactLights = value.contactLightsCount == 0 ? std::span<const HaylenGraphics3DViewEffect3DContactLight>() : std::span<const HaylenGraphics3DViewEffect3DContactLight>(value.contactLights, value.contactLightsCount);
            result.pixelsPerPoint = value.pixelsPerPoint;
            result.tile = ViewEffect3DClient::Tile::fromC(value.tile);
            result.next = value.header.next;
            return result;
        }
    };

    // How the effect draws in the tiles of a capture otherwise than in a whole view.
    struct TileChange {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_TILE_CHANGE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.ViewEffect3D.TileChange";

        std::string_view sentence{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DViewEffect3DTileChange toC(const TileChange& value) noexcept {
            HaylenGraphics3DViewEffect3DTileChange result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.sentence = haylen::core::ContractValues::toC(value.sentence);
            return result;
        }
        [[nodiscard]] static TileChange fromC(const HaylenGraphics3DViewEffect3DTileChange& value) noexcept {
            TileChange result;
            result.sentence = haylen::core::ContractValues::fromC(value.sentence);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics3d.ViewEffect3D";

    ViewEffect3DClient() = default;
    explicit ViewEffect3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DViewEffect3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getOutputs == nullptr) {
            return "the function \"getOutputs\"";
        }
        if (table->render == nullptr) {
            return "the function \"render\"";
        }
        return {};
    }

    [[nodiscard]] ViewEffect3DClient::Support getSupport(ViewEffect3DClient::Tier tier) const {
        if (table->getSupport == nullptr) {
            return {};
        }
        HaylenGraphics3DViewEffect3DSupport result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getSupport(self, static_cast<std::uint32_t>(tier), &result, failure.getError());
        failure.check(code, kName, "getSupport");
        return ViewEffect3DClient::Support::fromC(result);
    }

    [[nodiscard]] ViewEffect3DClient::Needs getNeeds(ViewEffect3DClient::Tier tier) const {
        if (table->getNeeds == nullptr) {
            return {};
        }
        HaylenGraphics3DViewEffect3DNeeds result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getNeeds(self, static_cast<std::uint32_t>(tier), &result, failure.getError());
        failure.check(code, kName, "getNeeds");
        return ViewEffect3DClient::Needs::fromC(result);
    }

    [[nodiscard]] ViewEffect3DClient::Outputs getOutputs(ViewEffect3DClient::Tier tier) const {
        HaylenGraphics3DViewEffect3DOutputs result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getOutputs(self, static_cast<std::uint32_t>(tier), &result, failure.getError());
        failure.check(code, kName, "getOutputs");
        return ViewEffect3DClient::Outputs::fromC(result);
    }

    [[nodiscard]] bool render(const ViewEffect3DClient::Frame& frame) const {
        const HaylenGraphics3DViewEffect3DFrame frameValue = ViewEffect3DClient::Frame::toC(frame);
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->render(self, &frameValue, &result, failure.getError());
        failure.check(code, kName, "render");
        return result;
    }

    void listTileChanges(std::uint32_t reach, HaylenSink changes) const {
        if (table->listTileChanges == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listTileChanges(self, reach, changes, failure.getError());
        failure.check(code, kName, "listTileChanges");
    }

  private:
    const HaylenGraphics3DViewEffect3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::ViewEffect3DClient::Tier> : EnumTable<haylen::graphics3d::ViewEffect3DClient::Tier> {
    static constexpr std::array<Entry, 2> kNames{{{"portable", Value::Portable}, {"modern", Value::Modern}}};
};

template <> struct EnumNames<haylen::graphics3d::ViewEffect3DClient::State> : EnumTable<haylen::graphics3d::ViewEffect3DClient::State> {
    static constexpr std::array<Entry, 3> kNames{{{"supported", Value::Supported}, {"fallback", Value::Fallback}, {"unsupported", Value::Unsupported}}};
};

} // namespace haylen::core
