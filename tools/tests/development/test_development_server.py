import functools
import http.client
import io
import json
import sys
import threading
from collections.abc import Callable
from pathlib import Path
from unittest import mock

import pytest

from haylen.content.model_tool import ModelTool
from haylen.core.errors.shader_error import ShaderError
from haylen.core.repository import Repository
from haylen.development.debug_relay import DebugRelay
from haylen.development.development_client import DevelopmentClient
from haylen.development.development_server import DevelopmentServer
from haylen.development.site_server import SiteServer
from haylen.development.websocket import WebSocket
from haylen.model.package_layout import PackageLayout
from haylen.pipeline.tool_assets import ToolAssets
from haylen.shaders.app_shaders import AppShaders
from haylen.toolchains.shader_compiler import ShaderCompiler
from tests.content.recording_content_tool import RecordingContentTool
from tests.development.development_fixture import DevelopmentFixture
from tests.support.fake_blender import FakeBlender
from tests.support.fake_extension import FakeExtension
from tests.support.manual_clock import ManualClock
from tests.support.tooling_fixture import ToolingFixture


class DevelopmentServerTest:
    class Resetting(io.BytesIO):
        """The stream of a connection that the other side resets once it has read what it holds."""

        def read(self, size: int | None = -1) -> bytes:
            data = super().read(size)
            if not data:
                raise ConnectionResetError(54, "Connection reset by peer")
            return data

    @staticmethod
    def read_unlocked(path: Path, read: Callable[..., object], locked: set[Path], *arguments: object, **options: object) -> object:
        """Reads a file unless it is locked, as Windows refuses to open a file that an editor holds alone while it writes it."""
        if path in locked:
            raise PermissionError(13, "Permission denied", str(path))
        return read(path, *arguments, **options)

    @staticmethod
    def answer_line(server: DevelopmentServer, app: mock.Mock, answer: dict, report: dict | None, message: dict) -> None:
        server.receive(app, {"type": "consoleResult", "id": message["id"], **answer})
        if report is not None:
            server.receive(app, {"type": "report", "gpuCapture": report})

    @staticmethod
    def send(server: DevelopmentServer, app: mock.Mock, answer: dict, report: dict | None, sent: list[dict], opcode: int, payload: bytes) -> bool:
        message = json.loads(payload)
        sent.append(message)
        threading.Thread(target=DevelopmentServerTest.answer_line, args=(server, app, answer, report, message)).start()
        return True

    @staticmethod
    def answering_app(server: DevelopmentServer, answer: dict, report: dict | None) -> tuple[mock.Mock, list[dict]]:
        """An app that answers the console line of a capture with its result and then with the report of its capture, from another thread as a connection does."""
        sent: list[dict] = []
        app = mock.Mock()
        app.send = functools.partial(DevelopmentServerTest.send, server, app, answer, report, sent)
        return app, sent

    @staticmethod
    def take_answers(app: mock.Mock) -> list[dict]:
        """The messages that the server sent the app since the last call."""
        sent = [json.loads(call.args[1]) for call in app.send.call_args_list]
        app.send.reset_mock()
        return sent

    # An importer of models that writes a GLB file in place of each `.obj` file it takes.
    MODEL_IMPORTER = """
import json, pathlib, sys
request = json.loads(sys.stdin.readline())["request"]
source = pathlib.Path(request["source"])
(pathlib.Path(request["output"]) / (source.stem + ".glb")).write_text("glb:" + source.read_text())
print(json.dumps({"message": "result", "result": {"files": [source.stem + ".glb"]}}), flush=True)
"""

    @staticmethod
    def compile_shader(shaders: AppShaders, source: Path, output: Path, port_tool: Path | None, owner: str, path: str) -> None:
        text = source.read_text(encoding="utf-8")
        if "broken" in text:
            raise ShaderError("The shader does not compile.", path=path, line=3, problem="The name is unknown.")
        output.write_text("shader:" + text, encoding="utf-8")

    @pytest.mark.skipif(sys.platform == "win32", reason="Windows starts no script by the interpreter that its first line names, which the importer of the test is.")
    def test_the_watcher_imports_a_changed_shader_image_model_and_id_without_a_command(self, tmp_path, monkeypatch):
        monkeypatch.setattr(Repository, "APPS", tmp_path / "apps")
        monkeypatch.setattr(ShaderCompiler, "identity", staticmethod(lambda context: b"pinned"))
        monkeypatch.setattr(AppShaders, "compile", DevelopmentServerTest.compile_shader)
        monkeypatch.setattr(ModelTool, "texture", lambda tool, image, texture, formats, profile: texture.write_bytes(b"ktx2:" + image.read_bytes()))
        monkeypatch.setattr(ModelTool, "prepare", lambda tool, folder, model, output, profile: output.write_bytes(b"prepared:" + (folder / "content" / model).read_bytes()))
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        manifest = {
            "plugins": {"models": {}},
            "textures": {"profiles": {"heroes": {}}, "rules": [{"match": "hero.png", "profile": "heroes"}]},
            "models": {"profiles": {"props": {"weld": True}}, "rules": [{"match": "ship.glb", "profile": "props"}]},
        }
        app = fixture.app(manifest)
        FakeExtension.add(fixture, app, "models", {"kinds": ["importer"], "files": [".obj"]}, DevelopmentServerTest.MODEL_IMPORTER)
        product = fixture.resolve(app)
        layout = product.package
        server = DevelopmentServer(
            fixture.context,
            layout,
            DevelopmentServer.hash_files(layout.files()),
            RecordingContentTool(fixture.context),
            ModelTool(fixture.context, Path("haylen-model")),
            assets=ToolAssets(fixture.context, product),
        )
        sent: list[str] = []
        monkeypatch.setattr(server, "broadcast", lambda changed, removed: sent.extend(changed))
        # The app builds while the developer saves an image, so the first pass prepares what the build did not.
        (app / "content" / "hero.png").write_bytes(b"hero")
        server.update()
        assert sent == ["content/hero.png"]
        assert layout.files()["content/hero.png"].read_bytes() == b"ktx2:hero"

        sent.clear()
        (app / "content" / "shaders").mkdir(parents=True)
        (app / "content" / "shaders" / "glow.glsl").write_text("@program glow\n", encoding="utf-8")
        (app / "content" / "crate.obj").write_text("crate", encoding="utf-8")
        (app / "content" / "hero.png.id").write_text("hero\n", encoding="utf-8")
        (app / "content" / "ship.glb").write_bytes(b"ship")
        server.update()
        assert sorted(sent) == ["content/crate.glb", "content/shaders/glow.glsl", "content/shaders/glow.shader", "content/ship.glb", PackageLayout.ASSET_IDS]
        sent.clear()
        server.update()
        assert sent == []

        files = layout.files()
        assert files["content/shaders/glow.shader"].read_text(encoding="utf-8") == "shader:@program glow\n"
        assert files["content/crate.glb"].read_text(encoding="utf-8") == "glb:crate"
        assert files["content/ship.glb"].read_bytes() == b"prepared:ship"
        assert "content/crate.obj" not in files
        assert json.loads(files[PackageLayout.ASSET_IDS].read_text(encoding="utf-8")) == {"ids": {"hero": "hero.png"}}
        assert "content/hero.png.id" not in files

    @pytest.mark.skipif(sys.platform == "win32", reason="The Blender of the test is a script with a shebang.")
    def test_the_watcher_converts_a_saved_model_and_keeps_the_last_one_that_converted(self, tmp_path, monkeypatch):
        monkeypatch.setattr(Repository, "APPS", tmp_path / "apps")
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        fixture.context.environment["HAYLEN_BLENDER"] = str(FakeBlender(tmp_path).path)
        app = fixture.app({})
        layout = fixture.resolve(app).package
        server = DevelopmentServer(fixture.context, layout, DevelopmentServer.hash_files(layout.files()), RecordingContentTool(fixture.context), ModelTool(fixture.context, Path("haylen-model")))
        sent: list[str] = []
        monkeypatch.setattr(server, "broadcast", lambda changed, removed: sent.extend([*changed, *removed]))
        model = app / "content" / "ship.fbx"

        model.write_text("ship", encoding="utf-8")
        server.update()
        assert sent == ["content/ship.glb"]
        assert FakeBlender.document(layout.files()["content/ship.glb"])["nodes"] == [{"name": "ship"}]

        model.write_text("bad ship", encoding="utf-8")
        server.update()
        server.update()
        assert sent == ["content/ship.glb"]
        assert fixture.output.getvalue().count("was not converted. Blender says: The file holds no faces.") == 1

        model.write_text("fast ship", encoding="utf-8")
        server.update()
        assert sent == ["content/ship.glb", "content/ship.glb"]
        assert FakeBlender.document(layout.files()["content/ship.glb"])["nodes"] == [{"name": "fast ship"}]

    def test_the_watcher_starts_with_the_server_and_ends_when_it_closes(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        monkeypatch.setattr(DevelopmentServer, "WATCH_SECONDS", 0)
        server = fixture.server()
        # The pass closes the server, so the watcher ends by itself after exactly one pass.
        passes: list[str] = []
        monkeypatch.setattr(server, "update", lambda: passes.append(threading.current_thread().name) or server.close())
        watcher = server.start("127.0.0.1", 0, None)
        watcher.join(5)
        assert not watcher.is_alive()
        assert passes == [watcher.name]

    def test_a_shader_that_does_not_compile_reaches_the_apps_with_its_file_and_line_until_it_compiles_again(self, tmp_path, monkeypatch):
        monkeypatch.setattr(Repository, "APPS", tmp_path / "apps")
        monkeypatch.setattr(ShaderCompiler, "identity", staticmethod(lambda context: b"pinned"))
        monkeypatch.setattr(AppShaders, "compile", DevelopmentServerTest.compile_shader)
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({})
        layout = fixture.resolve(app).package
        server = DevelopmentServer(fixture.context, layout, DevelopmentServer.hash_files(layout.files()), RecordingContentTool(fixture.context), ModelTool(fixture.context, Path("haylen-model")))
        sent: list[dict] = []
        monkeypatch.setattr(server, "send_all", lambda message, besides=(): sent.append(json.loads(message)) or 1)
        shader = app / "content" / "shaders" / "glow.glsl"
        shader.parent.mkdir(parents=True)

        shader.write_text("@program glow\n", encoding="utf-8")
        assert not server.compile_shaders(), "A compilation that passes after none that failed tells the apps nothing."
        shader.write_text("@program glow\nbroken\n", encoding="utf-8")
        assert not server.compile_shaders()
        assert sent == [{"type": "shaderError", "path": "content/shaders/glow.glsl", "line": 3, "message": "The name is unknown."}]
        assert layout.files()["content/shaders/glow.shader"].read_text(encoding="utf-8") == "shader:@program glow\n", "The package keeps the shader that compiled last."

        shader.write_text("@program glow\nfixed\n", encoding="utf-8")
        assert server.compile_shaders(), "The compilation that passes after a failure tells the apps to resume."
        assert not server.compile_shaders()

    def test_a_material_graph_that_an_app_saves_compiles_and_answers_that_app_alone(self, tmp_path, monkeypatch):
        monkeypatch.setattr(Repository, "APPS", tmp_path / "apps")
        monkeypatch.setattr(ShaderCompiler, "identity", staticmethod(lambda context: b"pinned"))
        monkeypatch.setattr(AppShaders, "compile", DevelopmentServerTest.compile_shader)
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({})
        layout = fixture.resolve(app).package
        server = DevelopmentServer(fixture.context, layout, DevelopmentServer.hash_files(layout.files()), RecordingContentTool(fixture.context), ModelTool(fixture.context, Path("haylen-model")))
        editor, viewer = mock.Mock(), mock.Mock()
        server.clients = [editor, viewer]
        graph = app / "content" / "shaders" / "lava.materialgraph"

        server.receive(editor, {"type": "saveSource", "id": 1, "path": "content/shaders/lava.materialgraph", "text": "{}"})
        server.update()
        assert graph.read_text(encoding="utf-8") == "{}"
        assert layout.files()["content/shaders/lava.shader"].read_text(encoding="utf-8") == "shader:{}"
        assert DevelopmentServerTest.take_answers(editor) == [{"type": "sourceSaved", "id": 1}]
        assert DevelopmentServerTest.take_answers(viewer) == []

        server.receive(editor, {"type": "saveSource", "id": 2, "path": "content/shaders/lava.materialgraph", "text": "broken"})
        server.update()
        failure = {"path": "content/shaders/lava.materialgraph", "line": 3, "message": "The name is unknown."}
        assert DevelopmentServerTest.take_answers(editor) == [{"type": "sourceSaved", "id": 2, "failure": failure}], (
            "The app that edits the graph hears of its mistake from the save alone, so no error screen covers its editor."
        )
        assert DevelopmentServerTest.take_answers(viewer) == [{"type": "shaderError", **failure}]
        assert layout.files()["content/shaders/lava.shader"].read_text(encoding="utf-8") == "shader:{}", "The package keeps the graph that compiled last."

        for path in (
            "content/shaders/../../source/main.materialgraph",
            "content/shaders/main.lua",
            "content/lava.materialgraph",
            "/etc/lava.materialgraph",
            "content/shaders/.hidden.materialgraph",
            None,
        ):
            server.receive(editor, {"type": "saveSource", "id": 3, "path": path, "text": "{}"})
        server.update()
        refused = DevelopmentServerTest.take_answers(editor)
        assert len(refused) == 6
        assert all("An app saves only material graphs" in answer["refused"] for answer in refused)

    def test_only_the_configuration_and_the_content_of_the_package_count_in_every_app(self):
        for path in ("haylen.json", "haylen-asset-ids.json", "content/hero.png", "plugins/ads/plugin.json", "plugins/ads/content/banner.png"):
            assert DevelopmentServer.watched(path), path
        for path in (
            "source/.level.lua.swp",
            "source/level.lua~",
            "source/#level.lua#",
            "source/notes.txt",
            "source/level.lua",
            "plugins/ads/source/init.lua",
            "content/hero.png.tmp",
            "content/.cache",
            "plugins/ads/android/build.gradle",
            "plugins/ads/content",
            "native/web/app.js",
            "README.md",
        ):
            assert not DevelopmentServer.watched(path), path

    def test_the_watcher_sends_saved_files_and_leaves_editor_files(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        server = fixture.server()

        fixture.write("source/level.lua", "return {edited = true}")
        fixture.write("source/.level.lua.swp", "swap")
        fixture.write("content/new.json", "[]")
        (fixture.folder / "content" / "data.json").unlink()

        assert server.scan() == (["content/new.json", "source/level.lua"], ["content/data.json"])
        assert server.scan() == ([], [])

    def test_a_file_that_goes_away_while_the_watcher_reads_it_keeps_the_watcher_running(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        server = fixture.server()
        manifest = fixture.folder / PackageLayout.MANIFEST

        # An editor or a tool deletes its scratch file between the listing of the package and the read of the file.
        listed = {**fixture.layout.files(), "content/scratch.png": fixture.folder / "content" / "scratch.png"}
        with mock.patch.object(PackageLayout, "files", return_value=listed):
            assert server.scan() == ([], [])

        # An editor that saves `haylen.json` may move the file aside before it writes the new one.
        manifest.rename(fixture.folder / "haylen.json~")
        assert server.scan() == ([], ["haylen.json"])
        (fixture.folder / "haylen.json~").rename(manifest)
        assert server.scan() == (["haylen.json"], [])

        fixture.write("content/sprite.png", "sprite")
        assert server.scan() == (["content/sprite.png"], [])
        (fixture.folder / "content" / "sprite.png").unlink()
        message, contents = server.batch(["content/sprite.png"], [])
        assert (message["files"], contents) == ([], [])
        assert server.scan() == ([], ["content/sprite.png"])

    def test_a_file_that_the_machine_locks_for_a_moment_reaches_the_app_once_it_opens(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        server = fixture.server()
        client = mock.MagicMock()
        server.clients.append(client)
        locked = {fixture.write("content/data.json", "[1]"), fixture.write("content/data.json.id", "data")}
        fixture.write("source/level.lua", "return {edited = true}")

        for name in ("read_bytes", "read_text"):
            monkeypatch.setattr(Path, name, functools.partialmethod(DevelopmentServerTest.read_unlocked, getattr(Path, name), locked))
        server.update()
        server.update()
        assert [[file["path"] for file in call.args[0]["files"]] for call in client.send_batch.call_args_list] == [["source/level.lua"]]
        output = fixture.output.getvalue()
        assert output.count("data.json could not be read: Permission denied.") == 1
        assert output.count("data.json.id: Permission denied. It tries again until it can.") == 1

        locked.clear()
        server.update()
        sent = [file["path"] for file in client.send_batch.call_args.args[0]["files"]]
        assert "content/data.json" in sent
        assert PackageLayout.ASSET_IDS in sent

    def test_a_file_that_an_editor_takes_away_to_write_it_again_never_goes_away_in_the_app(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        server = fixture.server()
        module = fixture.folder / "source" / "level.lua"
        module.unlink()
        monkeypatch.setattr(fixture.context.clock, "sleep", lambda _seconds: fixture.write("source/level.lua", "return {edited = true}"))

        assert server.scan() == ([], [])
        monkeypatch.setattr(fixture.context.clock, "sleep", lambda _seconds: None)
        assert server.scan() == (["source/level.lua"], [])

    def test_the_rules_of_the_app_watch_their_files_with_the_changes_since_the_package_that_it_received(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        fixture.write("source/scripts/player.cs", "class Player {}", later=False)
        fixture.manifest = DevelopmentServer.hash_files(fixture.layout.files())
        fixture.write("source/level.lua", "return {built = true}")
        server = fixture.new_server()
        fixture.write("source/scripts/player.cs", "class Player { int lives; }")
        fixture.write("source/scripts/.player.cs.swp", "swap")
        assert server.scan() == ([], [])

        rules = [{"folder": "source/scripts", "extension": ".cs"}, {"folder": "", "extension": ".lua"}, {"folder": "", "extension": ""}, "item"]
        server.receive(mock.Mock(), {"type": "reloadRules", "rules": rules})
        assert server.rules == [("source/scripts", ".cs"), ("", ".lua")]
        assert server.scan() == (["source/level.lua", "source/scripts/player.cs"], []), "The files that changed while the app was built and before its rules came count."
        assert server.scan() == ([], [])

        server.receive(mock.Mock(), {"type": "reloadRules", "rules": []})
        fixture.write("source/scripts/player.cs", "class Player {}")
        assert server.scan() == ([], [])

    def test_an_app_that_says_hello_receives_a_saved_module_once(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        server = fixture.new_server()
        fixture.write("source/level.lua", "return {edited = true}")
        client = mock.MagicMock()
        server.receive(client, json.loads(DevelopmentFixture.hello("", 0)))
        message, contents = client.send_batch.call_args.args
        assert ([file["path"] for file in message["files"]], contents) == (["source/level.lua"], [b"return {edited = true}"])
        assert server.scan() == ([], [])

    def test_late_apps_catch_up(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        server = fixture.server()
        fixture.write("source/level.lua", "return {edited = true}")
        (fixture.folder / "content" / "data.json").unlink()
        server.scan()

        fresh, contents = server.catch_up({"type": "hello", "session": "", "revision": 0})
        assert [file["path"] for file in fresh["files"]] == ["source/level.lua"]
        assert fresh["removed"] == ["content/data.json"]
        assert contents == [b"return {edited = true}"]

        foreign, _ = server.catch_up({"type": "hello", "session": "earlier", "revision": 3})
        assert [file["path"] for file in foreign["files"]] == ["haylen.json", "source/level.lua", "source/main.lua"]
        assert server.catch_up({"type": "hello", "session": server.session, "revision": server.revision}) is None

    def test_the_server_watches_the_plugins_that_the_app_lists_while_it_runs_and_pushes_them_under_their_ids(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        far = tmp_path / "far-plugin"
        (far / "source").mkdir(parents=True)
        (far / "source" / "init.lua").write_text("return {}", encoding="utf-8")
        plugin = {"contract": 1, "id": "far", "name": "Far", "version": "1.0.0", "description": "A plugin of the tests.", "platforms": ["fake"], "parts": {"lua": {}}}
        (far / "plugin.json").write_text(json.dumps(plugin), encoding="utf-8")
        server = fixture.server()

        document = json.loads((fixture.folder / PackageLayout.MANIFEST).read_text(encoding="utf-8"))
        fixture.write(PackageLayout.MANIFEST, json.dumps({**document, "plugins": {"far": {"path": "../far-plugin"}}}))
        assert server.scan() == (["haylen.json", "plugins/far/plugin.json", "plugins/far/source/init.lua"], [])

        (far / "source" / "init.lua").write_text("return 'saved'", encoding="utf-8")
        DevelopmentFixture.later(far / "source" / "init.lua")
        changed, _ = server.scan()
        assert changed == ["plugins/far/source/init.lua"]
        message, contents = server.batch(changed, [])
        assert (message["files"], contents) == ([{"path": "plugins/far/source/init.lua", "size": 14}], [b"return 'saved'"])

        # The debugger shows the files of a plugin where they lie, and the app names them by their package paths.
        relay = DebugRelay(server.layout, 0, fixture.context.terminal)
        relay.close()
        assert relay.to_package(str(far / "source" / "init.lua")) == "plugins/far/source/init.lua"
        assert relay.to_editor("plugins/far/source/init.lua") == str(far.resolve() / "source" / "init.lua")
        assert relay.to_editor("source/main.lua") == str(fixture.folder / "source" / "main.lua")

    def test_a_problem_of_the_plugins_shows_once_and_the_server_keeps_the_layout_before_it(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        server = fixture.server()
        document = json.loads((fixture.folder / PackageLayout.MANIFEST).read_text(encoding="utf-8"))

        fixture.write(PackageLayout.MANIFEST, json.dumps({**document, "plugins": {"missing": {"path": "../missing"}}}))
        server.scan()
        fixture.write(PackageLayout.MANIFEST, json.dumps({**document, "plugins": {"missing": {"path": "../missing"}}, "build": 2}))
        server.scan()

        assert fixture.output.getvalue().count("holds no") == 1
        assert server.layout is fixture.layout

        # The folder of the plugin arrives after the `haylen.json` that names it.
        missing = tmp_path / "missing"
        missing.mkdir()
        plugin = {"contract": 1, "id": "missing", "name": "Missing", "version": "1.0.0", "description": "A plugin of the tests.", "platforms": ["fake"], "parts": {}}
        (missing / "plugin.json").write_text(json.dumps(plugin), encoding="utf-8")
        assert server.scan() == (["plugins/missing/plugin.json"], [])

    def test_the_gpu_capture_reports_of_the_apps_print(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        server = fixture.server()
        client = mock.Mock()

        server.receive(client, {"type": "report", "gpuCapture": {"ok": True, "path": "/captures/one.gputrace", "tool": "metalFrameCapture", "frames": 1}})
        server.receive(client, {"type": "report", "gpuCapture": {"ok": False, "error": "The capture tool wrote no capture."}})

        assert 'The app wrote the GPU capture of 1 frame with "metalFrameCapture" to /captures/one.gputrace.' in fixture.output.getvalue()
        server.receive(client, {"type": "report", "gpuCapture": {"ok": False}})

        assert "The GPU capture of the app failed. The capture tool wrote no capture." in fixture.output.getvalue()
        assert "The GPU capture of the app failed, and the app gave no reason." in fixture.output.getvalue()

    def test_the_files_whose_code_runs_again_print_with_whether_the_app_resumed(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        server = fixture.server()
        client = mock.Mock()

        current = {"type": "report", "session": server.session, "outcome": "applied"}
        server.receive(client, {**current, "revision": 1, "restored": ["source/main.lua", "source/level.lua"], "resumed": True})
        server.receive(client, {**current, "revision": 2, "restored": ["source/menu.lua"]})

        assert 'The files "source/main.lua", "source/level.lua" hold the code that runs again, and the app resumed.' in fixture.output.getvalue()
        assert 'The files "source/menu.lua" hold the code that runs again.' in fixture.output.getvalue()

    def test_a_reload_report_prints_its_outcome_and_a_report_of_another_run_or_an_earlier_revision_prints_nothing(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        server = fixture.server()
        client = mock.Mock()
        rejected = [{"path": "source/level.lua", "error": {"code": "syntax", "message": "The file has an unclosed string."}}]
        partial = {"type": "report", "session": server.session, "revision": 3, "outcome": "partial", "modules": ["source/menu.lua"], "rejected": rejected}

        server.receive(client, partial)
        server.receive(client, {**partial, "revision": 2, "outcome": "applied", "modules": ["source/early.lua"], "rejected": []})
        server.receive(client, {**partial, "session": "earlier", "revision": 4, "outcome": "applied", "modules": ["source/other.lua"], "rejected": []})

        output = fixture.output.getvalue()
        assert 'The app rejected "source/level.lua". The file has an unclosed string.' in output
        assert 'The app reloaded "source/menu.lua"' in output
        assert "The app runs part of revision 3 until a fix of the rejected files is saved." in output
        assert "source/early.lua" not in output
        assert "source/other.lua" not in output

    def test_a_gpu_capture_waits_for_every_app_and_returns_what_each_one_wrote(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        server = fixture.server()
        assert server.capture_gpu(1) == []

        written = {"ok": True, "path": "/captures/two.rdc", "tool": "renderDoc", "frames": 2}
        capturing, sent = DevelopmentServerTest.answering_app(server, {"ok": True, "output": "Capturing the next 2 frames."}, written)
        refusing, _ = DevelopmentServerTest.answering_app(server, {"ok": False, "output": "The capture tool is not loaded into the app."}, None)
        server.clients += [capturing, refusing]
        results = server.capture_gpu(2)

        assert sent == [{"type": "console", "id": 2, "line": "gpuCapture 2"}]
        assert sorted(results, key=json.dumps) == sorted([written, {"ok": False, "error": "The capture tool is not loaded into the app."}], key=json.dumps)
        assert server.awaited == {}
        assert server.gpu_reports is None

    def test_the_capture_path_needs_the_token_and_a_number_of_frames(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        server = fixture.server()
        site = SiteServer(tmp_path, "127.0.0.1", 0, development=server)
        threading.Thread(target=site.serve, daemon=True).start()

        try:
            for token, body, status in (("wrong", b"{}", 403), (server.token, b'{"frames": 0}', 400), (server.token, b'{"frames": 1}', 200)):
                connection = http.client.HTTPConnection("127.0.0.1", site.port, timeout=5)
                connection.request("POST", f"{DevelopmentServer.GPU_CAPTURE_PATH}?token={token}", body=body)
                assert connection.getresponse().status == status
                connection.close()
        finally:
            site.shutdown()
            site.close()

    def test_an_app_whose_connection_resets_leaves_and_the_server_goes_on(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        server = fixture.server()
        hello = DevelopmentFixture.hello(server.session, server.revision)

        headers = {"Sec-WebSocket-Key": DevelopmentFixture.HELLO_KEY, "Upgrade": "websocket"}
        handler = mock.Mock(path=f"{DevelopmentServer.PATH}?token={server.token}", headers=headers, wfile=io.BytesIO(), rfile=DevelopmentServerTest.Resetting(bytes([0x81, len(hello)]) + hello))
        server.accept(handler)

        assert server.clients == []
        assert "An app left the development server." in fixture.output.getvalue()

    def test_connections_need_the_token_and_receive_every_batch(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        server = fixture.server()
        site = SiteServer(tmp_path, "127.0.0.1", 0, development=server)
        threading.Thread(target=site.serve, daemon=True).start()

        try:
            refused, _, status = DevelopmentFixture.connect(site.port, "wrong")
            refused.close()
            assert "403" in status

            connection, stream, status = DevelopmentFixture.connect(site.port, server.token)
            assert "101" in status
            connection.sendall(DevelopmentFixture.masked(WebSocket.TEXT, DevelopmentFixture.hello(server.session, server.revision)))
            DevelopmentFixture.wait(lambda: bool(server.clients))
            fixture.write("source/level.lua", "return {pushed = true}")
            server.broadcast(*server.scan())

            final, opcode, message = WebSocket.read_frame(stream)
            assert (final, opcode) == (True, WebSocket.TEXT)
            assert json.loads(message)["files"] == [{"path": "source/level.lua", "size": 22}]
            assert WebSocket.read_frame(stream) == (True, WebSocket.BINARY, b"return {pushed = true}")
            stream.close()
            connection.close()
        finally:
            site.shutdown()
            site.close()

    def test_an_app_that_stopped_reading_holds_nobody_up_and_leaves_with_the_next_file(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        server = fixture.server()
        clock = ManualClock()
        monkeypatch.setattr(fixture.context.clock, "monotonic", clock.monotonic)
        site = SiteServer(tmp_path, "127.0.0.1", 0, development=server)
        threading.Thread(target=site.serve, daemon=True).start()

        # The socket of an app on a phone that sleeps takes only what the buffers of the system hold.
        asleep, stream, _ = DevelopmentFixture.connect(site.port, server.token)
        try:
            asleep.sendall(DevelopmentFixture.masked(WebSocket.TEXT, DevelopmentFixture.hello(server.session, server.revision)))
            DevelopmentFixture.wait(lambda: bool(server.clients))
            (fixture.folder / "content" / "map.bin").write_bytes(bytes(DevelopmentServer.MAX_FILE))
            pushing = threading.Thread(target=server.push, daemon=True)
            pushing.start()
            pushing.join(DevelopmentFixture.WAIT_SECONDS)
            assert not pushing.is_alive()
            assert server.send_line("stats") == 1

            # The clock moves on until the writes fill the buffers and stop.
            DevelopmentFixture.wait(lambda: clock.sleep(DevelopmentClient.STALLED_SECONDS + 1) or server.send_line("stats") == 0)
            DevelopmentFixture.wait(lambda: "An app stopped taking files" in fixture.output.getvalue())
            assert server.clients == []
        finally:
            stream.close()
            asleep.close()
            site.shutdown()
            site.close()

    def test_a_message_that_is_not_json_is_reported_and_the_next_one_arrives(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        server = fixture.server()
        received = []
        monkeypatch.setattr(server, "receive", lambda client, message: received.append(message))
        stream = io.BytesIO(WebSocket.frame(WebSocket.TEXT, b"{broken") + WebSocket.frame(WebSocket.TEXT, b'{"type": "report"}'))

        server.serve(mock.Mock(), stream)

        assert received == [{"type": "report"}]
        assert "An app sent the development server a message that is not JSON, which the server skips." in fixture.output.getvalue()
