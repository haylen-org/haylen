import re

from haylen.core.repository import Repository
from haylen.model.app_manifest import AppManifest
from haylen.model.built_in_plugins import BuiltInPlugins
from tests.support.tooling_fixture import ToolingFixture


class BuiltInPluginsTest:
    ENGINE_ENTRY = re.compile(r'\{\.id = "([a-z0-9.]+)"(?:, \.needs = \{([^}]*)\})?(, \.offByDefault = true)?\}')
    CMAKE_PLUGIN = re.compile(r"haylen_add_plugin\(([a-z0-9.]+) CLASS (\S+) HEADER (\S+)(?: NEEDS ([a-z0-9. ]+?))?(?: CALLS [a-z0-9. ]+?)?(?: LIBRARIES [^\n]*?)? SOURCES")
    LUA_ENTRY = re.compile(r'\{\.name = "([a-z0-9.]+)", \.plugin = "([a-z0-9.]+)"\}')
    CMAKE_MODULE = re.compile(r"haylen_add_plugin_module\(([a-z0-9.]+) PLUGIN ([a-z0-9.]+) CLASS (\S+) HEADER (\S+) SOURCES")

    @staticmethod
    def read(path: str) -> str:
        return (Repository.ROOT / path).read_text(encoding="utf-8")

    def test_the_engine_holds_the_optional_plugins_of_the_tooling(self):
        engine = [
            (found.group(1), tuple(re.findall(r'"([a-z0-9.]+)"', found.group(2) or "")), found.group(3) is not None)
            for found in BuiltInPluginsTest.ENGINE_ENTRY.finditer(BuiltInPluginsTest.read("engine/src/plugins/BuiltInPlugins.cpp"))
        ]
        assert engine == [(plugin.id, plugin.needs, plugin.off_by_default) for plugin in BuiltInPlugins.ALL]

        placed = re.findall(r'addLinked\(set, linked, "([a-z0-9.]+)"\)', BuiltInPluginsTest.read("engine/src/plugins/BuiltInPlugins.cpp"))
        assert sorted(placed) == sorted(plugin.id for plugin in BuiltInPlugins.ALL)

    def test_the_build_makes_a_library_of_every_optional_plugin(self):
        build = [
            (found.group(1), found.group(2), found.group(3), tuple((found.group(4) or "").split()))
            for found in BuiltInPluginsTest.CMAKE_PLUGIN.finditer(BuiltInPluginsTest.read("engine/CMakeLists.txt"))
        ]
        # The library of an optional plugin links those of the optional plugins it builds on, while the engine itself holds every other plugin, such as the audio.
        optional = {plugin.id for plugin in BuiltInPlugins.ALL}
        linked = [tuple(need for need in plugin.needs if need in optional) for plugin in BuiltInPlugins.ALL]
        assert build == [(plugin.id, plugin.cpp_class, plugin.header, needs) for plugin, needs in zip(BuiltInPlugins.ALL, linked, strict=True)]

    def test_the_lua_layer_holds_the_modules_of_the_optional_plugins(self):
        modules = [(module.name, plugin.id, module.cpp_class, module.header) for plugin in BuiltInPlugins.ALL for module in plugin.modules]
        lua = [(found.group(1), found.group(2)) for found in BuiltInPluginsTest.LUA_ENTRY.finditer(BuiltInPluginsTest.read("engine/lua/include/haylen/lua/AppModules.hpp"))]
        assert lua == [(name, plugin) for name, plugin, _, _ in modules]

        build = [found.groups() for found in BuiltInPluginsTest.CMAKE_MODULE.finditer(BuiltInPluginsTest.read("engine/lua/CMakeLists.txt"))]
        assert build == modules

    def test_a_removal_takes_the_plugins_that_build_on_the_plugin_along(self, tmp_path):
        app = AppManifest.load(ToolingFixture(tmp_path).app({"engine": {"remove": ["haylen.physics2d", "haylen.audio.vorbis"]}}))

        kept = [plugin.id for plugin in BuiltInPlugins.kept(app)]

        assert "haylen.physics2d.box2d" not in kept and "haylen.particles2d" not in kept and "haylen.audio.vorbis" not in kept
        assert kept[0] == "haylen.navigation2d"
        assert "haylen.physics3d.jolt" in kept and "haylen.audio.miniaudio" in kept
