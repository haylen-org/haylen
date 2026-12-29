import json
from pathlib import Path

import pytest

from haylen.content.unused_3d import Unused3D
from haylen.model.app_manifest import AppManifest
from haylen.model.built_in_plugins import BuiltInPlugins
from haylen.model.package_layout import PackageLayout
from tests.support.tooling_fixture import ToolingFixture


class Unused3DTest:
    """The note of a build on the 3D that an app carries and never uses."""

    @staticmethod
    def notes(tmp_path: Path, files: dict[str, str], document: dict[str, object]) -> list[str]:
        app = ToolingFixture(tmp_path).app(document)
        for name, text in files.items():
            (app / name).parent.mkdir(parents=True, exist_ok=True)
            (app / name).write_text(text, encoding="utf-8")
        plugins = {name: app / "plugins" / name for name in document.get("plugins", {})}
        return Unused3D.notes(AppManifest.load(app), PackageLayout.of(app, plugins, lua=True))

    def test_an_app_of_2d_that_carries_3d_hears_what_it_weighs_and_the_lines_that_leave_it_out(self, tmp_path: Path):
        notes = Unused3DTest.notes(tmp_path, {"source/main.lua": "local graphics2d = require('haylen.graphics2d')\ngraphics2d.setClearColor('#3D4F60')\n"}, {"graphics3d": {"features": []}})
        assert len(notes) == 1
        assert "for Android it takes about 23.5 MB of the app and 9.2 MB of its download" in notes[0]

        # The lines of the note leave the whole of 3D out.
        engine = json.loads("{" + notes[0][notes[0].index('"engine"') : notes[0].rindex("}") + 1] + "}")
        again = Unused3DTest.notes(tmp_path / "again", {}, engine)
        assert again == []
        assert set(engine["engine"]["remove"]) == set(BuiltInPlugins.ROOTS_3D)

    @pytest.mark.parametrize(
        ("name", "text"),
        [
            ("source/world/island.lua", "local graphics3d = require('haylen.graphics3d')"),
            ("source/main.lua", 'local gltf = require("haylen.gltf")'),
            ("content/scenes/room.json", '{"dimension": "3d"}'),
            ("content/models/ship.glb", "glTF"),
            ("src/App.cpp", '#include "haylen/3d/graphics/Camera3D.hpp"'),
            ("plugins/radar/engine/Radar.cpp", '#include "haylen/3d/graphics/Camera3D.hpp"'),
        ],
    )
    def test_an_app_whose_files_speak_of_3d_hears_nothing(self, tmp_path: Path, name: str, text: str):
        assert Unused3DTest.notes(tmp_path, {name: text}, {**({"kind": "cpp", "cpp": {"sources": ["src"]}} if name.startswith("src") else {}), "plugins": {"radar": {}}}) == []
