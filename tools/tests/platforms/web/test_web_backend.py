import dataclasses
import json
import zipfile
from pathlib import Path

import pytest

from haylen.content.release_tool import ReleaseTool
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.repository import Repository
from haylen.model.configuration import Configuration
from haylen.model.launch_request import LaunchRequest
from haylen.platforms.web.web_backend import WebBackend
from haylen.platforms.web.web_project import WebProject
from haylen.platforms.web.web_runtime import WebRuntime
from haylen.platforms.web.web_site import WebSite
from haylen.toolchains.emscripten import Emscripten
from tests.content.content_fixture import ContentFixture
from tests.platforms.desktop.desktop_fixture import DesktopFixture


class WebBackendTest:
    """The site of an app: the page of the template with the page scripts of the app, the web modules of its plugins in load order, the splash of `haylen.json` and, in Debug, the zipped package that the runtime of the app plays."""

    @pytest.fixture
    def fixture(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> DesktopFixture:
        fixture = DesktopFixture(tmp_path, monkeypatch)
        # The runtime that Emscripten links holds the files of the web player of the SDK.
        monkeypatch.setattr(WebRuntime, "link", lambda runtime, prepared: prepared.product.primary.sdk.file("player"))
        return fixture

    def app(self, fixture: DesktopFixture, document: dict | None = None) -> Path:
        app = fixture.app({"plugins": {"banner": {"parameters": {"color": "#1D3557"}}}, **(document or {})}, "garden")
        module = "export default function load(context) {\n    context.registerScreen('banner', () => {});\n}\n"
        files = {"web/banner.js": module, "web/style.js": "export const style = 1;\n", "android/Banner.kt": "class Banner\n"}
        parameters = {"color": {"type": "string", "default": "#000000", "description": "The color."}}
        fixture.plugin(app, "banner", ["web"], [], files, parameters, {"web": {"module": "web/banner.js"}})
        return app

    def test_the_site_holds_the_page_scripts_and_the_web_modules_of_the_plugins(self, fixture: DesktopFixture):
        app = self.app(fixture, {"platforms": {"web": {"scripts": ["native/web/app.js"], "files": {"loader.css": "native/web/loader.css"}}}})
        (app / "native" / "web").mkdir(parents=True)
        (app / "native" / "web" / "app.js").write_text("Module.preRun = [];\n", encoding="utf-8")
        (app / "native" / "web" / "loader.css").write_text(":root {}\n", encoding="utf-8")
        product = fixture.resolve(app, "web")
        project = WebBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project

        index = (project / "index.html").read_text(encoding="utf-8")
        assert '<script src="haylen-splash.js"></script>\n    <script src="loader.js"></script>\n    <script src="scripts/native/web/app.js"></script>' in index
        assert index.count('src="loader.js"') == 1
        assert (project / "scripts" / "native" / "web" / "app.js").is_file()
        assert (project / "loader.css").read_text(encoding="utf-8") == ":root {}\n"
        assert sorted(path.name for path in (project / "plugins" / "banner").iterdir()) == ["banner.js", "style.js"]

        listed = json.loads((project / "haylen-plugins.json").read_text(encoding="utf-8"))
        assert listed == {"plugins": [{"id": "banner", "version": "1.0.0", "parameters": {"color": "#1D3557"}, "module": "plugins/banner/banner.js"}]}
        config = json.loads((project / "config.json").read_text(encoding="utf-8"))
        assert "plugins" not in config
        assert config["splash"] == {"logo": "splash.svg", "background": "rgba(0, 0, 0, 1.000)"}
        with zipfile.ZipFile(project / "app.zip") as archive:
            assert "plugins/banner/plugin.json" in archive.namelist()
        assert "haylen_add_app(haylen LUA CONTENT" in (project / WebProject.RUNTIME / "CMakeLists.txt").read_text(encoding="utf-8")

    def test_the_runtime_links_the_engine_parts_of_the_plugins_and_lists_them(self, fixture: DesktopFixture):
        app = fixture.app({"plugins": {"camera-kit": {}}}, "camera")
        engine = {"engine": {"cmake": "engine", "entry": "haylen_plugin_camera_kit"}}
        camera = fixture.plugin(app, "camera-kit", ["web"], [], {"engine/CMakeLists.txt": ""}, None, engine)
        product = fixture.resolve(app, "web")

        runtime = WebBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project / WebProject.RUNTIME
        cmake = (runtime / "CMakeLists.txt").read_text(encoding="utf-8")

        assert 'target_sources(haylen PRIVATE "${CMAKE_CURRENT_LIST_DIR}/HaylenAppPlugins.cpp" "${CMAKE_CURRENT_LIST_DIR}/HaylenAppNativeLibraries.cpp")' in cmake
        assert f"  add_subdirectory([[{(camera.resolve() / 'engine').as_posix()}]] [[haylen-plugins/camera-kit]])" in cmake
        assert "target_link_libraries(haylen PRIVATE haylen-plugin-camera-kit)" in cmake
        assert '{"camera-kit", &haylen_plugin_camera_kit}' in (runtime / "HaylenAppPlugins.cpp").read_text(encoding="utf-8")

    def test_the_page_speaks_the_fallback_language_of_the_app(self, fixture: DesktopFixture):
        for name, document, expected in (
            ("english", {}, "en"),
            ("brazil", {"localization": {"folder": "languages", "fallback": "pt_br"}}, "pt-BR"),
            ("chinese", {"localization": {"folder": "languages", "fallback": "zh-hant-tw"}}, "zh-Hant-TW"),
        ):
            product = fixture.resolve(fixture.app(document, name), "web")
            project = WebBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project
            assert f'<html lang="{expected}">' in (project / "index.html").read_text(encoding="utf-8")

    def test_a_cpp_app_links_a_runtime_of_its_own_against_the_web_sdk(self, fixture: DesktopFixture):
        product = fixture.resolve(fixture.cpp_app(), "web")
        folders = DesktopFixture.folders(product)
        project = WebBackend(fixture.context).prepare(product, folders).project
        cmake = (project / WebProject.RUNTIME / "CMakeLists.txt").read_text(encoding="utf-8")
        assert f"set(haylen_DIR [[{product.primary.sdk.file('cmake').as_posix()}]])" in cmake
        assert f"CONTENT [[{folders.package.as_posix()}]])" in cmake
        assert (project / "app.zip").is_file()

    def test_a_debug_site_links_the_runtime_of_the_app_and_records_the_sizes_of_its_downloads(self, fixture: DesktopFixture):
        backend = WebBackend(fixture.context)
        product = fixture.resolve(self.app(fixture), "web")
        built = backend.build(backend.prepare(product, DesktopFixture.folders(product)))

        config = json.loads((built.path / "config.json").read_text(encoding="utf-8"))
        assert config["wasmEncoding"] == "identity"
        assert config["sizes"] == {"app.zip": (built.path / "app.zip").stat().st_size, "haylen.wasm": (built.path / "haylen.wasm").stat().st_size}
        assert "release" not in config
        assert backend.verify(built).passed

        (built.path / "plugins" / "banner" / "banner.js").unlink()
        assert [check.detail for check in backend.verify(built).failures] == ['The site lacks the web module of the plugin "banner" that "haylen-plugins.json" lists. Prepare the app again.']

    def test_every_site_holds_the_page_side_the_worker_of_the_worker_mode_and_the_splash(self, fixture: DesktopFixture):
        backend = WebBackend(fixture.context)
        product = fixture.resolve(self.app(fixture), "web")
        built = backend.build(backend.prepare(product, DesktopFixture.folders(product)))
        assert (built.path / "haylen-page.js").is_file()
        assert (built.path / "haylen-worker.js").is_file()
        assert (built.path / "haylen-splash.css").is_file()
        assert (built.path / "haylen-splash.js").is_file()

        (built.path / "haylen-worker.js").unlink()
        assert [check.detail for check in backend.verify(built).failures] == ['The site lacks "haylen-worker.js", which a page of the app loads.']

    def test_a_release_follows_the_release_that_the_request_names(self, fixture: DesktopFixture, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        content = ContentFixture(tmp_path / "content", monkeypatch)
        monkeypatch.setattr(Repository, "APPS", tmp_path / "apps")
        monkeypatch.setattr(ReleaseTool, "of", staticmethod(lambda context, product: content.releases))
        product = fixture.resolve(self.app(fixture), "web", Configuration.RELEASE)
        shipped = tmp_path / "shipped"
        followed = dataclasses.replace(product, request=dataclasses.replace(product.request, previous_release=shipped))
        WebBackend(fixture.context).prepare(followed, DesktopFixture.folders(followed))

        build = content.commands("build")[0]
        assert build[build.index("--previous") + 1] == str(shipped.resolve())

    def test_a_release_site_minifies_its_page_scripts_and_leaves_the_runtime(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        site = tmp_path / "site"
        for name in ("loader.js", "haylen.js", "haylen-content-store.js", "scripts/app.js", "plugins/banner/banner.js", "plugins/banner/style.css"):
            (site / name).parent.mkdir(parents=True, exist_ok=True)
            (site / name).write_text("const value = 1;\n", encoding="utf-8")
        fixture = DesktopFixture(tmp_path / "fixture", monkeypatch)
        commands = []
        monkeypatch.setattr(Emscripten, "node", staticmethod(lambda: Path("node")))
        monkeypatch.setattr(fixture.context.process, "run", lambda command, **_: commands.append(command))
        WebSite(fixture.context, tmp_path / "project", site).minify()

        minified = {Path(command[2]).relative_to(site).as_posix(): command for command in commands}
        assert sorted(minified) == ["loader.js", "plugins/banner/banner.js", "scripts/app.js"]
        assert "--module" in minified["plugins/banner/banner.js"]
        assert "--module" not in minified["loader.js"]

    def test_the_isolating_opener_policy_refuses_plugins_that_open_screens(self, fixture: DesktopFixture):
        backend = WebBackend(fixture.context)
        product = fixture.resolve(self.app(fixture), "web")
        built = backend.build(backend.prepare(product, DesktopFixture.folders(product)))
        with pytest.raises(InvalidOptionError, match='The plugins "banner" open screens'):
            backend.run(built, LaunchRequest(None, True, "127.0.0.1", 0, 0, {"coop": "same-origin"}))
