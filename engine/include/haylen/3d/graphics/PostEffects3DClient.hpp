// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `b13a3e9157acf0772ab4177f58d2ac64b5242da6c656b18de5274b5e49d6632d`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics3d {

// The client of the service `haylen.graphics3d.PostEffects3D`, which calls the table of its provider. The effects of the post chain that plugins add, each a shader that runs at a stage of the chain of the views whose cameras name it in `post.effects`, such as a vignette or scanlines at the stage of the display or a glow made of passes on smaller images.
class PostEffects3DClient final {
  public:
    // Where an effect runs in the post chain of a view.
    enum class Stage : std::uint32_t {
        Scene,
        Lens,
        Display,
        Output,
    };

    // A pass of an effect, which reads the image of the pass before it, the first one the image of the view, while the last one draws the result at the size of the view.
    struct Pass {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_POST_EFFECTS3D_PASS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.PostEffects3D.Pass";

        std::span<const HaylenString> features{};
        std::uint32_t scale{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DPostEffects3DPass toC(const Pass& value) noexcept {
            HaylenGraphics3DPostEffects3DPass result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.features = value.features.data();
            result.featuresCount = value.features.size();
            result.scale = value.scale;
            return result;
        }
        [[nodiscard]] static Pass fromC(const HaylenGraphics3DPostEffects3DPass& value) noexcept {
            Pass result;
            result.features = value.featuresCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.features, value.featuresCount);
            result.scale = value.scale;
            result.next = value.header.next;
            return result;
        }
    };

    // How an effect runs.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_POST_EFFECTS3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.PostEffects3D.Options";

        std::span<const std::byte> shader{};
        PostEffects3DClient::Stage stage{};
        std::span<const HaylenGraphics3DPostEffects3DPass> passes{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DPostEffects3DOptions toC(const Options& value) noexcept {
            HaylenGraphics3DPostEffects3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.shader = haylen::core::ContractValues::toC(value.shader);
            result.stage = static_cast<std::uint32_t>(value.stage);
            result.passes = value.passes.data();
            result.passesCount = value.passes.size();
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenGraphics3DPostEffects3DOptions& value) noexcept {
            Options result;
            result.shader = haylen::core::ContractValues::fromC(value.shader);
            result.stage = static_cast<PostEffects3DClient::Stage>(value.stage);
            result.passes = value.passesCount == 0 ? std::span<const HaylenGraphics3DPostEffects3DPass>() : std::span<const HaylenGraphics3DPostEffects3DPass>(value.passes, value.passesCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics3d.PostEffects3D";

    PostEffects3DClient() = default;
    explicit PostEffects3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DPostEffects3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, const PostEffects3DClient::Options& options, HaylenOwner owner) const {
        const HaylenGraphics3DPostEffects3DOptions optionsValue = PostEffects3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), &optionsValue, owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle effect) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, effect, failure.getError());
        failure.check(code, kName, "remove");
    }

    void set(HaylenHandle effect, std::string_view name, std::span<const float> values) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->set(self, effect, haylen::core::ContractValues::toC(name), values.data(), values.size(), failure.getError());
        failure.check(code, kName, "set");
    }

  private:
    const HaylenGraphics3DPostEffects3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::PostEffects3DClient::Stage> : EnumTable<haylen::graphics3d::PostEffects3DClient::Stage> {
    static constexpr std::array<Entry, 4> kNames{{{"scene", Value::Scene}, {"lens", Value::Lens}, {"display", Value::Display}, {"output", Value::Output}}};
};

} // namespace haylen::core
