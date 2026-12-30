import dataclasses
import html
import json
import re
import zipfile
from pathlib import Path

import pytest

from haylen.content.protected_release import ProtectedRelease
from haylen.content.release_start import ReleaseStart
from haylen.content.release_tool import ReleaseTool
from haylen.core.errors.invalid_contribution_error import InvalidContributionError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.repository import Repository
from haylen.model.build_product import BuildProduct
from haylen.model.configuration import Configuration
from haylen.platforms.web.web_addresses import WebAddresses
from haylen.platforms.web.web_backend import WebBackend
from haylen.platforms.web.web_policy import WebPolicy
from haylen.platforms.web.web_project import WebProject
from haylen.platforms.web.web_runtime import WebRuntime
from haylen.platforms.web.web_site import WebSite
from haylen.platforms.web.web_verifier import WebVerifier
from haylen.toolchains.emscripten import Emscripten
from tests.content.content_fixture import ContentFixture
from tests.platforms.desktop.desktop_fixture import DesktopFixture


class WebBackendTest:
    """The site of an app: the page of the template, the web modules of its plugins in load order, the splash of `haylen.json` and, in Debug, the zipped package that the runtime of the app plays."""

    @pytest.fixture
    def fixture(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> DesktopFixture:
        fixture = DesktopFixture(tmp_path, monkeypatch)
        # The runtime that Emscripten links holds the files of the web player of the SDK.
        monkeypatch.setattr(WebRuntime, "link", lambda runtime, prepared: prepared.product.primary.sdk.file("player"))
        return fixture

    def app(self, fixture: DesktopFixture, document: dict | None = None) -> Path:
        app = fixture.app({"plugins": {"banner": {"parameters": {"color": "#1D3557"}}}, **(document or {})}, "garden")
        module = "export default class BannerPlugin {\n    start(context) {\n        context.addScreen('banner', () => {});\n    }\n}\n"
        files = {"web/banner.js": module, "web/style.js": "export const style = 1;\n", "android/Banner.kt": "class Banner\n"}
        parameters = {"color": {"type": "string", "default": "#000000", "description": "The color."}}
        fixture.plugin(app, "banner", ["web"], [], files, parameters, {"web": {"module": "web/banner.js"}})
        return app

    def test_the_site_holds_the_page_and_the_web_modules_of_the_plugins(self, fixture: DesktopFixture):
        app = self.app(fixture, {"platforms": {"web": {"files": {"loader.css": "native/web/loader.css"}}}})
        (app / "native" / "web").mkdir(parents=True)
        (app / "native" / "web" / "loader.css").write_text(":root {}\n", encoding="utf-8")
        product = fixture.resolve(app, "web")
        project = WebBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project

        index = (project / "index.html").read_text(encoding="utf-8")
        assert '<script src="haylen-splash.js"></script>\n    <script src="loader.js" data-config="config.json"></script>\n' in index
        assert index.count('src="loader.js"') == 1
        assert f"<title>{product.app.name}</title>" in index
        assert (project / "loader.css").read_text(encoding="utf-8") == ":root {}\n"
        assert sorted(path.name for path in (project / "plugins" / "banner").iterdir()) == ["banner.js", "style.js"]

        listed = json.loads((project / "haylen-plugins.json").read_text(encoding="utf-8"))
        assert listed == {"plugins": [{"id": "banner", "version": "1.0.0", "parameters": {"color": "#1D3557"}, "module": "plugins/banner/banner.js"}]}
        config = json.loads((project / "config.json").read_text(encoding="utf-8"))
        assert "plugins" not in config
        assert "appGroups" not in config
        assert config["splash"] == {"logo": "splash.svg", "background": "rgba(0, 0, 0, 1.000)"}
        with zipfile.ZipFile(project / "app.zip") as archive:
            assert "plugins/banner/plugin.json" in archive.namelist()
        # The page hands the runtime the zipped package, so the runtime preloads no second copy of it.
        assert "haylen_add_app(haylen LUA)" in (project / WebProject.RUNTIME / "CMakeLists.txt").read_text(encoding="utf-8")

    def test_the_page_loads_the_app_groups_of_the_storage(self, fixture: DesktopFixture):
        app = fixture.app({"storage": {"appGroups": ["group.com.example.notes"]}}, "notes")
        product = fixture.resolve(app, "web")
        project = WebBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project

        config = json.loads((project / "config.json").read_text(encoding="utf-8"))
        assert config["appGroups"] == ["group.com.example.notes"]

    def test_the_page_leaves_the_keys_of_the_browser_to_it_unless_the_app_takes_them(self, fixture: DesktopFixture):
        for name, section, taken in (("shop", {}, None), ("shooter", {"platforms": {"web": {"takeBrowserKeys": True}}}, True)):
            product = fixture.resolve(fixture.app(section, name), "web")
            project = WebBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project

            assert json.loads((project / "config.json").read_text(encoding="utf-8")).get("takeBrowserKeys") is taken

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
        app = fixture.cpp_app()
        product = fixture.resolve(app, "web")
        folders = DesktopFixture.folders(product)
        project = WebBackend(fixture.context).prepare(product, folders).project
        cmake = (project / WebProject.RUNTIME / "CMakeLists.txt").read_text(encoding="utf-8")
        assert f"set(haylen_DIR [[{product.primary.sdk.file('cmake').as_posix()}]])" in cmake
        assert f"haylen_add_app(haylen CPP SOURCES [[{(app / 'src' / 'App.cpp').as_posix()}]])" in cmake
        assert (project / "app.zip").is_file()

    def test_a_debug_site_links_the_runtime_of_the_app_and_records_the_sizes_of_its_downloads(self, fixture: DesktopFixture):
        backend = WebBackend(fixture.context)
        product = fixture.resolve(self.app(fixture), "web")
        built = backend.build(backend.prepare(product, DesktopFixture.folders(product)))

        config = json.loads((built.path / "config.json").read_text(encoding="utf-8"))
        assert config["wasmEncoding"] == "identity"
        assert config["sizes"] == {"app.zip": (built.path / "app.zip").stat().st_size, "haylen.wasm": (built.path / "haylen.wasm").stat().st_size}
        assert "release" not in config
        assert all((built.path / name).is_file() for name in ("haylen-page.js", "haylen-worker.js", "haylen-splash.css", "haylen-splash.js"))
        assert backend.verify(built).passed
        worker = (built.path / "haylen-worker.js").rename(built.path.parent / "haylen-worker.js")
        assert [check.detail for check in backend.verify(built).failures] == ['The site lacks "haylen-worker.js", which a page of the app loads.']
        worker.rename(built.path / "haylen-worker.js")

        (built.path / "plugins" / "banner" / "banner.js").unlink()
        assert [check.detail for check in backend.verify(built).failures] == ['The site lacks the web module of the plugin "banner" that "haylen-plugins.json" lists. Prepare the app again.']

    def test_a_release_site_leads_the_page_to_the_content_of_each_file_and_the_verification_finds_a_file_that_changed(self, fixture: DesktopFixture):
        backend = WebBackend(fixture.context)
        app = self.app(fixture)
        (app / "plugins" / "banner" / "web" / "banner.js").write_text('import { style } from "./style.js";\nexport default class BannerPlugin {}\n', encoding="utf-8")
        product = fixture.resolve(app, "web")
        site = backend.build(backend.prepare(product, DesktopFixture.folders(product))).path
        (site / "app").mkdir()
        (site / "app" / "app.hmanifest").write_bytes(b"manifest")
        (site / "app" / "0a1b.hpak").write_bytes(b"shard")
        addresses = WebAddresses(site)
        addresses.write()

        index = (site / "index.html").read_text(encoding="utf-8")
        config = json.loads((site / "config.json").read_text(encoding="utf-8"))
        assert f'src="{addresses.address("loader.js")}" data-config="{addresses.address("config.json")}"' in index
        assert config["addresses"]["app/app.hmanifest"] == addresses.address("app/app.hmanifest")
        assert config["addresses"]["app/0a1b.hpak"] == "app/0a1b.hpak"
        # One module of a plugin that imports another by its plain path reaches the address that the page itself imports.
        imports = json.loads(re.search('<script type="importmap">(.*?)</script>', index).group(1))["imports"]
        assert imports["haylen-plugin:banner"] == imports["./plugins/banner/banner.js"] == f"./{addresses.address('plugins/banner/banner.js')}"
        assert imports["./plugins/banner/style.js"] == f"./{addresses.address('plugins/banner/style.js')}"
        assert addresses.problems() == []
        assert WebVerifier.policy(site / "index.html") == []

        (site / "app" / "app.hmanifest").write_bytes(b"another")
        (site / "plugins" / "banner" / "style.js").write_text("export const style = 2;\n", encoding="utf-8")
        assert [re.search('"([^"]+)"', problem).group(1) for problem in WebAddresses(site).problems()] == ["app/app.hmanifest", "plugins/banner/style.js"]

        (site / "index.html").write_text(index.replace("<title>", "<style></style><title>"), encoding="utf-8")
        assert "before its policy" in WebVerifier.policy(site / "index.html")[0]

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

    def test_a_release_site_counts_the_content_of_each_graphics_api(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        project, runtime, shipped = (tmp_path / name for name in ("project", "runtime", "shipped"))
        for path, text in ((project / "config.json", "{}"), (runtime / "haylen.wasm", "module"), (shipped / "app.hmanifest", "manifest"), (shipped / "ab.hpak", "shard")):
            path.parent.mkdir(exist_ok=True)
            path.write_text(text, encoding="utf-8")
        fixture = DesktopFixture(tmp_path / "fixture", monkeypatch)
        release = ProtectedRelease("web", shipped, shipped, {})
        WebSite(fixture.context, project, tmp_path / "site").assemble(runtime, release, ReleaseStart(("app.hmanifest",), 7, {"wgsl": 2, "glsl300es": 5}))

        config = json.loads((tmp_path / "site" / "config.json").read_text(encoding="utf-8"))
        assert config["release"] == {"files": ["app.hmanifest"], "content": {"webGpu": 9, "webGl2": 12}}
        assert config["sizes"] == {"app/app.hmanifest": len("manifest"), "haylen.wasm": len("module")}, "The rest of the release comes through the runtime."

    def test_a_release_site_minifies_its_page_scripts_and_leaves_the_runtime(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        site = tmp_path / "site"
        for name in ("loader.js", "haylen.js", "haylen-content-store.js", "plugins/banner/banner.js", "plugins/banner/style.css"):
            (site / name).parent.mkdir(parents=True, exist_ok=True)
            (site / name).write_text("const value = 1;\n", encoding="utf-8")
        fixture = DesktopFixture(tmp_path / "fixture", monkeypatch)
        commands = []
        monkeypatch.setattr(Emscripten, "node", staticmethod(lambda: Path("node")))
        monkeypatch.setattr(fixture.context.process, "run", lambda command, **_: commands.append(command))
        WebSite(fixture.context, tmp_path / "project", site).minify()

        minified = {Path(command[2]).relative_to(site).as_posix(): command for command in commands}
        assert sorted(minified) == ["loader.js", "plugins/banner/banner.js"]
        assert "--module" in minified["plugins/banner/banner.js"]
        assert "--module" not in minified["loader.js"]

    def test_a_site_takes_the_runtime_of_the_web_player_only_for_an_app_whose_runtime_holds_nothing_of_its_own(self, fixture: DesktopFixture, monkeypatch: pytest.MonkeyPatch):
        monkeypatch.setattr(WebRuntime, "link", lambda runtime, prepared: pytest.fail("The site linked a runtime."))
        backend = WebBackend(fixture.context)

        def build(app: Path) -> BuildProduct:
            resolved = fixture.resolve(app, "web")
            product = dataclasses.replace(resolved, request=dataclasses.replace(resolved.request, player_runtime=True))
            return backend.build(backend.prepare(product, DesktopFixture.folders(product)))

        built = build(self.app(fixture))
        assert (built.path / "haylen.wasm").read_bytes() == (built.prepared.product.primary.sdk.file("player") / "haylen.wasm").read_bytes()
        assert backend.verify(built).passed

        kit = fixture.app({"plugins": {"camera-kit": {}}}, "camera")
        fixture.plugin(kit, "camera-kit", ["web"], [], {"engine/CMakeLists.txt": ""}, None, {"engine": {"cmake": "engine", "entry": "haylen_plugin_camera_kit"}})
        cases = (
            (fixture.cpp_app(), "code of its own"),
            (kit, "the engine parts of its plugins"),
            (fixture.app({"engine": {"remove": ["haylen.gltf"]}}, "small"), "the plugins of the engine that it chooses"),
        )
        for app, own in cases:
            with pytest.raises(UnsupportedTargetError, match=f"its own runtime holds {own}"):
                build(app)

    def test_the_site_carries_the_policy_the_scripts_and_the_methods_that_need_an_activation(self, fixture: DesktopFixture):
        app = self.app(fixture, {"platforms": {"web": {"policy": {"permissionsPolicy": {"camera": ["self"]}}}}})
        sdk = "https://sdk.example.com/sdk.js"
        contributions = [
            {"type": "web.script", "platforms": ["web"], "src": sdk, "integrity": "sha384-abc"},
            {"type": "web.script", "platforms": ["web"], "file": "web/vendor/local.js"},
            {
                "type": "web.policy",
                "platforms": ["web"],
                "values": {"contentSecurityPolicy": {"script-src-elem": ["https://cdn.example.com"], "frame-src": ["https://ads.example.com"], "frame-ancestors": ["https://portal.example.com"]}},
            },
        ]
        files = {"web/ads.js": "export default class AdsPlugin {\n    start(context) {}\n}\n", "web/vendor/local.js": "var local = 1;\n"}
        fixture.plugin(app, "ads", ["web"], contributions, files, None, {"web": {"module": "web/ads.js", "userActivation": ["show"]}})
        document = json.loads((app / "haylen.json").read_text(encoding="utf-8"))
        document["plugins"]["ads"] = {}
        (app / "haylen.json").write_text(json.dumps(document), encoding="utf-8")
        product = fixture.resolve(app, "web")
        project = WebBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project

        listed = {entry["id"]: entry for entry in json.loads((project / "haylen-plugins.json").read_text(encoding="utf-8"))["plugins"]}
        local = (project / "plugin-scripts" / "ads" / "web" / "vendor" / "local.js").read_bytes()
        assert listed["ads"]["scripts"] == [{"src": sdk, "integrity": "sha384-abc"}, {"src": "plugin-scripts/ads/web/vendor/local.js", "integrity": WebProject.integrity(local)}]
        assert listed["ads"]["userActivation"] == ["show"]

        headers = json.loads((project / "headers.json").read_text(encoding="utf-8"))["headers"]
        index = (project / "index.html").read_text(encoding="utf-8")
        policy = html.unescape(re.search('http-equiv="Content-Security-Policy" content="([^"]*)"', index).group(1))
        import_map = '{"imports":{"haylen-plugin:banner":"./plugins/banner/banner.js","haylen-plugin:ads":"./plugins/ads/ads.js"}}'
        assert f"script-src 'self' 'wasm-unsafe-eval' {sdk} {WebPolicy.hash(import_map)};" in policy
        assert "; frame-src 'self' https://ads.example.com;" in policy
        # A browser reads `script-src-elem` in place of `script-src` for the scripts of the page, so it allows them too.
        assert policy.endswith(f"; script-src-elem 'self' 'wasm-unsafe-eval' {sdk} {WebPolicy.hash(import_map)} https://cdn.example.com")
        assert headers["Permissions-Policy"] == "camera=(self)"
        assert "Cross-Origin-Opener-Policy" not in headers
        # The page cannot carry the directives of who may hold it in a frame, and nothing of the header changes with the content of the site.
        assert headers["Content-Security-Policy"] == "frame-ancestors https://portal.example.com"
        assert "frame-ancestors" not in policy
        assert f'<script type="importmap">{import_map}</script>' in index
        assert '<link rel="manifest" href="manifest.webmanifest">' in index

    def test_the_site_of_an_app_with_immersive_sessions_allows_the_tracking_of_webxr(self, fixture: DesktopFixture):
        policy = {"permissionsPolicy": {"camera": ["self"], "xr-spatial-tracking": ["https://editor.example.com"]}}
        app = self.app(fixture, {"xr": {"modes": ["immersiveVr"]}, "platforms": {"web": {"policy": policy}}})
        product = fixture.resolve(app, "web")
        project = WebBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project

        headers = json.loads((project / "headers.json").read_text(encoding="utf-8"))["headers"]
        assert headers["Permissions-Policy"] == 'camera=(self), xr-spatial-tracking=(self "https://editor.example.com")'

    def test_two_plugins_that_load_one_script_with_different_hashes_stop_the_preparation(self, fixture: DesktopFixture):
        app = self.app(fixture)
        for plugin, integrity in (("first", "sha384-aaa"), ("second", "sha384-bbb")):
            contribution = {"type": "web.script", "platforms": ["web"], "src": "https://sdk.example.com/sdk.js", "integrity": integrity}
            fixture.plugin(app, plugin, ["web"], [contribution], {"web/main.js": "export default class MainPlugin {\n    start(context) {}\n}\n"}, None, {"web": {"module": "web/main.js"}})
        document = json.loads((app / "haylen.json").read_text(encoding="utf-8"))
        document["plugins"] |= {"first": {}, "second": {}}
        (app / "haylen.json").write_text(json.dumps(document), encoding="utf-8")
        product = fixture.resolve(app, "web")
        with pytest.raises(InvalidContributionError, match=r'"sha384-aaa" for "first".*"sha384-bbb" for "second"'):
            WebBackend(fixture.context).prepare(product, DesktopFixture.folders(product))

    def test_the_site_holds_the_service_worker_the_manifest_and_the_well_known_files_of_its_plugins(self, fixture: DesktopFixture):
        app = self.app(fixture, {"platforms": {"web": {"manifest": {"display": "fullscreen"}}}})
        association = {"applinks": {"details": [{"appIDs": ["${team}.com.haylen.app.garden"], "components": [{"/": "/open/*"}]}]}}
        contributions = [
            {"type": "web.serviceWorker", "platforms": ["web"], "file": "web/push-worker.js"},
            {"type": "web.manifest", "platforms": ["web"], "values": {"gcm_sender_id": "103953800507"}},
            {"type": "web.wellKnownFile", "platforms": ["web"], "values": {"apple-app-site-association": association}},
        ]
        parameters = {"team": {"type": "string", "default": "ABCDE12345", "description": "The team."}}
        fixture.plugin(
            app,
            "push",
            ["web"],
            contributions,
            {"web/push.js": "export default class PushPlugin {\n    start(context) {}\n}\n", "web/push-worker.js": "self.addEventListener('push', () => {});\n"},
            parameters,
            {"web": {"module": "web/push.js"}},
        )
        document = json.loads((app / "haylen.json").read_text(encoding="utf-8"))
        document["plugins"]["push"] = {}
        (app / "haylen.json").write_text(json.dumps(document), encoding="utf-8")
        product = fixture.resolve(app, "web")
        project = WebBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project

        assert (project / "haylen-service-worker.js").read_text(encoding="utf-8").endswith('importScripts("plugin-scripts/push/web/push-worker.js");\n')
        assert json.loads((project / "config.json").read_text(encoding="utf-8"))["serviceWorker"] == "haylen-service-worker.js"
        manifest = json.loads((project / "manifest.webmanifest").read_text(encoding="utf-8"))
        assert (manifest["name"], manifest["display"], manifest["gcm_sender_id"]) == (product.app.name, "fullscreen", "103953800507")
        well_known = json.loads((project / ".well-known" / "apple-app-site-association").read_text(encoding="utf-8"))
        assert well_known["applinks"]["details"][0]["appIDs"] == ["ABCDE12345.com.haylen.app.garden"]

    def test_the_site_leaves_out_the_editor_modules_of_plugins_and_a_missing_one_stops_the_preparation(self, fixture: DesktopFixture):
        app = self.app(fixture)
        contribution = {"type": "web.editorModule", "platforms": ["web"], "file": "web/inspectors.js"}
        folder = fixture.plugin(app, "kit", ["web"], [contribution], {"web/inspectors.js": "export default class Inspectors {\n    start(context) {}\n}\n"})
        document = json.loads((app / "haylen.json").read_text(encoding="utf-8"))
        document["plugins"]["kit"] = {}
        (app / "haylen.json").write_text(json.dumps(document), encoding="utf-8")
        product = fixture.resolve(app, "web")
        project = WebBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project
        assert not list(project.rglob("inspectors.js"))

        (folder / "web" / "inspectors.js").unlink()
        product = fixture.resolve(app, "web")
        with pytest.raises(InvalidContributionError, match=re.escape('The editor module "web/inspectors.js" of the contribution "web.editorModule" of the plugin "kit"')):
            WebBackend(fixture.context).prepare(product, DesktopFixture.folders(product))

    def test_the_file_types_of_plugins_join_the_file_handlers_of_the_manifest(self, fixture: DesktopFixture):
        level = {"type": "fileType", "platforms": ["web"], "identifier": "com.example.level", "name": "Island level", "extensions": [".level", ".lvl"], "mimeTypes": ["application/x-island-level"]}
        app = fixture.app({"plugins": {"files": {}}}, "garden")
        fixture.plugin(app, "files", ["web"], [level])
        product = fixture.resolve(app, "web")
        project = WebBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project
        manifest = json.loads((project / "manifest.webmanifest").read_text(encoding="utf-8"))
        assert manifest["file_handlers"] == [{"action": "./", "accept": {"application/x-island-level": [".level", ".lvl"]}}]

        handlers = fixture.app({"plugins": {"files": {}}}, "orchard")
        fixture.plugin(handlers, "files", ["web"], [level, {"type": "web.manifest", "platforms": ["web"], "values": {"file_handlers": []}}])
        product = fixture.resolve(handlers, "web")
        with pytest.raises(InvalidContributionError, match=re.escape('The key "file_handlers" of the web app manifest comes from')):
            WebBackend(fixture.context).prepare(product, DesktopFixture.folders(product))

    def test_a_plugin_that_renames_the_app_in_the_manifest_stops_the_preparation(self, fixture: DesktopFixture):
        app = self.app(fixture, {"platforms": {"web": {"manifest": {"name": "Other"}}}})
        product = fixture.resolve(app, "web")
        with pytest.raises(InvalidContributionError, match=re.escape('The key "name" of the web app manifest comes from "haylen.json"')):
            WebBackend(fixture.context).prepare(product, DesktopFixture.folders(product))

    def test_cross_origin_isolation_refuses_plugins_that_open_screens(self, fixture: DesktopFixture):
        app = self.app(fixture, {"platforms": {"web": {"policy": {"crossOriginIsolated": True}}}})
        product = fixture.resolve(app, "web")
        with pytest.raises(InvalidContributionError, match='the plugins "banner" open'):
            WebBackend(fixture.context).prepare(product, DesktopFixture.folders(product))
