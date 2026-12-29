import functools
import json
import os
import re
import shutil
import sys
from collections.abc import Callable, Iterator
from pathlib import Path

import pytest

from haylen.cmake.shader_stages import ShaderStages
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.shader_error import ShaderError
from haylen.core.host import Host
from haylen.core.process import Process
from haylen.core.repository import Repository
from haylen.model.package_layout import PackageLayout
from haylen.model.product_folders import ProductFolders
from haylen.model.sdk_manifest import SdkManifest
from haylen.model.selected_sdk import SelectedSdk
from haylen.model.shader_features import ShaderFeatures
from haylen.shaders.app_shaders import AppShaders
from haylen.toolchains.shader_compiler import ShaderCompiler
from tests.support.sdk_licenses import SdkLicenses
from tests.support.tooling_fixture import ToolingFixture


class AppShadersTest:
    """The shaders of an app compile with the shader compiler and, for the target of a port, through the shader tool that the SDK of the port carries, which here is the one of the test port."""

    # The features of 3D of an app without the key, which keeps every variant.
    EVERY_FEATURE = ShaderFeatures(draws3d=True, left_out=())
    # A compiler of the tests that writes the arguments it took as its package, so the tests read what the tooling asked for.
    COMPILER = "import json, sys\noutput = sys.argv[sys.argv.index('--output') + 1]\nopen(output, 'w', encoding='utf-8').write(json.dumps(sys.argv[1:]))\n"

    @staticmethod
    def app(fixture: ToolingFixture, monkeypatch: pytest.MonkeyPatch) -> Path:
        compiler = fixture.folder / "haylen-shaderc"
        compiler.write_text(f"#!{sys.executable}\n{AppShadersTest.COMPILER}", encoding="utf-8")
        compiler.chmod(0o755)
        monkeypatch.setattr(ShaderCompiler, "path", staticmethod(lambda context: compiler))
        monkeypatch.setattr(Repository, "APPS", fixture.folder / "apps")
        app = fixture.app({})
        (app / "content" / "shaders").mkdir(parents=True)
        (app / "content" / "shaders" / "glow.glsl").write_text("@program glow haylen_vs glow_fs\n", encoding="utf-8")
        return app

    @staticmethod
    def port_sdk(fixture: ToolingFixture) -> SelectedSdk:
        folder = fixture.folder / "port-sdk"
        (folder / "bin").mkdir(parents=True)
        shutil.copy2(Repository.ENGINE / "tests" / "data" / "port" / "port-shaders.cmake", folder / "bin" / "port-shaders.cmake")
        slice_entry = {
            "system": "test-port",
            "environment": "host",
            "architectures": [Host.architecture()],
            "abi": f"test-port-{Host.architecture()}",
            "toolchain": "test-port-cc",
            "runtime": "host-c++",
            "minimumSystemVersion": "1.0",
            "graphicsApis": ["port"],
            "shaderLanguages": ["port"],
            "xrRuntimes": ["inline", "simulator"],
            "capabilities": [],
            "linkage": "static",
            "libraries": {"haylen": "lib/libhaylen.a", "haylen-runtime": "lib/libhaylen-runtime.a", "haylen-lua": "lib/libhaylen-lua.a", "haylen-player": "lib/haylen-player.o"},
            "licenses": SdkLicenses.write(folder),
        }
        tool = {"name": "port-shaders.cmake", "system": Host.system(), "architecture": Host.architecture(), "path": "bin/port-shaders.cmake"}
        document = {
            "format": 1,
            "port": "test-port",
            "portVersion": "1.0.0",
            "engineVersion": Repository.engine_version(),
            "revision": ToolingFixture.REVISION,
            "configuration": "Debug",
            "slices": [slice_entry],
            "hostTools": [tool],
        }
        (folder / SdkManifest.FILE).write_text(json.dumps(document), encoding="utf-8")
        (folder / AppShaders.PORT_FILE).parent.mkdir(parents=True)
        (folder / AppShaders.PORT_FILE).write_text(json.dumps({"shaderLanguages": ["spirv"]}), encoding="utf-8")
        manifest = SdkManifest.load(folder)
        return SelectedSdk(manifest, manifest.slices[0])

    @staticmethod
    def arguments(app: Path) -> list[str]:
        return json.loads(AppShadersTest.compiled(app, "glow").read_text(encoding="utf-8"))

    @staticmethod
    def compiled(app: Path, name: str) -> Path:
        """The package of a shader of the app in the import cache of the app."""
        return ProductFolders.imported(app) / "content" / "shaders" / f"{name}.shader"

    @pytest.mark.skipif(sys.platform == "win32", reason="The compiler of the test is a script with a shebang.")
    def test_the_shader_tool_of_a_port_runs_through_the_compiler_on_the_language_of_the_port(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        app = AppShadersTest.app(fixture, monkeypatch)
        AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE).update(PackageLayout.of(app, {}, True))
        assert "--port-from" not in AppShadersTest.arguments(app)

        port = AppShadersTest.port_sdk(fixture)
        assert AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE, port).update(PackageLayout.of(app, {}, True)) == [app / "content" / "shaders" / "glow.glsl"]
        arguments = AppShadersTest.arguments(app)
        assert arguments[arguments.index("--port-from") + 1] == "spirv"
        command = [arguments[index + 1] for index, part in enumerate(arguments) if part == "--port-command"]
        assert command == ["cmake", "-P", str(port.manifest.folder / "bin" / "port-shaders.cmake")]

    @staticmethod
    def rglob_with_gone(folder: Path, listed: Callable, shaders: Path, gone: Path, pattern: str) -> Iterator[Path]:
        """Lists a folder as the system does, and lists a source of the shaders that goes away right after."""
        yield from listed(folder, pattern)
        if folder == shaders:
            yield gone

    @staticmethod
    def compiler(*arguments: object, **options: object) -> None:
        raise AssertionError("The compiler ran for a source that went away.")

    def test_a_source_that_goes_away_while_the_folder_is_read_is_skipped_and_never_compiles(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        app = fixture.app({})
        shaders = app / "content" / "shaders"
        shaders.mkdir(parents=True)
        (shaders / "glow.glsl").write_text("@program glow haylen_vs glow_fs\n", encoding="utf-8")
        gone = shaders / "gone.glsl"
        listed = Path.rglob
        monkeypatch.setattr(Path, "rglob", functools.partialmethod(AppShadersTest.rglob_with_gone, listed, shaders, gone))
        monkeypatch.setattr(fixture.context.process, "attempt", AppShadersTest.compiler)

        assert AppShaders.sources(PackageLayout.of(app, {}, True)) == [shaders / "glow.glsl"]
        digest = AppShaders.source_digest(AppShaders.source_files(PackageLayout.of(app, {}, True)))
        AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE).compile(gone, gone.with_suffix(".shader"), None, "", "content/shaders/gone.glsl")
        assert not gone.with_suffix(".shader").exists()
        monkeypatch.undo()
        assert AppShaders.source_digest(AppShaders.source_files(PackageLayout.of(app, {}, True))) == digest, "A source that goes away adds nothing to the digest of the sources."

    @staticmethod
    def compile_passing(shaders: AppShaders, source: Path, output: Path, port_tool: Path | None, owner: str, path: str) -> None:
        """Compiles a source that the developer changes for a moment while the compiler reads it and then saves as it was before."""
        before = source.read_text(encoding="utf-8")
        source.write_text("passing", encoding="utf-8")
        output.write_text(source.read_text(encoding="utf-8"), encoding="utf-8")
        source.write_text(before, encoding="utf-8")

    @pytest.mark.skipif(sys.platform == "win32", reason="The compiler of the test is a script with a shebang.")
    def test_a_source_that_changes_while_it_compiles_compiles_again(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        app = AppShadersTest.app(fixture, monkeypatch)
        package = PackageLayout.of(app, {}, True)
        shaders = AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE)
        with monkeypatch.context() as patched:
            patched.setattr(AppShaders, "compile", AppShadersTest.compile_passing)
            shaders.update(package)
        assert AppShadersTest.compiled(app, "glow").read_text(encoding="utf-8") == "passing"
        assert shaders.update(package) == [app / "content" / "shaders" / "glow.glsl"]
        assert shaders.update(package) == []

    def test_the_stamp_of_the_shaders_follows_the_manifest_whose_features_they_take(self, tmp_path):
        app = ToolingFixture(tmp_path).app({})
        package = PackageLayout.of(app, {}, True)
        stamp = AppShaders.source_stamp(package)
        (app / PackageLayout.MANIFEST).write_text(json.dumps({"graphics3d": {"features": []}}), encoding="utf-8")
        assert AppShaders.source_stamp(package) != stamp

    @staticmethod
    def library(fixture: ToolingFixture, monkeypatch: pytest.MonkeyPatch) -> Path:
        """A shader library of the test, which the tests edit as a change of the engine edits the library of the engine."""
        library = fixture.folder / "library"
        (library / "haylen").mkdir(parents=True)
        (library / "haylen" / "material.glsl").write_text("// The material library of the test.\n", encoding="utf-8")
        monkeypatch.setattr(AppShaders, "LIBRARY", library)
        return library

    @staticmethod
    def pin(fixture: ToolingFixture, monkeypatch: pytest.MonkeyPatch) -> Path:
        """A pin of the compiler of the test, which the tests move to another release."""
        pin = fixture.folder / "haylen-shader-compiler.json"
        pin.write_text(json.dumps({"version": "1.0.0", "commit": "a" * 40}), encoding="utf-8")
        monkeypatch.setattr(ShaderCompiler, "PIN", pin)
        return pin

    @staticmethod
    def times_ahead(folder: Path) -> None:
        """Dates every file of a folder an hour ahead, as a checkout that wrote them last does."""
        for path in folder.rglob("*"):
            if path.is_file():
                ahead = path.stat().st_mtime + 3600
                os.utime(path, (ahead, ahead))

    @pytest.mark.skipif(sys.platform == "win32", reason="The compiler of the test is a script with a shebang.")
    def test_a_package_compiles_again_when_an_input_changes_whatever_the_dates_of_the_files(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        app = AppShadersTest.app(fixture, monkeypatch)
        library = AppShadersTest.library(fixture, monkeypatch)
        pin = AppShadersTest.pin(fixture, monkeypatch)
        shaders = app / "content" / "shaders"
        glow = [shaders / "glow.glsl"]
        assert AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE).update(PackageLayout.of(app, {}, True)) == glow

        changes = {
            "the source": lambda: (shaders / "glow.glsl").write_text("@program glow haylen_vs bright_fs\n", encoding="utf-8"),
            "a file of the app that it includes": lambda: (shaders / "common.glsl").write_text("// Shared.\n", encoding="utf-8"),
            "the shader library": lambda: (library / "haylen" / "material.glsl").write_text("// Another library.\n", encoding="utf-8"),
            "the compiler": lambda: pin.write_text(json.dumps({"version": "1.0.0", "commit": "b" * 40}), encoding="utf-8"),
            "the package itself": lambda: AppShadersTest.compiled(app, "glow").write_text("A package that a person replaced.", encoding="utf-8"),
        }
        for change, apply in changes.items():
            apply()
            AppShadersTest.times_ahead(shaders)
            assert AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE).update(PackageLayout.of(app, {}, True)) == glow, f"A change of {change} compiles the package again."

        AppShadersTest.times_ahead(library)
        assert AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE).update(PackageLayout.of(app, {}, True)) == [], (
            "A package whose inputs did not change stays as it is, whatever the dates of its files."
        )
        assert AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE, AppShadersTest.port_sdk(fixture)).update(PackageLayout.of(app, {}, True)) == glow, (
            "The shader tool of a port compiles the package again."
        )

    @pytest.mark.skipif(sys.platform == "win32", reason="The compiler of the test is a script with a shebang.")
    def test_a_package_whose_inputs_did_not_change_never_compiles_again(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        app = AppShadersTest.app(fixture, monkeypatch)
        AppShadersTest.library(fixture, monkeypatch)
        AppShadersTest.pin(fixture, monkeypatch)
        shaders = app / "content" / "shaders"
        assert AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE).update(PackageLayout.of(app, {}, True)) == [shaders / "glow.glsl"]

        (shaders / "glow.glsl").touch()
        package = AppShadersTest.compiled(app, "glow").stat().st_mtime - 3600
        os.utime(AppShadersTest.compiled(app, "glow"), (package, package))
        assert AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE).update(PackageLayout.of(app, {}, True)) == []

    @staticmethod
    def compiler_path(context: object) -> Path:
        return Path("haylen-shaderc")

    @staticmethod
    def record_command(recorded: list, command: list, **options: object) -> Process.Answer:
        """Keeps the command of the compiler, and writes no package."""
        recorded.extend(str(part) for part in command)
        return Process.Answer(0, b"", b"")

    def test_a_material_a_tone_mapping_a_post_material_a_surface_a_sky_and_a_raw_shader_compile_the_variants_that_their_library_declares(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        app = fixture.app({})
        shaders = app / "content" / "shaders"
        shaders.mkdir(parents=True)
        (shaders / "soft.glsl").write_text("@program soft haylen_output3d_vs soft_fs\n", encoding="utf-8")
        (shaders / "glow.glsl").write_text("@program glow haylen_vs glow_fs\n", encoding="utf-8")
        (shaders / "lines.glsl").write_text("@include haylen/3d/post3d.glsl\n@program lines haylen_post3d_vs lines_fs\n", encoding="utf-8")
        (shaders / "other.glsl").write_text("@program other screen_vs other_fs\n", encoding="utf-8")
        (shaders / "lava.glsl").write_text("@include haylen/3d/surface3d.glsl\n@block surface_fragment\n@end\n", encoding="utf-8")
        (shaders / "mist.glsl").write_text("@include haylen/3d/fog3d.glsl\n@block surface_fragment\n@end\n", encoding="utf-8")
        (shaders / "aurora.glsl").write_text("@include haylen/3d/sky3d.glsl\n@block sky_fragment\n@end\n", encoding="utf-8")
        (shaders / "dusk.glsl").write_text("@include haylen/3d/sky3d.glsl\n@program dusk haylen_vs dusk_fs\n", encoding="utf-8")
        (shaders / "twice.glsl").write_text("@include haylen/3d/surface3d.glsl\n@program twice haylen_vs twice_fs\n", encoding="utf-8")
        (shaders / "stars.glsl").write_text("@include haylen/3d/raw3d.glsl\n@program raw3d stars_vs stars_fs\n", encoding="utf-8")
        (shaders / "misnamed.glsl").write_text("@include haylen/3d/raw3d.glsl\n@program sky sky_vs sky_fs\n", encoding="utf-8")
        recorded: list[str] = []
        monkeypatch.setattr(fixture.context.process, "attempt", functools.partial(AppShadersTest.record_command, recorded))
        monkeypatch.setattr(ShaderCompiler, "path", staticmethod(AppShadersTest.compiler_path))

        assert AppShaders.sources(PackageLayout.of(app, {}, True)) == [
            shaders / name for name in ("aurora.glsl", "dusk.glsl", "glow.glsl", "lava.glsl", "lines.glsl", "misnamed.glsl", "mist.glsl", "other.glsl", "soft.glsl", "stars.glsl", "twice.glsl")
        ]
        for name in ("soft", "glow", "lines", "lava", "mist", "aurora", "stars"):
            recorded.clear()
            AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE).compile(shaders / f"{name}.glsl", shaders / f"{name}.shader", None, "", "content/shaders/test.glsl")
            assert recorded[recorded.index("--include") + 1] == str(AppShaders.LIBRARY)
            assert recorded[recorded.index("--cache") : recorded.index("--cache") + 4] == ShaderStages.app_arguments(fixture.context)
            assert "--variant" not in recorded
        with pytest.raises(BuildError, match=re.escape('"haylen_post3d_vs" from "haylen/3d/post3d.glsl"')):
            AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE).compile(shaders / "other.glsl", shaders / "other.shader", None, "", "content/shaders/test.glsl")
        with pytest.raises(BuildError, match=re.escape('"haylen/3d/surface3d.glsl" declares the program of every surface shader')):
            AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE).compile(shaders / "twice.glsl", shaders / "twice.shader", None, "", "content/shaders/test.glsl")
        with pytest.raises(BuildError, match=re.escape('"haylen/3d/sky3d.glsl" declares the program of every sky shader')):
            AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE).compile(shaders / "dusk.glsl", shaders / "dusk.shader", None, "", "content/shaders/test.glsl")
        with pytest.raises(BuildError, match=re.escape('must declare exactly one "@program", named "raw3d"')):
            AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE).compile(shaders / "misnamed.glsl", shaders / "misnamed.shader", None, "", "content/shaders/test.glsl")

    @pytest.mark.skipif(sys.platform == "win32", reason="The compiler of the test is a script with a shebang.")
    def test_a_simulation_in_textures_and_the_programs_of_a_compute_shader_compile_beside_no_program_of_another_vertex_stage(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        app = fixture.app({})
        shaders = app / "content" / "shaders"
        shaders.mkdir(parents=True)
        (shaders / "ripples.glsl").write_text("@include haylen/screen.glsl\n@program velocity screen_vs velocity_fs\n@program height screen_vs height_fs\n", encoding="utf-8")
        (shaders / "sorting.glsl").write_text("@program scatter scatter_cs\n@program paint paint_cs\n", encoding="utf-8")
        (shaders / "mixed.glsl").write_text("@program scatter scatter_cs\n@program points points_vs points_fs\n", encoding="utf-8")
        recorded: list[str] = []
        monkeypatch.setattr(fixture.context.process, "attempt", functools.partial(AppShadersTest.record_command, recorded))
        monkeypatch.setattr(ShaderCompiler, "path", staticmethod(AppShadersTest.compiler_path))

        for name in ("ripples", "sorting"):
            AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE).compile(shaders / f"{name}.glsl", shaders / f"{name}.shader", None, "", "content/shaders/test.glsl")
            assert str((shaders / f"{name}.glsl").resolve()) in recorded
        with pytest.raises(BuildError, match=re.escape('"screen_vs" for a simulation in textures, or declare programs of one compute stage each')):
            AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE).compile(shaders / "mixed.glsl", shaders / "mixed.shader", None, "", "content/shaders/test.glsl")

    @pytest.mark.skipif(sys.platform == "win32", reason="The compiler of the test is a script with a shebang.")
    def test_the_shaders_of_3d_leave_out_the_variants_of_the_features_of_3d_that_the_app_lacks(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        app = AppShadersTest.app(fixture, monkeypatch)
        shaders = app / "content" / "shaders"
        (shaders / "lava.glsl").write_text("@include haylen/3d/surface3d.glsl\n", encoding="utf-8")
        (shaders / "stars.glsl").write_text("@include haylen/3d/raw3d.glsl\n@program raw3d stars_vs stars_fs\n", encoding="utf-8")
        shadows = ShaderFeatures(draws3d=True, left_out=("skin", "morph"))
        assert AppShaders(fixture.context, shadows).update(PackageLayout.of(app, {}, True)) == [shaders / name for name in ("glow.glsl", "lava.glsl", "stars.glsl")]

        for name in ("lava", "stars"):
            arguments = json.loads(AppShadersTest.compiled(app, name).read_text(encoding="utf-8"))
            assert arguments[arguments.index("--without") :] == ["--without", "skin", "--without", "morph"], f"The shader of 3D {name} leaves out the features that the app lacks."
        assert "--without" not in AppShadersTest.arguments(app), "A material of 2D takes every variant of its library."

        skinned = ShaderFeatures(draws3d=True, left_out=("morph",))
        assert AppShaders(fixture.context, skinned).update(PackageLayout.of(app, {}, True)) == [shaders / "lava.glsl", shaders / "stars.glsl"], (
            "Other features of 3D compile only the shaders of 3D again."
        )

    @pytest.mark.skipif(sys.platform == "win32", reason="The compiler of the test is a script with a shebang.")
    def test_a_material_graph_compiles_alone_into_the_package_of_its_name_and_shares_it_with_no_shader(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        app = AppShadersTest.app(fixture, monkeypatch)
        graph = app / "content" / "shaders" / "lava.materialgraph"
        graph.write_text("{}", encoding="utf-8")
        package = PackageLayout.of(app, {}, True)
        shaders = AppShaders(fixture.context, ShaderFeatures(draws3d=True, left_out=("skin",)))

        assert shaders.update(package) == [graph.with_name("glow.glsl"), graph]
        arguments = json.loads(AppShadersTest.compiled(app, "lava").read_text(encoding="utf-8"))
        assert arguments[0] == str(graph.resolve())
        assert arguments[arguments.index("--without") + 1] == "skin"

        graph.write_text('{"nodes": {}}', encoding="utf-8")
        assert shaders.update(package) == [graph], "No other source includes a graph, so a saved graph compiles alone."

        graph.with_name("lava.glsl").write_text("@program lava haylen_vs lava_fs\n", encoding="utf-8")
        with pytest.raises(ShaderError, match=re.escape('writes the same package as "lava.glsl" beside it.')):
            shaders.update(package)

    @pytest.mark.skipif(sys.platform == "win32", reason="The compiler of the test is a script with a shebang.")
    def test_a_material_graph_compiles_only_what_its_own_features_and_those_of_the_app_keep(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        app = AppShadersTest.app(fixture, monkeypatch)
        graph = app / "content" / "shaders" / "lava.materialgraph"
        package = PackageLayout.of(app, {}, True)
        kept_by = {"caster": ("shadows",), "gbuffer": ("screenEffects", "transmission"), "morph": ("morphTargets",), "skin": ("skinning",)}
        names = ("morphTargets", "screenEffects", "shadows", "skinning", "transmission")
        shaders = AppShaders(fixture.context, ShaderFeatures(draws3d=True, left_out=("morph",), names=names, kept=("screenEffects", "shadows", "skinning", "transmission"), kept_by=kept_by))
        for features, without in ((["shadows", "transmission"], ["morph", "skin"]), ([], ["caster", "gbuffer", "morph", "skin"])):
            graph.write_text(json.dumps({"features": features}), encoding="utf-8")
            shaders.update(package)
            arguments = json.loads(AppShadersTest.compiled(app, "lava").read_text(encoding="utf-8"))
            assert [arguments[index + 1] for index, argument in enumerate(arguments) if argument == "--without"] == without

        for name, rule in (("morphTargets", '"graphics3d.features" of `haylen.json` leaves it out of the app.'), ("shadow", 'while a feature of 3D is one of "morphTargets", "screenEffects"')):
            graph.write_text(json.dumps({"features": [name]}), encoding="utf-8")
            with pytest.raises(ShaderError, match=re.escape(rule)) as raised:
                shaders.update(package)
            assert f'names "{name}" in its "features"' in str(raised.value)
            assert "lava.materialgraph" in str(raised.value)

    @pytest.mark.skipif(sys.platform == "win32", reason="The compiler of the test is a script with a shebang.")
    def test_an_app_that_draws_nothing_in_3d_compiles_and_carries_none_of_its_shaders_of_3d(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        app = AppShadersTest.app(fixture, monkeypatch)
        shaders = app / "content" / "shaders"
        (shaders / "lava.glsl").write_text("@include haylen/3d/surface3d.glsl\n", encoding="utf-8")
        assert AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE).update(PackageLayout.of(app, {}, True)) == [shaders / "glow.glsl", shaders / "lava.glsl"]

        assert AppShaders(fixture.context, ShaderFeatures(draws3d=False, left_out=())).update(PackageLayout.of(app, {}, True)) == []
        assert not AppShadersTest.compiled(app, "lava").exists(), "The package of a shader of 3D that an earlier build compiled leaves the import cache."
        assert AppShadersTest.compiled(app, "glow").is_file()
        assert not (shaders / "glow.shader").exists(), "The app folder keeps its sources alone."

    @pytest.mark.skipif(sys.platform == "win32", reason="The compiler of the test is a script with a shebang.")
    @pytest.mark.skipif(sys.platform == "win32", reason="The compiler of the test is a script with a shebang.")
    def test_a_shader_that_does_not_compile_names_its_package_path_and_the_line_of_its_first_problem(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        app = AppShadersTest.app(fixture, monkeypatch)
        compiler = fixture.folder / "haylen-shaderc"
        failing = "import sys\nprint('library.glsl:4:1: error: The block is missing.', file=sys.stderr)\nprint(sys.argv[1] + ':12:3: error: The name is unknown.', file=sys.stderr)\nsys.exit(1)\n"
        compiler.write_text(f"#!{sys.executable}\n{failing}", encoding="utf-8")
        package = PackageLayout.of(app, {}, True)

        with pytest.raises(ShaderError) as raised:
            AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE).update(package)
        assert (raised.value.path, raised.value.line, raised.value.problem) == ("content/shaders/glow.glsl", 12, "The name is unknown.")
        assert "library.glsl:4:1: error: The block is missing." in raised.value.details, "The terminal shows every line that the compiler names."
        assert not AppShadersTest.compiled(app, "glow").exists()

    @pytest.mark.skipif(sys.platform == "win32", reason="The compiler of the test is a script with a shebang.")
    def test_the_shaders_of_the_content_of_a_plugin_compile_into_the_import_cache_and_name_the_plugin_when_they_fail(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        app = AppShadersTest.app(fixture, monkeypatch)
        plugin = fixture.plugin(app, "ocean-kit", {})
        shaders = plugin / "content" / "shaders"
        shaders.mkdir(parents=True)
        (shaders / "foam.glsl").write_text("@program foam haylen_vs foam_fs\n", encoding="utf-8")
        package = PackageLayout.of(app, {"ocean-kit": plugin}, True)

        assert AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE).update(package) == [app / "content" / "shaders" / "glow.glsl", shaders / "foam.glsl"]
        assert "plugins/ocean-kit/content/shaders/foam.shader" in package.files(), "The package carries the compiled shader of the plugin."
        assert AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE).update(package) == [], "A shader of a plugin whose inputs did not change stays as it is."
        assert package.to_disk("plugins/ocean-kit/content/shaders/foam.shader") == ProductFolders.imported(app) / "plugins" / "ocean-kit" / "content" / "shaders" / "foam.shader"

        (shaders / "foam.glsl").rename(shaders / "wave.glsl")
        assert AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE).update(package) == [app / "content" / "shaders" / "glow.glsl", shaders / "wave.glsl"]
        assert "plugins/ocean-kit/content/shaders/foam.shader" not in package.files(), "The package of a source that went away leaves the import cache."
        (shaders / "wave.glsl").rename(shaders / "foam.glsl")

        (shaders / "foam.glsl").write_text("@program foam screen_vs foam_fs\n", encoding="utf-8")
        with pytest.raises(BuildError, match=re.escape('of the plugin "ocean-kit" must declare exactly one "@program"')):
            AppShaders(fixture.context, AppShadersTest.EVERY_FEATURE).update(package)
