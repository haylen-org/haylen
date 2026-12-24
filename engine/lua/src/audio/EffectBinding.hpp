#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/audio/Analyzer.hpp"
#include "haylen/audio/Bitcrusher.hpp"
#include "haylen/audio/Chorus.hpp"
#include "haylen/audio/Compressor.hpp"
#include "haylen/audio/Delay.hpp"
#include "haylen/audio/Distortion.hpp"
#include "haylen/audio/EarlyReflections.hpp"
#include "haylen/audio/Effect.hpp"
#include "haylen/audio/EffectFactory.hpp"
#include "haylen/audio/FilterEffect.hpp"
#include "haylen/audio/Flanger.hpp"
#include "haylen/audio/Gain.hpp"
#include "haylen/audio/Limiter.hpp"
#include "haylen/audio/PitchShift.hpp"
#include "haylen/audio/Reverb.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua {

template <> struct Type<haylen::audio::FilterEffect> {
    static constexpr const char* kName = "haylen.FilterEffect";
    using Storage = std::shared_ptr<haylen::audio::FilterEffect>;
};

template <> struct Type<haylen::audio::Delay> {
    static constexpr const char* kName = "haylen.Delay";
    using Storage = std::shared_ptr<haylen::audio::Delay>;
};

template <> struct Type<haylen::audio::Reverb> {
    static constexpr const char* kName = "haylen.Reverb";
    using Storage = std::shared_ptr<haylen::audio::Reverb>;
};

template <> struct Type<haylen::audio::EarlyReflections> {
    static constexpr const char* kName = "haylen.EarlyReflections";
    using Storage = std::shared_ptr<haylen::audio::EarlyReflections>;
};

template <> struct Type<haylen::audio::Limiter> {
    static constexpr const char* kName = "haylen.Limiter";
    using Storage = std::shared_ptr<haylen::audio::Limiter>;
};

template <> struct Type<haylen::audio::Analyzer> {
    static constexpr const char* kName = "haylen.Analyzer";
    using Storage = std::shared_ptr<haylen::audio::Analyzer>;
};

template <> struct Type<haylen::audio::Compressor> {
    static constexpr const char* kName = "haylen.Compressor";
    using Storage = std::shared_ptr<haylen::audio::Compressor>;
};

template <> struct Type<haylen::audio::Distortion> {
    static constexpr const char* kName = "haylen.Distortion";
    using Storage = std::shared_ptr<haylen::audio::Distortion>;
};

template <> struct Type<haylen::audio::Chorus> {
    static constexpr const char* kName = "haylen.Chorus";
    using Storage = std::shared_ptr<haylen::audio::Chorus>;
};

template <> struct Type<haylen::audio::Flanger> {
    static constexpr const char* kName = "haylen.Flanger";
    using Storage = std::shared_ptr<haylen::audio::Flanger>;
};

template <> struct Type<haylen::audio::Gain> {
    static constexpr const char* kName = "haylen.Gain";
    using Storage = std::shared_ptr<haylen::audio::Gain>;
};

template <> struct Type<haylen::audio::PitchShift> {
    static constexpr const char* kName = "haylen.PitchShift";
    using Storage = std::shared_ptr<haylen::audio::PitchShift>;
};

template <> struct Type<haylen::audio::Bitcrusher> {
    static constexpr const char* kName = "haylen.Bitcrusher";
    using Storage = std::shared_ptr<haylen::audio::Bitcrusher>;
};

} // namespace haylen::lua

namespace haylen::lua::audio {

// Installs the classes of the built-in effects of `haylen.audio`, whose parameters are properties that tweens animate natively, and reads the chains of effects that a list of effects and descriptions makes.
class EffectBinding final {
  public:
    static void install(lua_State* L);

    // Creates an effect with `newEffect(kind, options)`.
    static int newEffect(lua_State* L);

