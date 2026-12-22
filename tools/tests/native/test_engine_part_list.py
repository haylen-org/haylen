import re
from pathlib import Path
from types import MappingProxyType

import pytest

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.model.app_manifest import AppManifest
from haylen.model.built_in_plugins import BuiltInPlugins
from haylen.model.engine_part import EnginePart
from haylen.model.plugin_parameter import PluginParameter
from haylen.native.engine_part_list import EnginePartList
from tests.support.tooling_fixture import ToolingFixture


class EnginePartListTest:
    @staticmethod
    def app(tmp_path: Path, document: dict) -> AppManifest:
        return AppManifest.load(ToolingFixture(tmp_path).app(document))

    @staticmethod
    def cpp_app(tmp_path: Path) -> AppManifest:
        """A C++ app without Lua, whose list holds the engine parts alone."""
        folder = ToolingFixture(tmp_path).app({"kind": "cpp", "cpp": {"sources": ["src"]}})
        (folder / "src").mkdir()
        return AppManifest.load(folder)

    PARTS = (
        EnginePart("camera-kit", "haylen_plugin_camera_kit", None, Path("/plugins/camera-kit/engine"), None, ()),
        EnginePart("maps", "haylen_plugin_maps", None, Path("/plugins/maps/engine"), None, ()),
    )

    def test_lists_the_entries_of_the_engine_parts_in_load_order(self, tmp_path):
        source = EnginePartList.source(EnginePartListTest.PARTS, (), EnginePartListTest.cpp_app(tmp_path))

        assert 'extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_camera_kit(const HaylenKernel* kernel, HaylenPluginDefinition* definition);' in source
        assert 'static constexpr std::array<Entry, 2> kEntries{{{"camera-kit", &haylen_plugin_camera_kit}, {"maps", &haylen_plugin_maps}}};' in source
        assert "std::span<const haylen::core::AppPlugins::Entry> haylen::core::AppPlugins::getEntries() {" in source

    def test_lists_the_plugins_of_the_process_with_their_scope_and_the_services_chosen_for_them(self, tmp_path):
        studio = EnginePart("studio-clipboard", None, "haylen_plugin_studio_clipboard_process", Path("/plugins/studio-clipboard/engine"), None, (), ("haylen.platform.Clipboard",))
        timer = EnginePart("timer", "haylen_plugin_timer", "haylen_plugin_timer_process", Path("/plugins/timer/engine"), None, ())

        source = EnginePartList.source((studio, timer), (), EnginePartListTest.cpp_app(tmp_path))

        assert '    static constexpr std::array<std::string_view, 1> kStudioClipboardChooses{"haylen.platform.Clipboard"};' in source
        assert 'extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_timer_process(const HaylenKernel* kernel, HaylenPluginDefinition* definition);' in source
        assert (
            '{"studio-clipboard", &haylen_plugin_studio_clipboard_process, haylen::core::PluginDefinition::Scope::Process, kStudioClipboardChooses}, {"timer", &haylen_plugin_timer}, {"timer", &haylen_plugin_timer_process, haylen::core::PluginDefinition::Scope::Process}'
            in source
        )

    def test_hands_each_part_the_values_of_its_parameters_with_the_secrets_that_reach_it(self, tmp_path):
        secret = PluginParameter("key", "string", "The key of the client.", None, False, False, None, "CAMERA_KIT_KEY", True)
        camera = EnginePart(
            "camera-kit",
            "haylen_plugin_camera_kit",
            None,
            Path("/plugins/camera-kit/engine"),
            None,
            (),
            parameters=MappingProxyType({"label": 'Say "hi"'}),
            secrets=(EnginePart.Secret("key", secret, "client-key"),),
        )
        timer = EnginePart("timer", "haylen_plugin_timer", "haylen_plugin_timer_process", Path("/plugins/timer/engine"), None, (), parameters=MappingProxyType({"period": 2}))

        source = EnginePartList.source((camera, timer), (), EnginePartListTest.cpp_app(tmp_path))

        assert '    static constexpr std::string_view kCameraKitParameters{"{\\"key\\":\\"client-key\\",\\"label\\":\\"Say \\\\\\"hi\\\\\\"\\"}"};' in source
        assert '{"camera-kit", &haylen_plugin_camera_kit, haylen::core::PluginDefinition::Scope::Engine, {}, kCameraKitParameters}' in source
        assert (
            '{"timer", &haylen_plugin_timer, haylen::core::PluginDefinition::Scope::Engine, {}, kTimerParameters}, {"timer", &haylen_plugin_timer_process, haylen::core::PluginDefinition::Scope::Process, {}, kTimerParameters}'
            in source
        )

    def test_a_required_secret_that_the_environment_lacks_stops_the_list(self, tmp_path):
        secret = PluginParameter("key", "string", "The key of the client.", None, True, False, None, "CAMERA_KIT_KEY", True)
        camera = EnginePart("camera-kit", "haylen_plugin_camera_kit", None, Path("/plugins/camera-kit/engine"), None, (), secrets=(EnginePart.Secret("key", secret, None),))

        with pytest.raises(
            InvalidManifestError, match=re.escape('The secret parameter "key" of the plugin "camera-kit" takes its value from the environment variable "CAMERA_KIT_KEY", which is not set.')
        ):
            EnginePartList.source((camera,), (), EnginePartListTest.cpp_app(tmp_path))

    def test_declares_every_entry_with_the_export_macro_of_the_contract(self, tmp_path):
        declarations = [line for line in EnginePartList.source(EnginePartListTest.PARTS, (), EnginePartListTest.cpp_app(tmp_path)).splitlines() if line.startswith('extern "C"')]

        assert len(declarations) == 2
        assert all(line.startswith('extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_') for line in declarations)

    def test_an_app_without_engine_parts_or_optional_plugins_lists_none(self, tmp_path):
        source = EnginePartList.source((), (), EnginePartListTest.cpp_app(tmp_path))

        assert source.count("    return {};") == 2
        assert "extern" not in source and "AppModules" not in source

    def test_lists_the_optional_plugins_that_the_app_keeps_with_their_lua_modules(self, tmp_path):
        kept = tuple(plugin for plugin in BuiltInPlugins.ALL if plugin.id in ("haylen.physics2d", "haylen.physics2d.box2d"))

        source = EnginePartList.source((), kept, EnginePartListTest.app(tmp_path, {}))

        assert "#include <haylen/2d/physics/box2d/Box2DPlugin.hpp>" in source
        assert (
            'static constexpr std::array<BuiltIn, 2> kBuiltIns{{{"haylen.physics2d", &createBuiltIn<haylen::physics2d::Physics2DPlugin>}, {"haylen.physics2d.box2d", &createBuiltIn<haylen::physics2d::box2d::Box2DPlugin>}}};'
            in source
        )
        assert 'static constexpr std::array<Entry, 1> kEntries{{{"haylen.physics2d", &create<haylen::lua::modules::Physics2DModule>}}};' in source
        assert "Graphics3D" not in source

    def test_the_app_of_a_language_runtime_defines_an_application_that_refuses_lua_and_cpp_apps(self, tmp_path):
        source = EnginePartList.source(EnginePartListTest.PARTS, (), EnginePartListTest.app(tmp_path, {"kind": "tiny"}))

        assert "std::unique_ptr<haylen::core::Application> haylen::core::Application::create() {" in source
        assert 'throw std::invalid_argument("This app plays only the apps of the kind \\"tiny\\" of its language runtime, so it plays no Lua or C++ app.' in source
        assert "void haylen::core::Application::configureProcess(haylen::core::PluginSet&) {}" in source
        assert "#include <haylen/core/PluginSet.hpp>" in source and "AppModules" not in source
