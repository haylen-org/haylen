import re
from pathlib import PurePosixPath

from tests.support.engine_sources import EngineSources


class PluginBoundaryTest:
    """Each plugin lives in the folder of the subsystem that it wires into the engine as a `final` class, so a plugin replaces a part of the engine through its service and never by deriving from it, the folder `plugins` holds only the plugin set, which adds the built-in plugins to every engine, and a plugin whose header stays private to its folder is reached only from that folder and from the places that add plugins to a set, so every other folder reaches a plugin through its service and its public header."""

    PLUGIN_CLASS = re.compile(r"^class (\w+)(?: final)? : public (?:haylen::)?(?:core::)?Plugin\b", re.MULTILINE)
    OPEN_PLUGIN_CLASS = re.compile(r"^class (\w+) : public (?:haylen::)?(?:core::)?Plugin\b", re.MULTILINE)
    INCLUDE = re.compile(r'^\s*#\s*include\s*"([^"]+)"', re.MULTILINE)
    CODE = re.compile(r"engine/(?:include/haylen|src|lua/include/haylen/lua|lua/src)/")
    PRIVATE = re.compile(r"engine/(?:lua/)?src/")
    PLUGINS_FOLDERS = ("engine/include/haylen/plugins/", "engine/src/plugins/")
    PLUGINS_HEADER = re.compile(r"(?:haylen/)?plugins/(\w+)\.hpp")
    PLUGIN_SET = frozenset({"engine/src/plugins/BuiltInPlugins.hpp", "engine/src/plugins/BuiltInPlugins.cpp"})

    # The places that add plugins to a set: the built-in plugins of every engine, the plugins of the Lua layer and the runtime plugin of the process.
    SET_BUILDERS = frozenset({"engine/src/plugins/BuiltInPlugins.cpp", "engine/lua/src/toolkit/Application.cpp", "engine/src/port/Process.cpp"})

    # The engine itself adds the plugin set.
    ENGINE_REACHES = frozenset({("engine/src/core/Engine.cpp", "plugins/BuiltInPlugins.hpp")})

    @staticmethod
    def plugins(sources: dict[str, str]) -> dict[str, str]:
        """The plugin classes of the engine and of its Lua layer, each with the header that declares it."""
        return {match.group(1): name for name, text in sources.items() if PluginBoundaryTest.CODE.match(name) and name.endswith(".hpp") for match in PluginBoundaryTest.PLUGIN_CLASS.finditer(text)}

    @staticmethod
    def misplaced_plugins(sources: dict[str, str]) -> list[str]:
        """The plugins that live in the folder of the plugin set instead of the folder of their subsystem."""
        return sorted(f"{plugin} in {header}" for plugin, header in PluginBoundaryTest.plugins(sources).items() if header.startswith(PluginBoundaryTest.PLUGINS_FOLDERS))

    @staticmethod
    def open_plugins(sources: dict[str, str]) -> list[str]:
        """The plugin classes of the engine and of its Lua layer that are not `final`."""
        return sorted(
            f"{match.group(1)} in {name}"
            for name, text in sources.items()
            if PluginBoundaryTest.CODE.match(name) and name.endswith(".hpp")
            for match in PluginBoundaryTest.OPEN_PLUGIN_CLASS.finditer(text)
        )

    @staticmethod
    def strays(names: list[str]) -> list[str]:
        """The files of the folders of the plugin set that are not the plugin set."""
        return sorted(name for name in names if name.startswith(PluginBoundaryTest.PLUGINS_FOLDERS) and name not in PluginBoundaryTest.PLUGIN_SET)

    @staticmethod
    def includes_of_plugins(sources: dict[str, str]) -> list[str]:
        """The files outside the folders of the plugin set that include one of their headers."""
        found = []
        for name, text in sources.items():
            if name.startswith(PluginBoundaryTest.PLUGINS_FOLDERS):
                continue
            for header in PluginBoundaryTest.INCLUDE.findall(text):
                plugin = PluginBoundaryTest.PLUGINS_HEADER.fullmatch(header)
                if plugin is None or (name, header) in PluginBoundaryTest.ENGINE_REACHES:
                    continue
                found.append(f"{name} includes {header}")
        return sorted(found)

    @staticmethod
    def reaches_of_private_plugins(sources: dict[str, str]) -> list[str]:
        """The files of the engine outside the folder of a plugin with a private header that include that header, besides the places that add plugins to a set."""
        private = {PluginBoundaryTest.PRIVATE.sub("", header): PurePosixPath(header).parent for header in PluginBoundaryTest.plugins(sources).values() if PluginBoundaryTest.PRIVATE.match(header)}
        found = []
        for name, text in sources.items():
            if not PluginBoundaryTest.CODE.match(name) or name in PluginBoundaryTest.SET_BUILDERS:
                continue
            for header in PluginBoundaryTest.INCLUDE.findall(text):
                folder = private.get(header)
                if folder is None or PurePosixPath(name).is_relative_to(folder) or (name, header) in PluginBoundaryTest.ENGINE_REACHES:
                    continue
                found.append(f"{name} includes {header}")
        return sorted(found)

    def test_every_plugin_lives_in_the_folder_of_its_subsystem(self):
        misplaced = PluginBoundaryTest.misplaced_plugins(EngineSources.read())
        assert misplaced == [], f"These plugins live in the folder of the plugin set. Move each one into the folder and namespace of its subsystem: {misplaced}."

    def test_every_plugin_of_the_engine_is_final(self):
        open_plugins = PluginBoundaryTest.open_plugins(EngineSources.read())
        assert open_plugins == [], f"These plugins of the engine are not final. Mark each one final, so a plugin replaces it through its service: {open_plugins}."

    def test_the_folders_of_the_plugin_set_hold_only_the_plugin_set(self):
        strays = PluginBoundaryTest.strays(list(EngineSources.read()))
        assert strays == [], f"The folders of the plugin set hold only the plugin set. Move these files into the folder of their subsystem: {strays}."

    def test_no_subsystem_includes_the_folder_of_the_plugin_set(self):
        including = PluginBoundaryTest.includes_of_plugins(EngineSources.read())
        assert including == [], f"These files include a header of the folder of the plugin set. Include the header of the subsystem instead: {including}."

    def test_no_other_folder_reaches_a_plugin_with_a_private_header(self):
        reaching = PluginBoundaryTest.reaches_of_private_plugins(EngineSources.read())
        assert reaching == [], f"These files reach a plugin whose header is private to its folder. Reach it through its service, or give the plugin a public header: {reaching}."

    def test_the_rules_find_a_plugin_outside_the_folder_of_its_subsystem(self):
        sources = {
            "engine/include/haylen/plugins/ScorePlugin.hpp": "namespace haylen::plugins {\nclass ScorePlugin final : public core::Plugin {};\n}\n",
            "engine/src/plugins/ScorePlugin.cpp": '#include "haylen/plugins/ScorePlugin.hpp"\n',
            "engine/src/ui/Board.cpp": '#include "haylen/plugins/ScorePlugin.hpp"\n',
            "engine/src/score/LeaderPlugin.hpp": "namespace haylen::score {\nclass LeaderPlugin final : public core::Plugin {};\n}\n",
            "engine/src/score/Leaders.cpp": '#include "score/LeaderPlugin.hpp"\n',
            "engine/src/ui/Ranking.cpp": '#include "score/LeaderPlugin.hpp"\n',
            "engine/include/haylen/score/BoardPlugin.hpp": "namespace haylen::score {\nclass BoardPlugin : public core::Plugin {};\n}\n",
        }
        assert PluginBoundaryTest.misplaced_plugins(sources) == ["ScorePlugin in engine/include/haylen/plugins/ScorePlugin.hpp"]
        assert PluginBoundaryTest.strays(list(sources)) == ["engine/include/haylen/plugins/ScorePlugin.hpp", "engine/src/plugins/ScorePlugin.cpp"]
        assert PluginBoundaryTest.includes_of_plugins(sources) == ["engine/src/ui/Board.cpp includes haylen/plugins/ScorePlugin.hpp"]
        assert PluginBoundaryTest.reaches_of_private_plugins(sources) == ["engine/src/ui/Ranking.cpp includes score/LeaderPlugin.hpp"]
        assert PluginBoundaryTest.open_plugins(sources) == ["BoardPlugin in engine/include/haylen/score/BoardPlugin.hpp"]
