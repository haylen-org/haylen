import json
import re
import xml.etree.ElementTree as ElementTree
from pathlib import Path
from types import MappingProxyType

import pytest

from haylen.cmake.cmake_app import CMakeApp
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.repository import Repository
from haylen.model.app_category import AppCategory
from haylen.model.app_manifest import AppManifest
from haylen.model.build_product import BuildProduct
from haylen.model.configuration import Configuration
from haylen.model.package_request import PackageRequest
from haylen.model.preparation_state import PreparationState
from haylen.model.prepared_project import PreparedProject
from haylen.model.verification_check import VerificationCheck
from haylen.native.pe_file import PeFile
from haylen.pipeline.generic_verifier import GenericVerifier
from haylen.platforms.desktop.desktop_app import DesktopApp
from haylen.platforms.desktop.desktop_backend import DesktopBackend
from haylen.platforms.desktop.desktop_installer import DesktopInstaller
from haylen.platforms.desktop.desktop_layout import DesktopLayout
from haylen.platforms.desktop.desktop_verifier import DesktopVerifier
from haylen.platforms.desktop.linux_categories import LinuxCategories
from haylen.platforms.desktop.linux_entries import LinuxEntries
from haylen.platforms.desktop.windows_libraries import WindowsLibraries
from haylen.platforms.desktop.windows_resources import WindowsResources
from haylen.resolution.project_resolver import ProjectResolver
from tests.platforms.desktop.desktop_fixture import DesktopFixture
from tests.support.pe_binaries import PeBinaries


