from pathlib import Path

from haylen.model.engine_part import EnginePart
from haylen.native.engine_part_list import EnginePartList


class EnginePartListTest:
    def test_lists_the_entries_of_the_engine_parts_in_load_order(self):
        parts = (EnginePart("camera-kit", Path("/plugins/camera-kit/engine"), "haylen_plugin_camera_kit"), EnginePart("maps", Path("/plugins/maps/engine"), "haylen_plugin_maps"))

        source = EnginePartList.source(parts)

        assert 'extern "C" HaylenResult haylen_plugin_camera_kit(const HaylenKernel* kernel, HaylenPluginDefinition* definition);' in source
        assert 'static constexpr std::array<Entry, 2> kEntries{{{"camera-kit", &haylen_plugin_camera_kit}, {"maps", &haylen_plugin_maps}}};' in source
        assert "std::span<const AppPlugins::Entry> AppPlugins::getEntries() {" in source

    def test_an_app_without_engine_parts_lists_none(self):
        source = EnginePartList.source(())

        assert "    return {};" in source
        assert "extern" not in source and "<array>" not in source