    // Creates the effects of a chain with `newEffects(list)` and returns them in order, with the named ones also under their names.
    static int newEffects(lua_State* L);

    // Returns the effects of the list at the index, each an effect or a description table `{kind, name, ...}` that makes one. The sentence names the list in the error of a wrong entry.
    [[nodiscard]] static std::vector<std::shared_ptr<haylen::audio::Effect>> readChain(lua_State* L, int index, const char* sentence);

    // Returns the effect of any effect class at the index, or null for another value.
    [[nodiscard]] static std::shared_ptr<haylen::audio::Effect> test(lua_State* L, int index);

    // Returns the effect of any effect class at the index, or raises an argument error.
    [[nodiscard]] static std::shared_ptr<haylen::audio::Effect> check(lua_State* L, int index);
    static void push(lua_State* L, const std::shared_ptr<haylen::audio::Effect>& effect);

  private:
    // The classes of the effects that Lua knows, which the lookups of an effect try in order.
    template <typename... T> struct Classes {
        [[nodiscard]] static std::shared_ptr<haylen::audio::Effect> test(lua_State* L, int index) {
            std::shared_ptr<haylen::audio::Effect> effect;
            ((effect = effect ? effect : testOne<T>(L, index)), ...);
            return effect;
        }
        [[nodiscard]] static bool push(lua_State* L, const std::shared_ptr<haylen::audio::Effect>& effect) {
            return (pushOne<T>(L, effect) || ...);
        }
    };
    using Known = Classes<haylen::audio::FilterEffect, haylen::audio::Delay, haylen::audio::Reverb, haylen::audio::EarlyReflections, haylen::audio::Limiter, haylen::audio::Analyzer, haylen::audio::Compressor, haylen::audio::Distortion, haylen::audio::Chorus, haylen::audio::Flanger, haylen::audio::Gain, haylen::audio::PitchShift, haylen::audio::Bitcrusher>;

    // The options of an effect in the table of a script, or none for a value that is no table. The extra names are the ones that the table holds next to the options.
    class TableOptions final : public haylen::audio::EffectFactory::Options {
      public:
        TableOptions(lua_State* L, int index, lua::Table::FieldNames extra) noexcept : state(L), table(index), extraNames(extra) {}

        void require(std::span<const std::string_view> names) override;
        void read(const char* name, float& value) const override;
        void read(const char* name, std::uint32_t& value) const override;
        void read(const char* name, haylen::audio::Distortion::Shape& value) const override;

      private:
        lua_State* state;
        int table;
        lua::Table::FieldNames extraNames;
        std::optional<lua::Options> options;
    };

    static constexpr std::array<std::string_view, 2> kEntryFields{"kind", "name"};

    template <typename T> [[nodiscard]] static std::shared_ptr<haylen::audio::Effect> testOne(lua_State* L, int index) {
        if (lua::Userdata::test<T>(L, index) == nullptr) {
            return nullptr;
        }

        return lua::Userdata::checkShared<T>(L, index);
    }
    template <typename T> [[nodiscard]] static bool pushOne(lua_State* L, const std::shared_ptr<haylen::audio::Effect>& effect) {
        std::shared_ptr<T> typed = std::dynamic_pointer_cast<T>(effect);
        if (!typed) {
            return false;
        }

        lua::Stack::push(L, std::move(typed));
        return true;
    }

    // Makes the effect of the kind from the options at the index, a table or nothing.
    [[nodiscard]] static std::shared_ptr<haylen::audio::Effect> make(lua_State* L, std::string_view kind, int index, lua::Table::FieldNames extra);

    static int reduction(lua_State* L);
    static int compressorReduction(lua_State* L);
    static int frequencies(lua_State* L);
    static int waveform(lua_State* L);

    static int filterKind(lua_State* L);

    template <typename T> static int attached(lua_State* L);
    template <typename T> static int tail(lua_State* L);
};

} // namespace haylen::lua::audio