class DesktopProjectTest:
    """The CMake project of a Windows or Linux app, which the desktop backend generates whole from the template of its platform and the values of `haylen.json`."""

    @pytest.fixture
    def fixture(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> DesktopFixture:
        return DesktopFixture(tmp_path, monkeypatch)

    def prepare(self, fixture: DesktopFixture, app: Path, target: str) -> Path:
        product = fixture.resolve(app, target)
        return DesktopBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project

    def test_the_publisher_follows_the_name_and_the_executable_follows_the_folder(self, fixture: DesktopFixture):
        app = DesktopApp.of(AppManifest.load(fixture.app({"name": "Sky Garden"}, "Sky Garden")))
        assert (app.description, app.company, app.copyright, app.website) == ("Sky Garden", "Sky Garden", "Copyright © Sky Garden", "")
        assert app.executable == "sky-garden"

        assert DesktopApp.of(AppManifest.load(fixture.app({}, "日本"))).executable == AppManifest.DEFAULT_SLUG

        app = DesktopApp.of(AppManifest.load(fixture.app({"name": "Sky Garden", "company": "Harbor Games", "website": "https://harbor.example"}, "garden")))
        assert (app.company, app.copyright, app.website) == ("Harbor Games", "Copyright © Harbor Games", "https://harbor.example")

    @pytest.mark.parametrize("name", ["app", "Lib", "licenses"])
    def test_a_linux_executable_takes_no_name_of_the_folders_next_to_it(self, fixture: DesktopFixture, name: str):
        with pytest.raises(InvalidManifestError, match=f'gives the executable "{name.lower()}", which is the name of a folder next to the executable of a Linux app'):
            self.prepare(fixture, fixture.app({}, name), "linux")

    def test_values_reach_cmake_and_resource_scripts_as_they_are(self, fixture: DesktopFixture):
        assert CMakeApp.text("Sky Garden") == "[[Sky Garden]]"
        assert CMakeApp.text('A "quoted" ${name}; with ]] inside') == '[=[A "quoted" ${name}; with ]] inside]=]'
        assert WindowsResources.text('The "Garden" \\ Sky') == '"The ""Garden"" \\\\ Sky"'

        project = self.prepare(fixture, fixture.app({"name": "Sky ]] Garden"}, "garden"), "windows")
        values = (project / "app.cmake").read_text(encoding="utf-8")
        assert "set(HAYLEN_APP_NAME [=[Sky ]] Garden]=])" in values
        assert 'haylen_add_app(main LUA CONTENT "${HAYLEN_APP_CONTENT}")' in values

    def test_the_plugins_compile_for_the_c_runtime_of_the_engine_as_the_app_does(self, fixture: DesktopFixture):
        app = fixture.app({"plugins": {"camera-kit": {}}}, "camera")
        fixture.plugin(app, "camera-kit", ["windows"], [], {"engine/CMakeLists.txt": ""}, None, {"engine": {"cmake": "engine", "entry": "haylen_plugin_camera_kit"}})

        # A target takes the runtime that stands when CMake makes it, so the value comes before the app and its plugins.
        values = (self.prepare(fixture, app, "windows") / "app.cmake").read_text(encoding="utf-8")
        runtime = values.index("set(CMAKE_MSVC_RUNTIME_LIBRARY [[MultiThreadedDLL]])")
        assert runtime < values.index("haylen_add_app(main") < values.index("add_subdirectory(")

    def test_the_install_folder_and_the_shortcuts_of_windows_take_a_name_that_a_file_holds(self, fixture: DesktopFixture):
        project = self.prepare(fixture, fixture.app({"name": "Island: Day/Night?"}, "island"), "windows")
        assert "set(HAYLEN_APP_FILE_NAME [[Island Day-Night]])" in (project / "app.cmake").read_text(encoding="utf-8")

    def test_the_certificate_of_each_build_signs_the_windows_app(self, fixture: DesktopFixture):
        # The project reads the certificate from its values, so a build with one signs in the tree that a build without one configured.
        unsigned = self.prepare(fixture, fixture.app({}, "unsigned"), "windows")
        assert "set(HAYLEN_APP_SIGNED [[OFF]])" in (unsigned / "app.cmake").read_text(encoding="utf-8")
        fixture.context.environment["HAYLEN_WINDOWS_CERTIFICATE_THUMBPRINT"] = "0123456789abcdef"
        signed = self.prepare(fixture, fixture.app({}, "signed"), "windows")
        assert "set(HAYLEN_APP_SIGNED [[ON]])" in (signed / "app.cmake").read_text(encoding="utf-8")

    @pytest.mark.parametrize("target", ["windows", "linux"])
    def test_the_executable_links_the_engine_parts_of_the_plugins_and_lists_them(self, fixture: DesktopFixture, target: str):
        app = fixture.app({"plugins": {"camera-kit": {}}}, "camera")
        engine = {"engine": {"cmake": "engine", "entry": "haylen_plugin_camera_kit"}}
        camera = fixture.plugin(app, "camera-kit", ["windows", "linux"], [], {"engine/CMakeLists.txt": ""}, None, engine)

        project = self.prepare(fixture, app, target)
        values = (project / "app.cmake").read_text(encoding="utf-8")

        assert 'target_sources(main PRIVATE "${CMAKE_CURRENT_LIST_DIR}/HaylenAppPlugins.cpp" "${CMAKE_CURRENT_LIST_DIR}/HaylenAppNativeLibraries.cpp")' in values
        assert "  set(BUILD_SHARED_LIBS OFF)" in values
        assert f"  add_subdirectory([[{(camera.resolve() / 'engine').as_posix()}]] [[haylen-plugins/camera-kit]])" in values
        assert "target_link_libraries(main PRIVATE haylen-plugin-camera-kit)" in values
        assert '{"camera-kit", &haylen_plugin_camera_kit}' in (project / "HaylenAppPlugins.cpp").read_text(encoding="utf-8")

    def test_the_version_resource_takes_the_values_of_haylen_json(self, fixture: DesktopFixture):
        app = DesktopApp.of(AppManifest.load(fixture.app({"name": "Sky Garden", "version": "1.2"}, "sky-garden")))
        header = WindowsResources.header(app, "haylen.json")
        assert '#define HAYLEN_APP_EXECUTABLE "sky-garden.exe"' in header
        assert '#define HAYLEN_APP_COPYRIGHT "Copyright © Sky Garden"' in header
        assert "#define HAYLEN_APP_VERSION_NUMBERS 1, 2, 0, 1" in header
        assert '#define HAYLEN_APP_VERSION "1.2"' in header

        # The fourth number is the build number, and the resource holds numbers of 16 bits alone.
        app = DesktopApp.of(AppManifest.load(fixture.app({"version": "1.2", "build": 37}, "built")))
        assert "#define HAYLEN_APP_VERSION_NUMBERS 1, 2, 0, 37" in WindowsResources.header(app, "haylen.json")
        app = DesktopApp.of(AppManifest.load(fixture.app({"version": "1.2", "build": 65536}, "large")))
        with pytest.raises(InvalidManifestError, match=r'The version of a Windows app holds numbers up to 65535, and the "version" "1\.2" or the "build" "65536" of'):
            WindowsResources.header(app, "haylen.json")

    def test_the_desktop_entry_of_the_app_wins_and_gains_what_it_lacks(self):
        entries = LinuxEntries()
        own = "# A comment.\n[Desktop Entry]\nType=Application\nName=Garden\n\n[Desktop Action New]\nName=New\n"
        completed = entries.complete_entry(own, {"Name": "Sky Garden", "Comment": "Tab\tand\nline", "Exec": "sky-garden"}, "app.desktop")
        assert completed == "# A comment.\n[Desktop Entry]\nType=Application\nName=Garden\nComment=Tab\\tand\\nline\nExec=sky-garden\n\n[Desktop Action New]\nName=New\n"
        assert entries.warnings == ['The key "Name" of `app.desktop` keeps its value "Garden", while "haylen.json" gives "Sky Garden".']
        with pytest.raises(InvalidManifestError, match='has no "\\[Desktop Entry\\]" group'):
            entries.complete_entry("[Desktop Action New]\n", {}, "app.desktop")

    def test_the_metainfo_of_the_app_wins_and_gains_the_elements_of_haylen_json(self, fixture: DesktopFixture):
        app = DesktopApp.of(AppManifest.load(fixture.app({"name": "Sky Garden", "identifier": "com.haylen.app.skygarden", "website": "https://garden.example"}, "garden")))
        entries = LinuxEntries()
        kept = '<name>Garden</name><name xml:lang="pt">Jardim</name><developer id="org.garden"><name>Gardeners</name></developer><url type="bugtracker">https://garden.example/bugs</url>'
        own = f'<?xml version="1.0"?>\n<component type="desktop-application">{kept}<project_license>MIT</project_license></component>'
        completed = entries.complete_metainfo(own, LinuxEntries.elements(app), "app.metainfo.xml")
        component = ElementTree.fromstring(completed.split("\n", 1)[1])
        assert [child.tag for child in component][:5] == ["id", "summary", "description", "launchable", "url"]
        assert component.findtext("name") == "Garden"
        assert {url.get("type"): url.text for url in component.findall("url")} == {"homepage": "https://garden.example", "bugtracker": "https://garden.example/bugs"}
        assert component.find("launchable").text == "com.haylen.app.skygarden.desktop"
        assert entries.warnings == [
            'The element "name" of `app.metainfo.xml` keeps its value "Garden", while "haylen.json" gives "Sky Garden".',
            'The element "developer" of `app.metainfo.xml` keeps its value "Gardeners", while "haylen.json" gives "Sky Garden".',
        ]
        generated = {element.tag: element for element in LinuxEntries.elements(app)}
        assert generated["developer"].get("id") == "com.haylen.app"
        with pytest.raises(InvalidManifestError, match="is not valid XML"):
            entries.complete_metainfo("<component>", [], "app.metainfo.xml")

    def test_the_category_reaches_the_desktop_entry_the_metainfo_and_the_debian_section(self, fixture: DesktopFixture):
        project = self.prepare(fixture, fixture.app({"category": "music"}, "radio"), "linux")
        entry = (project / "resources" / "app.desktop").read_text(encoding="utf-8").splitlines()
        metainfo = ElementTree.fromstring((project / "resources" / "app.metainfo.xml").read_text(encoding="utf-8").split("\n", 1)[1])
        values = (project / "app.cmake").read_text(encoding="utf-8")

        assert [line for line in entry if line.startswith("Categories=")] == ["Categories=AudioVideo;Audio;"]
        assert [category.text for category in metainfo.find("categories")] == ["AudioVideo", "Audio"]
        assert "set(HAYLEN_APP_DEBIAN_SECTION [[sound]])" in values
        assert set(LinuxCategories.MENU) == set(LinuxCategories.DEBIAN_SECTIONS) == set(AppCategory)

    def test_an_app_without_a_category_lists_none_and_takes_the_debian_section_of_the_rest(self, fixture: DesktopFixture):
        project = self.prepare(fixture, fixture.app({}, "notes"), "linux")
        entry = (project / "resources" / "app.desktop").read_text(encoding="utf-8")
        metainfo = ElementTree.fromstring((project / "resources" / "app.metainfo.xml").read_text(encoding="utf-8").split("\n", 1)[1])

        assert "Categories=" not in entry
        assert not LinuxEntries.has_categories(entry)
        assert metainfo.find("categories") is None
        assert "set(HAYLEN_APP_DEBIAN_SECTION [[misc]])" in (project / "app.cmake").read_text(encoding="utf-8")

    def test_a_release_build_needs_an_identifier_of_the_developer_while_a_debug_build_takes_the_generated_one(self, fixture: DesktopFixture):
        app = fixture.app({"identifier": None}, "notes")
        project = self.prepare(fixture, app, "linux")
        generated = AppManifest.load(app).identifier
        assert f"set(HAYLEN_APP_IDENTIFIER [[{generated}]])" in (project / "app.cmake").read_text(encoding="utf-8")
        staged = DesktopFixture.folders(fixture.resolve(app, "linux")).package / AppManifest.FILE
        assert json.loads(staged.read_text(encoding="utf-8"))["identifier"] == generated

        with pytest.raises(InvalidManifestError, match=re.escape(f'{ProjectResolver.RELEASE_IDENTIFIER}, and `{AppManifest.load(app).origin}` names no "identifier".')):
            fixture.resolve(app, "linux", Configuration.RELEASE)

    def test_the_linux_installer_stops_an_app_whose_desktop_entry_lists_no_categories(self, fixture: DesktopFixture):
        app = fixture.app({}, "notes")
        product = fixture.resolve(app, "linux", Configuration.RELEASE)
        folders = DesktopFixture.folders(product)
        (folders.project / "resources").mkdir(parents=True)
        (folders.project / LinuxEntries.ENTRY).write_text("[Desktop Entry]\nType=Application\nName=Notes\n", encoding="utf-8")
        state = PreparationState("", DesktopBackend.NAME, "", "", "", None, "", "", MappingProxyType({}))
        built = BuildProduct(prepared=PreparedProject(product, folders, folders.project, DesktopBackend.NAME, state, False), path=folders.products, kind="app", components=(), auxiliary=())
        request = PackageRequest(DesktopInstaller.FORMAT, fixture.folder / "packages", {})

        with pytest.raises(InvalidManifestError) as raised:
            DesktopBackend(fixture.context).package(built, request)
        values = ", ".join(f'"{category.value}"' for category in AppCategory)
        assert raised.value.message == f'The Linux installer holds an AppImage, which needs the category of the app, and `{product.app.origin}` names none. Add "category" to it with one of {values}.'

        (folders.project / LinuxEntries.ENTRY).write_text("[Desktop Entry]\nType=Application\nCategories=Office;\n", encoding="utf-8")
        DesktopInstaller.require_categories(built)

    def test_the_verification_asks_for_the_shaders_of_3d_unless_the_app_leaves_3d_out(self, fixture: DesktopFixture):
        state = PreparationState("", DesktopBackend.NAME, "", "", "", None, "", "", MappingProxyType({}))
        for document, expected in (
            ({}, VerificationCheck.Outcome.FAILED),
            ({"graphics3d": {"features": ["shadows"]}}, VerificationCheck.Outcome.FAILED),
            ({"graphics3d": {"features": []}}, VerificationCheck.Outcome.PASSED),
            ({"engine": {"remove": ["haylen.gltf"]}}, VerificationCheck.Outcome.PASSED),
        ):
            product = fixture.resolve(fixture.app(document, "shapes"), "linux", Configuration.RELEASE)
            folders = DesktopFixture.folders(product)
            built = BuildProduct(prepared=PreparedProject(product, folders, folders.project, DesktopBackend.NAME, state, False), path=folders.products, kind="app", components=(), auxiliary=())
            assert GenericVerifier.shaders(built).outcome is expected, document

        shaders = folders.shaders / "haylen-shaders"
        shaders.mkdir(parents=True)
        (shaders / "mesh3d.shader").write_bytes(b"package")
        product = fixture.resolve(fixture.app({}, "shapes"), "linux", Configuration.RELEASE)
        built = BuildProduct(prepared=PreparedProject(product, folders, folders.project, DesktopBackend.NAME, state, False), path=folders.products, kind="app", components=(), auxiliary=())
        assert GenericVerifier.shaders(built).outcome is VerificationCheck.Outcome.PASSED

    # CMake 3.28, the oldest that the engine builds with, has no AppImage generator, and its CPack would fail after the .deb with a sentence that names no fix.
    def test_the_linux_installer_stops_a_cpack_older_than_the_appimage_generator(self):
        with pytest.raises(MissingToolchainError) as raised:
            DesktopInstaller.require_appimage_generator("cpack version 3.28.3\n")
        assert (
            raised.value.message
            == 'The Linux installer holds an AppImage, which the AppImage generator of CPack makes from CMake 4.2 on, and the "cpack" of this machine is 3.28. Install a newer CMake, such as with "pip install cmake", and package the app again.'
        )

        DesktopInstaller.require_appimage_generator("cpack version 4.2.0\n")
        DesktopInstaller.require_appimage_generator("cpack version 4.5.1\n")

    def test_the_files_of_the_section_replace_the_files_of_the_template(self, fixture: DesktopFixture):
        app = fixture.app({"platforms": {"linux": {"files": {"resources/app.desktop": "desktop/garden.desktop", "resources/icons": "desktop/icons"}}}}, "garden")
        (app / "desktop" / "icons").mkdir(parents=True)
        (app / "desktop" / "garden.desktop").write_text("[Desktop Entry]\nType=Application\nCategories=Education;\n", encoding="utf-8")
        (app / "desktop" / "icons" / "512.png").write_bytes(b"own icon")

        project = self.prepare(fixture, app, "linux")
        entry = (project / "resources" / "app.desktop").read_text(encoding="utf-8").splitlines()
        assert "Categories=Education;" in entry
        assert "Exec=garden" in entry
        assert (project / "resources" / "icons" / "512.png").read_bytes() == b"own icon"
        assert (project / "resources" / "icons" / "16.png").is_file()

    def test_a_cpp_app_compiles_its_sources_and_leaves_objective_c_to_apple_platforms(self, fixture: DesktopFixture):
        app = fixture.cpp_app({"cpp": {"sources": ["src"], "includeFolders": ["src"], "definitions": ["GARDEN=1"]}})
        values = (self.prepare(fixture, app, "linux") / "app.cmake").read_text(encoding="utf-8")
        assert f'haylen_add_app(main CPP SOURCES [[{(app / "src" / "App.cpp").as_posix()}]] CONTENT "${{HAYLEN_APP_CONTENT}}")' in values
        assert "target_compile_definitions(main PRIVATE [[GARDEN=1]])" in values

        manifest = json.loads((app / AppManifest.FILE).read_text(encoding="utf-8"))
        manifest["cpp"]["lua"] = True
        (app / AppManifest.FILE).write_text(json.dumps(manifest), encoding="utf-8")
        values = (self.prepare(fixture, app, "linux") / "app.cmake").read_text(encoding="utf-8")
        assert f'haylen_add_app(main CPP WITH_LUA SOURCES [[{(app / "src" / "App.cpp").as_posix()}]] CONTENT "${{HAYLEN_APP_CONTENT}}")' in values

        (app / "src" / "AppBridge.mm").write_text("", encoding="utf-8")
        with pytest.raises(InvalidManifestError, match="which compile only on Apple platforms"):
            self.prepare(fixture, app, "linux")

    def test_the_app_of_a_language_runtime_compiles_its_lists_without_lua(self, fixture: DesktopFixture):
        app = fixture.app({"kind": "tiny", "plugins": {"tiny": {}}}, "tiny-app")
        (app / "source" / "tiny").mkdir(parents=True)
        (app / "source" / "tiny" / "main.tiny").write_text("log Hello\n", encoding="utf-8")
        runtime = {"type": "languageRuntime", "platforms": ["linux"], "kind": "tiny", "folder": "source/tiny", "extensions": [".tiny"], "entry": "source/tiny/main.tiny", "modes": ["interpreted"]}
        fixture.plugin(app, "tiny", ["linux"], [runtime])

        project = self.prepare(fixture, app, "linux")
        values = (project / "app.cmake").read_text(encoding="utf-8")
        lists = '"${CMAKE_CURRENT_LIST_DIR}/HaylenAppPlugins.cpp" "${CMAKE_CURRENT_LIST_DIR}/HaylenAppNativeLibraries.cpp"'
        assert f'haylen_add_app(main CPP SOURCES {lists} CONTENT "${{HAYLEN_APP_CONTENT}}")' in values
        assert "target_sources(main" not in values
        plugins = (project / "HaylenAppPlugins.cpp").read_text(encoding="utf-8")
        assert "haylen::core::Application::create()" in plugins and "AppModules" not in plugins

    def test_the_manifest_of_a_windows_executable_selects_what_the_engine_needs(self, tmp_path: Path):
        manifest = (Repository.ENGINE / "platform" / "windows" / "haylen.manifest").read_bytes()
        app = DesktopApp("Sky Garden", "com.haylen.app.skygarden", "1.0", 1, AppCategory.GAME, "", "", "", "", "sky-garden", False, "asInvoker", "sky-garden")
        installed = tmp_path / "installed"
        native = tmp_path / "native"
        (installed / "app").mkdir(parents=True)
        (installed / "app" / "haylen.json").write_text("{}", encoding="utf-8")
        native.mkdir()
        (native / "glue.dll").write_bytes(b"glue")
        (installed / "glue.dll").write_bytes(b"glue")
        (installed / "sky-garden.exe").write_bytes(PeBinaries.build(resources={PeFile.MANIFEST: manifest}))
        layout = DesktopLayout.of("windows", app, installed)
        checks = DesktopVerifier.checks("windows", app, layout, Configuration.DEBUG, native, tmp_path / "files")
        assert [check.outcome for check in checks] == [VerificationCheck.Outcome.PASSED]

        legacy = b"<assembly><application><windowsSettings><activeCodePage>Legacy</activeCodePage></windowsSettings></application></assembly>"
        (installed / "sky-garden.exe").write_bytes(PeBinaries.build(resources={PeFile.MANIFEST: legacy}))
        (installed / "glue.dll").unlink()
        details = [check.detail for check in DesktopVerifier.checks("windows", app, layout, Configuration.DEBUG, native, tmp_path / "files")]
        assert details == [
            'The built app lacks the native library "glue.dll" in ".", where "native.load" finds it.',
            'The application manifest of the executable lacks the Common Controls of version 6, which give the task dialogs and the controls that native libraries show the current look of Windows. Keep the manifest of the engine that "haylen_add_app" adds.',
            'The application manifest of the executable lacks UTF-8 as the code page of the process, which the text of Haylen needs. Keep the manifest of the engine that "haylen_add_app" adds.',
        ]

    def test_a_windows_release_names_each_dll_that_neither_the_app_nor_windows_holds(self, tmp_path: Path):
        installed, system = tmp_path / "installed", tmp_path / "Windows" / "System32"
        (installed / "tools").mkdir(parents=True)
        system.mkdir(parents=True)
        (installed / "island.exe").write_bytes(PeBinaries.build(imports=["KERNEL32.dll", "WININET.dll", "api-ms-win-crt-heap-l1-1-0.dll", "MSVCP140.dll", "maps.dll"]))
        (installed / "maps.dll").write_bytes(PeBinaries.build(imports=["MSVCP140.dll", "tiles.dll"]))
        (installed / "tools" / "crash.exe").write_bytes(PeBinaries.build(imports=["MSVCP140.dll"], wide=False))
        (system / "kernel32.dll").write_bytes(PeBinaries.build(resources={PeFile.VERSION: WindowsLibraries.PRODUCT}))
        # A part of Windows that names another product, with the mark of the builds of Windows.
        (system / "wininet.dll").write_bytes(PeBinaries.build(resources={PeFile.VERSION: "Internet Explorer 11.00.26100.1 (WinBuild.160101.0800)".encode("utf-16-le")}))
        # The runtime that another installer wrote into the folder of Windows on the machine that builds.
        (system / "msvcp140.dll").write_bytes(PeBinaries.build(resources={PeFile.VERSION: "Microsoft® Visual Studio®".encode("utf-16-le")}))
        windows = WindowsLibraries.of({"SystemRoot": str(system.parent)})

        assert windows.missing(installed) == {"MSVCP140.dll": ["island.exe", "maps.dll", "tools/crash.exe"], "tiles.dll": ["maps.dll"]}
        check = DesktopVerifier.libraries(installed, windows, Configuration.RELEASE)
        assert check.outcome is VerificationCheck.Outcome.FAILED
        assert '"MSVCP140.dll" for "island.exe" and "maps.dll" and "tools/crash.exe", "tiles.dll" for "maps.dll"' in check.detail
        assert DesktopVerifier.libraries(installed, windows, Configuration.DEBUG).outcome is VerificationCheck.Outcome.WARNING

        for place in ("msvcp140.dll", "tiles.dll", "tools/msvcp140.dll"):
            (installed / place).write_bytes(PeBinaries.build(imports=["KERNEL32.dll"]))
        assert DesktopVerifier.libraries(installed, windows, Configuration.RELEASE).outcome is VerificationCheck.Outcome.PASSED

    def test_a_linux_app_needs_its_desktop_entry_named_after_the_identifier(self, tmp_path: Path):
        app = DesktopApp("Sky Garden", "com.haylen.app.skygarden", "1.0", 1, AppCategory.GAME, "", "", "", "", "sky-garden", False, "asInvoker", "sky-garden")
        installed = tmp_path / "installed"
        (installed / "lib" / "sky-garden" / "app").mkdir(parents=True)
        (installed / "lib" / "sky-garden" / "app" / "haylen.json").write_text("{}", encoding="utf-8")
        (installed / "lib" / "sky-garden" / "sky-garden").write_bytes(b"code")
        (installed / "bin").mkdir()
        (installed / "bin" / "sky-garden").symlink_to(Path("..", "lib", "sky-garden", "sky-garden"))
        layout = DesktopLayout.of("linux", app, installed)
        details = [check.detail for check in DesktopVerifier.checks("linux", app, layout, Configuration.DEBUG, tmp_path / "native", tmp_path / "files")]
        assert details == ['The built app lacks the desktop entry "share/applications/com.haylen.app.skygarden.desktop", by which Linux desktops find the name and the icon of the window of the app.']

        (installed / "share" / "applications").mkdir(parents=True)
        (installed / "share" / "applications" / "com.haylen.app.skygarden.desktop").write_text("[Desktop Entry]\n", encoding="utf-8")
        assert [check.outcome for check in DesktopVerifier.checks("linux", app, layout, Configuration.DEBUG, tmp_path / "native", tmp_path / "files")] == [VerificationCheck.Outcome.PASSED]

    def test_the_project_of_a_windows_app_names_the_engine_runtime_and_the_sdk(self, fixture: DesktopFixture):
        product = fixture.resolve(fixture.app({}, "garden"), "windows")
        project = DesktopBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project
        values = (project / "app.cmake").read_text(encoding="utf-8")
        windows = fixture.sdks[0].folder / f"windows-{product.primary.target.architecture}" / "lib" / "cmake" / "haylen"
        assert f"set(haylen_DIR [[{windows.as_posix()}]])" in values
        assert (project / "resources" / "HaylenApp.h").is_file()
