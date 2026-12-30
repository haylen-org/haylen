import re
from collections.abc import Mapping
from pathlib import PurePosixPath
from typing import ClassVar

from haylen.core.repository import Repository
from haylen.engine.api_list import ApiList
from haylen.engine.public_api import PublicApi
from tests.support.engine_sources import EngineSources


class LuaOptionsTest:
    """The name of every option, key, property and field of a Lua module that `engine/api/` lists stands as a text in the code of its context, so a binding that loses one fails here without a build. It cannot see a lost name that another binding of the same context still uses, a default that changed in the code alone, an argument that the code began to require or a name that the code holds and never reads, which only the tests that run Lua show."""

    NAME = re.compile(r'"(\w+)"')
    FACT = re.compile(r"(?!.* (?:argument|type) ).+ (?:option|key|property|field) (\w+)")

    # Every context reads the owner, the cancellation and the values of math of its options through the toolkit.
    SHARED = "lua/src/toolkit"

    # The folders of the modules whose code lies elsewhere than in the folder of the Lua layer named after the module.
    FOLDERS: ClassVar[dict[str, tuple[str, ...]]] = {
        "accessibility": ("lua/src/platform", "src/platform", "include/haylen/platform"),
        "animation": ("lua/src/animation", "src/animation", "lua/src/2d/graphics"),
        "animation2d": ("lua/src/2d/animation", "src/2d/animation"),
        "audio": ("lua/src/audio", "src/audio"),
        "bridge": ("lua/src/platform", "src/platform"),
        "collections": ("lua/src/core",),
        "conversation": ("lua/src/conversation", "src/conversation"),
        "debug": ("lua/src/debug", "lua/src/2d/graphics", "src/3d/graphics"),
        "display": ("lua/src/platform",),
        "embedded": ("lua/src/platform",),
        "events": ("lua/src/core",),
        "graphics2d": ("lua/src/2d/graphics", "lua/src/nodes"),
        "haylen": ("lua/src/core",),
        "input": ("lua/src/input", "src/input"),
        "jobs": ("lua/src/core",),
        "lighting2d": ("lua/src/2d/lighting",),
        "log": ("lua/src/core",),
        "native": ("lua/src/platform/native",),
        "navigation2d": ("lua/src/2d/navigation", "src/2d/navigation"),
        "nodes": ("lua/src/nodes", "src/nodes", "lua/include/haylen/lua/nodes", "lua/src/runtime"),
        "nodes2d": ("lua/src/2d/nodes", "lua/src/nodes", "src/2d/nodes", "src/2d/graphics", "src/2d/particles"),
        "particles2d": ("lua/src/2d/particles", "src/2d/particles"),
        "physics2d": ("lua/src/2d/physics", "src/2d/physics"),
        "plugins": ("lua/src/core",),
        "procedural2d": ("lua/src/2d/procedural",),
        "scene": ("lua/src/core", "lua/src/development"),
        "signal": ("lua/src/core",),
        "snapshots": ("lua/src/core",),
        "spatial2d": ("lua/src/2d/spatial",),
        "stages": ("lua/src/core",),
        "system": ("lua/src/platform", "src/platform"),
        "tiled": ("lua/src/2d/tiled", "src/2d/tiled"),
        "timer": ("lua/src/core",),
        "tween": ("lua/src/core",),
        "types": ("lua/src/core",),
        "ui": ("lua/src/ui", "src/ui", "include/haylen/ui", "lua/include/haylen/lua/ui", "src/3d/graphics", "src/xr"),
        "video": ("lua/src/graphics",),
        "window": ("lua/src/platform", "src/platform"),
    }

    # The names of the list that no code holds, with the reason.
    OUTSIDE: ClassVar[dict[str, str]] = {
        "haylen.ui module key onX": "The reference writes the listeners of all events of a component as one key, whose X stands for the name of the event.",
    }

    @staticmethod
    def names_in(folders: tuple[str, ...], sources: Mapping[str, str]) -> set[str]:
        prefixes = tuple(f"engine/{folder}/" for folder in (*folders, LuaOptionsTest.SHARED))
        return {name for path, text in sources.items() if path.startswith(prefixes) for name in LuaOptionsTest.NAME.findall(text)}

    @staticmethod
    def missing(files: Mapping[str, frozenset[str]], sources: Mapping[str, str]) -> list[str]:
        missing = []
        for file, facts in files.items():
            module = PurePosixPath(file).stem
            held = LuaOptionsTest.names_in(LuaOptionsTest.FOLDERS.get(module, (f"lua/src/{module}",)), sources)
            missing += [fact for fact in facts if (match := LuaOptionsTest.FACT.fullmatch(fact)) and match[1] not in held]
        return sorted(missing)

    def test_the_code_of_a_context_holds_every_name_of_its_modules(self):
        files = ApiList.read(Repository.ROOT / PublicApi.FOLDER / "lua").files
        assert files, "The list holds no Lua module."
        assert LuaOptionsTest.missing(files, EngineSources.read()) == sorted(LuaOptionsTest.OUTSIDE)
