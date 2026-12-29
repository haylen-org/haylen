import json
from pathlib import Path

import pytest

from haylen.cli.application import Application
from haylen.cli.command_session import CommandSession
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.repository import Repository
from haylen.model.app_kind import AppKind
from haylen.model.app_manifest import AppManifest
from haylen.model.built_in_plugins import BuiltInPlugins
from haylen.scaffold.app_scaffold import AppScaffold
from tests.support.tooling_fixture import ToolingFixture


class AppScaffoldTest:
    """The apps that `haylen app new` creates from the common layer of `templates` and the layer of their kind."""

    COMMON = Repository.TEMPLATES / "common"
    SETTINGS = (".gitignore", ".editorconfig", ".clang-format")

    @staticmethod
    def new(tmp_path: Path, words: list[str]) -> Path:
        session = CommandSession(ToolingFixture(tmp_path).context, False)
        parser, commands = Application.parser()
        arguments = parser.parse_args(["app", "new", *words])
        commands[arguments.command_path].run(arguments, session)
        return Path(words[0])

    @staticmethod
    def layer(folder: Path) -> set[str]:
        return {path.relative_to(folder).as_posix() for path in folder.rglob("*") if path.is_file() and path.name not in AppScaffold.IGNORED}

    @pytest.mark.parametrize(("words", "kind", "code"), [([], AppKind.LUA, "source/main.lua"), (["--kind", "cpp"], AppKind.CPP, "src/App.cpp")])
    def test_a_new_app_takes_the_common_layer_and_then_the_layer_of_its_kind(self, tmp_path: Path, words: list[str], kind: AppKind, code: str):
        app = AppScaffoldTest.new(tmp_path, [str(tmp_path / "notes"), *words])
        layer = Repository.TEMPLATES / kind.value

        plugin = {f"plugins/{AppScaffold.PLUGIN}/{name}" for name in AppScaffoldTest.layer(app / "plugins" / AppScaffold.PLUGIN)}
        assert AppScaffoldTest.layer(app) == AppScaffoldTest.layer(AppScaffoldTest.COMMON) | AppScaffoldTest.layer(layer) | plugin
        assert AppManifest.load(app).document["plugins"] == {AppScaffold.PLUGIN: {}}
        assert (app / "plugins" / AppScaffold.PLUGIN / "engine" / "AppEngine.cpp").is_file()
        assert (app / code).read_bytes() == (layer / code).read_bytes()
        assert all((app / name).read_bytes() == (AppScaffoldTest.COMMON / name).read_bytes() for name in AppScaffoldTest.SETTINGS)
        assert AppManifest.load(app).kind is kind

    def test_a_new_app_leaves_3d_out_unless_it_starts_in_3d(self, tmp_path: Path):
        for kind, code in ((AppKind.LUA, "source/main.lua"), (AppKind.CPP, "src/App.cpp")):
            flat = AppManifest.load(AppScaffoldTest.new(tmp_path, [str(tmp_path / f"flat-{kind.value}"), "--kind", kind.value]))
            kept = {plugin.id for plugin in BuiltInPlugins.kept(flat)}
            assert not [plugin for plugin in kept if "3d" in plugin or "gltf" in plugin]
            assert {"haylen.physics2d.box2d", "haylen.particles2d", "haylen.navigation2d", "haylen.audio.vorbis"} <= kept
            assert not BuiltInPlugins.draws_3d(flat)

            solid = AppManifest.load(AppScaffoldTest.new(tmp_path, [str(tmp_path / f"solid-{kind.value}"), "--kind", kind.value, "--dimension", "3d"]))
            assert "engine" not in solid.document
            assert BuiltInPlugins.draws_3d(solid)
            assert (solid.folder / code).read_bytes() == (Repository.TEMPLATES / f"{kind.value}-3d" / code).read_bytes()
            assert solid.document["plugins"] == flat.document["plugins"]

    def test_the_lobby_server_is_a_lua_app_without_native_code_and_refuses_another_kind(self, tmp_path: Path):
        app = AppScaffoldTest.new(tmp_path, [str(tmp_path / "lobbies"), "--starter", "lobby-server"])
        layer = Repository.TEMPLATES / "lobby-server"
        assert AppScaffoldTest.layer(app) == AppScaffoldTest.layer(AppScaffoldTest.COMMON) | AppScaffoldTest.layer(layer)
        assert (app / "source" / "main.lua").read_bytes() == (layer / "source" / "main.lua").read_bytes()
        assert AppManifest.load(app).document["plugins"] == {}
        with pytest.raises(InvalidOptionError, match='The starter "lobby-server" is a Lua app'):
            AppScaffoldTest.new(tmp_path, [str(tmp_path / "game"), "--starter", "lobby-server", "--kind", "cpp"])

    def test_the_kotlin_package_of_an_app_under_the_domain_of_india_keeps_the_reserved_word_between_backticks(self, tmp_path: Path):
        app = AppScaffoldTest.new(tmp_path, [str(tmp_path / "notes"), "--identifier", "in.example.notes"])
        android = app / "plugins" / AppScaffold.PLUGIN / "android"
        assert next(android.rglob("*.kt")).read_text(encoding="utf-8").startswith("package `in`.example.notes.app\n")
        assert 'namespace = "in.example.notes.app"' in (android / "build.gradle.kts").read_text(encoding="utf-8")

    def test_an_identifier_that_no_java_package_takes_writes_nothing(self, tmp_path: Path):
        with pytest.raises(InvalidOptionError, match='Java reserves the word "new"'):
            AppScaffoldTest.new(tmp_path, [str(tmp_path / "notes"), "--identifier", "com.example.new"])

        assert not (tmp_path / "notes").exists()

    def test_a_new_cpp_app_takes_the_keys_of_the_fragment_of_its_layer_and_runs_no_lua(self, tmp_path: Path):
        app = AppScaffoldTest.new(tmp_path, [str(tmp_path / "game"), "--kind", "cpp"])
        document = json.loads((app / AppManifest.FILE).read_text(encoding="utf-8"))
        fragment = json.loads((Repository.TEMPLATES / "cpp" / AppScaffold.FRAGMENT).read_text(encoding="utf-8"))

        assert (document["kind"], document["cpp"]) == ("cpp", {"sources": ["src"]})
        assert list(document)[-len(fragment) - 1 :] == [*fragment, "plugins"]
        assert not (app / "source").exists()
        assert not AppManifest.load(app).runs_lua
