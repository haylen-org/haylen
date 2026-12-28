// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `3f49616b543167b3843dfe1acdbc114e33491144606cb871c0f887822c1d68d3`.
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
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The client of the service `haylen.graphics3d.Models3D`, which calls the table of its provider. The models of plugins: `create` makes one of meshes and materials, and `decode` reads the bytes of a glTF file that the plugin made, downloaded or converted from another format, which go through the same reader with the same limits as a file of the package. An asset type with the value `Model3D` hands one out as the asset `model3d` of a file of its own format. `RenderWorlds3D.addModel` draws one without nodes, and `instantiate` places it in a tree of nodes with its lights, cameras, skeleton and animations.
class Models3DClient final {
  public:
    // How a decode ended.
    enum class Outcome : std::uint32_t {
        Completed,
        Failed,
    };

    // A node of a model that `create` makes, whose struct of zeros holds nothing at the root.
    struct Node {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_MODELS3D_NODE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.Models3D.Node";

        std::string_view name{};
        bool setsParent{};
        std::uint32_t parent{};
        haylen::math::Vec3 position{};
        haylen::math::Quat rotation{};
        haylen::math::Vec3 scale{};
        HaylenHandle mesh{};
        std::span<const HaylenHandle> materials{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DModels3DNode toC(const Node& value) noexcept {
            HaylenGraphics3DModels3DNode result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.setsParent = value.setsParent;
            result.parent = value.parent;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = haylen::core::ContractValues::toC(value.rotation);
            result.scale = haylen::core::ContractValues::toC(value.scale);
            result.mesh = value.mesh;
            result.materials = value.materials.data();
            result.materialsCount = value.materials.size();
            return result;
        }
        [[nodiscard]] static Node fromC(const HaylenGraphics3DModels3DNode& value) noexcept {
            Node result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.setsParent = value.setsParent;
            result.parent = value.parent;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = haylen::core::ContractValues::fromC(value.rotation);
            result.scale = haylen::core::ContractValues::fromC(value.scale);
            result.mesh = value.mesh;
            result.materials = value.materialsCount == 0 ? std::span<const HaylenHandle>() : std::span<const HaylenHandle>(value.materials, value.materialsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // The model that `create` makes.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_MODELS3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.Models3D.Options";

        std::string_view name{};
        std::span<const HaylenGraphics3DModels3DNode> nodes{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DModels3DOptions toC(const Options& value) noexcept {
            HaylenGraphics3DModels3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.nodes = value.nodes.data();
            result.nodesCount = value.nodes.size();
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenGraphics3DModels3DOptions& value) noexcept {
            Options result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.nodes = value.nodesCount == 0 ? std::span<const HaylenGraphics3DModels3DNode>() : std::span<const HaylenGraphics3DModels3DNode>(value.nodes, value.nodesCount);
            result.next = value.header.next;
            return result;
        }
    };

    // The most that a glTF file may ask the load to hold, so a file of somebody else never fills the memory. A limit of 0 is the one that the asset type `model3d` has without options.
    struct Limits {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_MODELS3D_LIMITS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.Models3D.Limits";

        std::uint64_t maxJsonBytes{};
        std::uint64_t maxJsonDepth{};
        std::uint64_t maxNodeDepth{};
        std::uint64_t maxJointSets{};
        std::uint64_t maxBufferBytes{};
        std::uint64_t maxValueBytes{};
        std::uint64_t maxDataUriBytes{};
        std::uint64_t maxImageBytes{};
        std::uint64_t maxAudioBytes{};
        std::uint64_t maxLightProfileBytes{};
        std::uint64_t maxShaderBytes{};
        std::uint64_t maxFileBytes{};
        std::uint64_t maxObjects{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DModels3DLimits toC(const Limits& value) noexcept {
            HaylenGraphics3DModels3DLimits result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.maxJsonBytes = value.maxJsonBytes;
            result.maxJsonDepth = value.maxJsonDepth;
            result.maxNodeDepth = value.maxNodeDepth;
            result.maxJointSets = value.maxJointSets;
            result.maxBufferBytes = value.maxBufferBytes;
            result.maxValueBytes = value.maxValueBytes;
            result.maxDataUriBytes = value.maxDataUriBytes;
            result.maxImageBytes = value.maxImageBytes;
            result.maxAudioBytes = value.maxAudioBytes;
            result.maxLightProfileBytes = value.maxLightProfileBytes;
            result.maxShaderBytes = value.maxShaderBytes;
            result.maxFileBytes = value.maxFileBytes;
            result.maxObjects = value.maxObjects;
            return result;
        }
        [[nodiscard]] static Limits fromC(const HaylenGraphics3DModels3DLimits& value) noexcept {
            Limits result;
            result.maxJsonBytes = value.maxJsonBytes;
            result.maxJsonDepth = value.maxJsonDepth;
            result.maxNodeDepth = value.maxNodeDepth;
            result.maxJointSets = value.maxJointSets;
            result.maxBufferBytes = value.maxBufferBytes;
            result.maxValueBytes = value.maxValueBytes;
            result.maxDataUriBytes = value.maxDataUriBytes;
            result.maxImageBytes = value.maxImageBytes;
            result.maxAudioBytes = value.maxAudioBytes;
            result.maxLightProfileBytes = value.maxLightProfileBytes;
            result.maxShaderBytes = value.maxShaderBytes;
            result.maxFileBytes = value.maxFileBytes;
            result.maxObjects = value.maxObjects;
            result.next = value.header.next;
            return result;
        }
    };

    // How `decode` reads a glTF file. A struct of zeros reads it as the asset type `model3d` does.
    struct DecodeOptions {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_MODELS3D_DECODE_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.Models3D.DecodeOptions";

        std::string_view name{};
        bool keepData{};
        bool mergeStatic{};
        Models3DClient::Limits limits{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DModels3DDecodeOptions toC(const DecodeOptions& value) noexcept {
            HaylenGraphics3DModels3DDecodeOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.keepData = value.keepData;
            result.mergeStatic = value.mergeStatic;
            result.limits = Models3DClient::Limits::toC(value.limits);
            return result;
        }
        [[nodiscard]] static DecodeOptions fromC(const HaylenGraphics3DModels3DDecodeOptions& value) noexcept {
            DecodeOptions result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.keepData = value.keepData;
            result.mergeStatic = value.mergeStatic;
            result.limits = Models3DClient::Limits::fromC(value.limits);
            result.next = value.header.next;
            return result;
        }
    };

    // How a decode ended.
    struct Decoded {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_MODELS3D_DECODED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.Models3D.Decoded";

        Models3DClient::Outcome outcome{};
        HaylenHandle model{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DModels3DDecoded toC(const Decoded& value) noexcept {
            HaylenGraphics3DModels3DDecoded result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.outcome = static_cast<std::uint32_t>(value.outcome);
            result.model = value.model;
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Decoded fromC(const HaylenGraphics3DModels3DDecoded& value) noexcept {
            Decoded result;
            result.outcome = static_cast<Models3DClient::Outcome>(value.outcome);
            result.model = value.model;
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // What a model holds.
    struct Description {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_MODELS3D_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.Models3D.Description";

        std::uint32_t meshes{};
        std::uint32_t materials{};
        std::uint32_t textures{};
        std::uint32_t nodes{};
        std::uint32_t clips{};
        bool skinned{};
        haylen::math::Box3D bounds{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DModels3DDescription toC(const Description& value) noexcept {
            HaylenGraphics3DModels3DDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.meshes = value.meshes;
            result.materials = value.materials;
            result.textures = value.textures;
            result.nodes = value.nodes;
            result.clips = value.clips;
            result.skinned = value.skinned;
            result.bounds = haylen::core::ContractValues::toC(value.bounds);
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenGraphics3DModels3DDescription& value) noexcept {
            Description result;
            result.meshes = value.meshes;
            result.materials = value.materials;
            result.textures = value.textures;
            result.nodes = value.nodes;
            result.clips = value.clips;
            result.skinned = value.skinned;
            result.bounds = haylen::core::ContractValues::fromC(value.bounds);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics3d.Models3D";

    Models3DClient() = default;
    explicit Models3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DModels3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Models3DClient::Options& options) const {
        const HaylenGraphics3DModels3DOptions optionsValue = Models3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void decode(varn_dataview* encoded, const Models3DClient::DecodeOptions& options, HaylenOwner owner, HaylenCallback decoded) const {
        const HaylenGraphics3DModels3DDecodeOptions optionsValue = Models3DClient::DecodeOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->decode(self, encoded, &optionsValue, owner, decoded, failure.getError());
        failure.check(code, kName, "decode");
    }

    [[nodiscard]] Models3DClient::Description describe(HaylenHandle model) const {
        HaylenGraphics3DModels3DDescription result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->describe(self, model, &result, failure.getError());
        failure.check(code, kName, "describe");
        return Models3DClient::Description::fromC(result);
    }

    [[nodiscard]] HaylenHandle getMesh(HaylenHandle model, std::uint32_t mesh, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getMesh(self, model, mesh, owner, &result, failure.getError());
        failure.check(code, kName, "getMesh");
        return result;
    }

    [[nodiscard]] HaylenHandle getMaterial(HaylenHandle model, std::uint32_t material, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getMaterial(self, model, material, owner, &result, failure.getError());
        failure.check(code, kName, "getMaterial");
        return result;
    }

    [[nodiscard]] std::uint32_t findMaterial(HaylenHandle model, std::string_view name) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findMaterial(self, model, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "findMaterial");
        return result;
    }

    [[nodiscard]] std::uint64_t instantiate(HaylenHandle model, std::uint64_t tree, std::uint64_t parent) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->instantiate(self, model, tree, parent, &result, failure.getError());
        failure.check(code, kName, "instantiate");
        return result;
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle model) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, model, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, owner, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return result;
    }

    void release(HaylenHandle model) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, model, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenGraphics3DModels3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Models3DClient::Outcome> : EnumTable<haylen::graphics3d::Models3DClient::Outcome> {
    static constexpr std::array<Entry, 2> kNames{{{"completed", Value::Completed}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
