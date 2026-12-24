#include "haylen/lua/modules/AssetsModule.hpp"
#include "haylen/core/Failure.hpp"

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "assets/Asset.hpp"
#include "assets/AssetsBinding.hpp"
#include "assets/PluginAsset.hpp"
#include "assets/ScriptedAsset.hpp"
#include "graphics/ImageBinding.hpp"
#include "haylen/assets/ContractAsset.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "text/FontBinding.hpp"

namespace haylen::lua::modules {

// The fonts of the text plugin, bitmap and grid fonts among them, reach Lua as the fonts they are, a font family file as the family it describes, and a color table as the volume texture it is.
AssetsModule::AssetsModule() {
    // clang-format off
    for (const char* type : {"texture", "colorLut"}) {
        addPusher<haylen::graphics::Texture>(type, [](lua_State* L, const haylen::graphics::Texture& texture) { Stack::push(L, texture); });
    }
    addPusher<std::shared_ptr<haylen::graphics::Image>>("image", [](lua_State* L, const std::shared_ptr<haylen::graphics::Image>& image) { Userdata::emplace<haylen::graphics::Image>(L, image); });
    for (const char* type : {"font", "bitmapFont", "gridFont"}) {
        addPusher<std::shared_ptr<haylen::text::Font>>(type, [](lua_State* L, const std::shared_ptr<haylen::text::Font>& font) { Stack::push(L, font); });
    }
    addPusher<std::shared_ptr<haylen::text::FontFamily>>("fontFamily", [](lua_State* L, const std::shared_ptr<haylen::text::FontFamily>& family) { Stack::push(L, family); });
    addPusher<haylen::graphics::Shader>("shader", [](lua_State* L, const haylen::graphics::Shader& shader) { Stack::push(L, shader); });
    addPusher<haylen::graphics::VectorImage>("vectorImage", [](lua_State* L, const haylen::graphics::VectorImage& image) { Stack::push(L, image); });
    addPusher<std::shared_ptr<const haylen::core::Json>>("json", [](lua_State* L, const std::shared_ptr<const haylen::core::Json>& json) { JsonConverter::push(L, *json); });
    pluginForm = makeForm<std::shared_ptr<haylen::assets::ContractAsset>>([](lua_State* L, const std::shared_ptr<haylen::assets::ContractAsset>& asset) { Userdata::emplace<lua::assets::Asset>(L, std::make_shared<lua::assets::PluginAsset>(asset)); });
    // clang-format on
}

void AssetsModule::install(haylen::core::Engine&, lua_State* L) {
    lua::assets::AssetsBinding::install(L);
}

void AssetsModule::stop(haylen::core::Engine&) {
    loading.clear();
    lifetime.end();
}

// Every asset type of Lua hands out the same kind of value, so a name keeps its form once a type of Lua has it.
void AssetsModule::addScriptedForm(const std::string& type) {
    if (const auto found = forms.find(type); found != forms.end()) {
        if (!found->second.scripted) {
            throw std::invalid_argument("The asset type \"" + type + "\" belongs to the engine or to a plugin, so an asset type of Lua takes another name.");
        }

        return;
    }

    addPusher<std::shared_ptr<lua::assets::ScriptedAsset>>(type, [](lua_State* L, const std::shared_ptr<lua::assets::ScriptedAsset>& asset) { Userdata::emplace<lua::assets::Asset>(L, asset); });
    forms.at(type).scripted = true;
}

void AssetsModule::reject(const Promise& promise, const haylen::assets::LoadError& error, const std::string& path) {
    const haylen::assets::LoadError::Problem problem = error.getProblem();
    haylen::core::Failure failure{
        .code = std::string(haylen::core::EnumNames<haylen::assets::LoadError::Problem>::name(problem)),
        .message = error.what(),
        .data = {{"path", path}},
    };
    if (problem == haylen::assets::LoadError::Problem::Cancelled) {
        promise.rejectHandled(std::move(failure));
        return;
    }

    promise.reject(std::move(failure));
}

void AssetsModule::addForm(std::string type, Form form) {
    if (forms.contains(type)) {
        throw std::invalid_argument("The asset type \"" + type + "\" has a form in Lua already, so a module adds it once.");
    }

    forms.emplace(std::move(type), std::move(form));
}

const AssetsModule::Form& AssetsModule::getForm(const haylen::assets::Manager& assets, std::string_view type) const {
    if (const auto found = forms.find(std::string(type)); found != forms.end()) {
        return found->second;
    }

    if (const auto found = forms.find(assets.getKind(type)); found != forms.end()) {
        return found->second;
    }

    if (assets.handsOut<std::shared_ptr<haylen::assets::ContractAsset>>(type)) {
        return pluginForm;
    }

    throw std::logic_error("The asset type \"" + std::string(type) + "\" loads, but no Lua module of the app gives it a form in Lua. Add a module that gives assets of this type a form in Lua.");
}

void AssetsModule::load(lua_State* L, std::string_view type, Source source, const haylen::core::Json& options) const {
    haylen::assets::Manager& assets = Runtime::getEngine(L).getAssets();
    const Form& form = getForm(assets, type);
    form.load(L, assets, type, std::move(source), options);
}

// The load gives up through a cancellation of its own, which the tie ends when the owner or the cancellation of the call ends first.
void AssetsModule::loadAsync(lua_State* L, std::string_view type, Source source, const haylen::core::Json& options, int tieOptions, std::string_view function) const {
    haylen::core::Engine& engine = Runtime::getEngine(L);
    const Form& form = getForm(engine.getAssets(), type);
    const Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    promise.tie(L, tieOptions, function, [cancellation] { cancellation->end(); });
    promise.push(L);
    if (!promise.isSettled()) {
        form.loadAsync(engine.getAssets(), type, std::move(source), options, cancellation->getLifetime(), promise);
    }
}

} // namespace haylen::lua::modules
