from pathlib import Path

from haylen.model.engine_part import EnginePart
from haylen.native.engine_part_list import EnginePartList


class EnginePartListTest:
    def test_lists_the_entries_of_the_engine_parts_in_load_order(self):
        parts = (EnginePart("camera-kit", "haylen_plugin_camera_kit", Path("/plugins/camera-kit/engine"), None, ()), EnginePart("maps", "haylen_plugin_maps", Path("/plugins/maps/engine"), None, ()))

        source = EnginePartList.source(parts)

        assert 'extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_camera_kit(const HaylenKernel* kernel, HaylenPluginDefinition* definition);' in source
        assert 'static constexpr std::array<Entry, 2> kEntries{{{"camera-kit", &haylen_plugin_camera_kit}, {"maps", &haylen_plugin_maps}}};' in source
        assert "std::span<const AppPlugins::Entry> AppPlugins::getEntries() {" in source

    def test_declares_every_entry_with_the_export_macro_of_the_contract(self):
        parts = (EnginePart("camera-kit", "haylen_plugin_camera_kit", Path("/plugins/camera-kit/engine"), None, ()), EnginePart("maps", "haylen_plugin_maps", Path("/plugins/maps/engine"), None, ()))

        declarations = [line for line in EnginePartList.source(parts).splitlines() if line.startswith('extern "C"')]

        assert len(declarations) == 2
        assert all(line.startswith('extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_') for line in declarations)

    def test_an_app_without_engine_parts_lists_none(self):
        source = EnginePartList.source(())

        assert "    return {};" in source
        assert "extern" not in source and "<array>" not in source
