from pathlib import Path

from haylen.model.built_in_plugins import BuiltInPlugins
from haylen.model.engine_part import EnginePart
from haylen.native.engine_part_list import EnginePartList


class EnginePartListTest:
    PARTS = (EnginePart("camera-kit", "haylen_plugin_camera_kit", Path("/plugins/camera-kit/engine"), None, ()), EnginePart("maps", "haylen_plugin_maps", Path("/plugins/maps/engine"), None, ()))

    def test_lists_the_entries_of_the_engine_parts_in_load_order(self):
        source = EnginePartList.source(EnginePartListTest.PARTS, (), False)

        assert 'extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_camera_kit(const HaylenKernel* kernel, HaylenPluginDefinition* definition);' in source
        assert 'static constexpr std::array<Entry, 2> kEntries{{{"camera-kit", &haylen_plugin_camera_kit}, {"maps", &haylen_plugin_maps}}};' in source
        assert "std::span<const haylen::core::AppPlugins::Entry> haylen::core::AppPlugins::getEntries() {" in source

    def test_lists_a_part_of_the_process_with_its_scope_and_the_services_chosen_for_it(self):
        studio = EnginePart("studio-clipboard", "haylen_plugin_studio_clipboard", Path("/plugins/studio-clipboard/engine"), None, (), "process", ("haylen.platform.Clipboard",))
        timer = EnginePart("timer", "haylen_plugin_timer", Path("/plugins/timer/engine"), None, (), "process")

        source = EnginePartList.source((studio, timer), (), False)

        assert '    static constexpr std::array<std::string_view, 1> kStudioClipboardChooses{"haylen.platform.Clipboard"};' in source
        assert (
            '{"studio-clipboard", &haylen_plugin_studio_clipboard, haylen::core::PluginDefinition::Scope::Process, kStudioClipboardChooses}, {"timer", &haylen_plugin_timer, haylen::core::PluginDefinition::Scope::Process}'
            in source
        )

    def test_declares_every_entry_with_the_export_macro_of_the_contract(self):
        declarations = [line for line in EnginePartList.source(EnginePartListTest.PARTS, (), False).splitlines() if line.startswith('extern "C"')]

        assert len(declarations) == 2
        assert all(line.startswith('extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_') for line in declarations)

    def test_an_app_without_engine_parts_or_optional_plugins_lists_none(self):
        source = EnginePartList.source((), (), False)

        assert source.count("    return {};") == 2
        assert "extern" not in source and "AppModules" not in source

    def test_lists_the_optional_plugins_that_the_app_keeps_with_their_lua_modules(self):
        kept = tuple(plugin for plugin in BuiltInPlugins.ALL if plugin.id in ("haylen.physics2d", "haylen.physics2d.box2d"))

        source = EnginePartList.source((), kept, True)

        assert "#include <haylen/2d/physics/box2d/Box2DPlugin.hpp>" in source
        assert (
            'static constexpr std::array<BuiltIn, 2> kBuiltIns{{{"haylen.physics2d", &createBuiltIn<haylen::physics2d::Physics2DPlugin>}, {"haylen.physics2d.box2d", &createBuiltIn<haylen::physics2d::box2d::Box2DPlugin>}}};'
            in source
        )
        assert 'static constexpr std::array<Entry, 1> kEntries{{{"haylen.physics2d", &create<haylen::lua::modules::Physics2DModule>}}};' in source
        assert "Graphics3D" not in source
