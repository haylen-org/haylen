import contextlib
import hashlib
import json
import re
from collections.abc import Mapping
from pathlib import Path
from typing import ClassVar

from haylen.cmake.shader_stages import ShaderStages
from haylen.core.errors.shader_error import ShaderError
from haylen.core.file_stamps import FileStamps
from haylen.core.file_suffix import FileSuffix
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.staged_files import StagedFiles
from haylen.core.tooling_context import ToolingContext
from haylen.model.package_layout import PackageLayout
from haylen.model.product_folders import ProductFolders
from haylen.model.selected_sdk import SelectedSdk
from haylen.model.shader_features import ShaderFeatures
from haylen.toolchains.shader_compiler import ShaderCompiler


class AppShaders:
    """Compiles the shaders under `content/shaders` of an app and of every plugin of its package, wherever the plugin comes from, into `.shader` packages in the import cache of the app with every variant the engine draws with, which the shader library declares for a material of 2D with the vertex stage `haylen_vs`, a tone mapping of 3D with the vertex stage `haylen_output3d_vs`, a post material of 3D with the vertex stage `haylen_post3d_vs`, a surface of 3D that includes `haylen/3d/surface3d.glsl` or a library of particles, skies or fog on it, whose library declares its program, a sky of 3D that includes `haylen/3d/sky3d.glsl`, whose library declares its program too, a raw shader of 3D that includes `haylen/3d/raw3d.glsl` and declares the program `raw3d`, a simulation in textures that includes `haylen/screen.glsl` and whose programs take its vertex stage `screen_vs`, a compute shader, whose programs name one compute stage each, or a material graph of 3D, a `.materialgraph` file that the compiler turns into a shader on the library of its output, for every shader language of the engine, a surface, a sky, a raw shader or a graph without the variants of the features of 3D that the app leaves out and none at all for an app that draws nothing in 3D, whenever the inputs of a package, which are its source, every source of the app that it may include, the shader library, the features of 3D of the app, the compiler and the shader tool of a port, or the package itself differ from what the build folder of the app records for it. The compiler runs on the host, never on the target. When the SDK of the target is the SDK of a port with a shader tool, the host tool `port-shaders` of this machine, the compiler runs the tool on every stage of the language that the port reads and writes the code of the device of the port into the `port` target of the package."""

    LIBRARY = Repository.ENGINE / "shaders" / "include"
    # The vertex stages that name the kinds of sources, a material of 2D, a tone mapping of 3D and a post material of 3D, whose libraries declare the variants of the program of a source.
    KINDS: ClassVar[tuple[str, ...]] = ("haylen_vs", "haylen_output3d_vs", "haylen_post3d_vs")
    PROGRAM = re.compile(r"^[ \t]*@program[ \t]+(\w+)[ \t]+(\w+)[ \t]+(\w+)", re.MULTILINE)
    # The programs of the compute shaders, which name one stage alone.
    COMPUTE = re.compile(r"^[ \t]*@program[ \t]+\w+[ \t]+\w+[ \t]*$", re.MULTILINE)
    # The include of the simulations in textures, whose programs all pair the vertex stage of its library with a fragment stage of the source.
    SCREEN = re.compile(r"^\s*@include\s+haylen/screen\.glsl\s*$", re.MULTILINE)
    SCREEN_STAGE = "screen_vs"
    # The include of the surface contract of 3D, or of a library of particles, skies or fog on it, whose library declares the program of every surface shader.
    SURFACE = re.compile(r"^\s*@include\s+haylen/3d/(?:surface3d|particles3d|skydome3d|fog3d)\.glsl\s*$", re.MULTILINE)
    # The include of the sky shaders of 3D, whose library declares the program `sky3d` of every sky.
    SKY = re.compile(r"^\s*@include\s+haylen/3d/sky3d\.glsl\s*$", re.MULTILINE)
    # The include of the raw shaders of 3D, whose sources declare the program `raw3d`.
    RAW = re.compile(r"^\s*@include\s+haylen/3d/raw3d\.glsl\s*$", re.MULTILINE)
    RAW_PROGRAM = "raw3d"
    # The suffix of the material graphs, which declare no program, since the compiler writes the shader of their output.
    GRAPH = PackageLayout.GRAPH
    # The name of the shader tool among the host tools of the SDK of a port, whatever the suffix of its file, and the file of the SDK that names the shader languages of the port, the first of which the tool reads.
    PORT_TOOL = "port-shaders"
    PORT_FILE = Path("share") / "haylen" / "haylen-port.json"
    # The record of the packages that the command compiled, in the build folder of the app, with the digest of the inputs and of the package of each source.
    RECORD = "haylen-shaders.json"
    # The inputs that the record names for a package whose sources changed while it compiled, which no package has.
    UNKNOWN = ""
    # The bound of one compilation, which writes every variant of a source and runs the shader tool of a port on each stage.
    COMPILE_SECONDS = 600
    # A problem that the compiler reports, as `<file>:<line>:<column>: error: <problem>` or `<file>: error: <problem>` for a problem of no line.
    PROBLEM = re.compile(r"^(?P<file>.+?)(?::(?P<line>\d+):\d+)?: error: (?P<problem>.+)$", re.MULTILINE)

    def __init__(self, context: ToolingContext, features: ShaderFeatures, sdk: SelectedSdk | None = None) -> None:
        self.context = context
        self.features = features
        self.sdk = sdk

    @staticmethod
    def folders(package: PackageLayout) -> list[tuple[str, Path]]:
        """The folders of shader sources of a package, each with the prefix of the names of its sources in the record: none for the app and `@<id>/` for a plugin, as the asset paths name the content of a plugin."""
        return [(prefix, folder / "shaders") for prefix, folder in package.asset_folders]

    @staticmethod
    def sources(package: PackageLayout) -> list[Path]:
        """Lists the material graphs and the sources that declare a program or include the surface contract or the sky library of 3D, which compile, while the other sources are files they include."""
        sources = []
        for _, folder in AppShaders.folders(package):
            for path in AppShaders.files(folder):
                with contextlib.suppress(FileNotFoundError):
                    text = path.read_text(encoding="utf-8")
                    if FileSuffix.of(path) == AppShaders.GRAPH or re.search(r"^\s*@program\b", text, re.MULTILINE) or AppShaders.SURFACE.search(text) or AppShaders.SKY.search(text):
                        sources.append(path)
        return sources

    @staticmethod
    def is_3d(source: Path) -> bool:
        """Whether a source is a material graph, a surface, a sky or a raw shader of 3D, whose variants follow the features of 3D of the app."""
        if FileSuffix.of(source) == AppShaders.GRAPH:
            return True
        try:
            text = source.read_text(encoding="utf-8")
        except FileNotFoundError:
            return False
        return any(kind.search(text) is not None for kind in (AppShaders.SURFACE, AppShaders.SKY, AppShaders.RAW))

    @staticmethod
    def source_files(package: PackageLayout) -> dict[str, Path]:
        """Every source of the shaders of the app, of its plugins and of the shader library, which any source may include, by a name that tells them apart."""
        folders = [(f"app:{prefix}", folder) for prefix, folder in AppShaders.folders(package)]
        return {**{f"{name}{path.relative_to(folder).as_posix()}": path for name, folder in folders for path in AppShaders.files(folder)}, **AppShaders.library_files()}

    @staticmethod
    def library_files() -> dict[str, Path]:
        """Every source of the shader library, which is all that a material graph includes."""
        return {f"library:{path.relative_to(AppShaders.LIBRARY).as_posix()}": path for path in AppShaders.files(AppShaders.LIBRARY)}

    @staticmethod
    def files(folder: Path) -> list[Path]:
        """The sources of the shader language and the material graphs of a folder, in the order of their paths."""
        return sorted(path for path in folder.rglob("*") if FileSuffix.of(path) in (".glsl", AppShaders.GRAPH))

    @staticmethod
    def source_stamp(package: PackageLayout) -> str:
        """The stamp of every source of the shaders and of `haylen.json`, whose features of 3D decide the variants that the packages hold."""
        return FileStamps.digest({PackageLayout.MANIFEST: package.folder / PackageLayout.MANIFEST, **AppShaders.source_files(package)})

    @staticmethod
    def source_digest(files: Mapping[str, Path]) -> str:
        """Hashes the name and the content of sources of the shader language, which any source may include, so a digest changes exactly when one of them changes. No source includes a material graph, so a graph that changes compiles alone."""
        hashed = hashlib.sha256()
        for name, path in files.items():
            if FileSuffix.of(path) == AppShaders.GRAPH:
                continue
            with contextlib.suppress(FileNotFoundError):
                hashed.update(name.encode() + b"\0" + path.read_bytes() + b"\0")
        return hashed.hexdigest()

    @staticmethod
    def file_digest(path: Path) -> str | None:
        if not path.is_file():
            return None
        return hashlib.sha256(path.read_bytes()).hexdigest()

    def port_tool(self) -> Path | None:
        """The shader tool of the SDK of the target for this machine, or nothing when the SDK is no port SDK with one."""
        if self.sdk is None:
            return None
        for tool in self.sdk.manifest.host_tools:
            if Path(tool.name).stem == AppShaders.PORT_TOOL and tool.system == Host.system() and tool.architecture == Host.architecture():
                return self.sdk.manifest.path(tool.path)
        return None

    def inputs_digest(self, files: Mapping[str, Path], port_tool: Path | None) -> str:
        """Hashes every input that packages share: the sources that they may include, the compiler and the shader tool of a port with the language it reads."""
        hashed = hashlib.sha256()
        hashed.update(AppShaders.source_digest(files).encode())
        hashed.update(ShaderCompiler.identity(self.context))
        if port_tool is not None:
            hashed.update(json.dumps(self.port_arguments(port_tool)).encode())
            hashed.update(port_tool.read_bytes())
        return hashed.hexdigest()

    def update(self, package: PackageLayout) -> list[Path]:
        """Compiles the shaders of an app and of its plugins whose packages are out of date and returns the compiled sources. A package is current when the build folder of the app records the digest of its inputs as they are now and the package as it is now, so a package that a person replaced compiles again. Every package lies in the import cache of the app at the package path of its source, and the package of the app carries it from there."""
        folders = [(prefix, folder) for prefix, folder in AppShaders.folders(package) if folder.is_dir()]
        if not folders:
            return []
        record_file = ProductFolders.app_folder(package.folder) / AppShaders.RECORD
        record = AppShaders.read_record(record_file)
        port_tool = self.port_tool()
        saved = AppShaders.source_stamp(package)
        shared = self.inputs_digest(AppShaders.source_files(package), port_tool)
        kept = {}
        compiled = []
        fresh = []
        skipped = []
        for source in AppShaders.sources(package):
            prefix, shaders = next((prefix, folder) for prefix, folder in folders if source.is_relative_to(folder))
            output = AppShaders.output(package, source)
            name = prefix + source.relative_to(shaders).as_posix()
            is_3d = AppShaders.is_3d(source)
            if is_3d and not self.features.draws3d:
                output.unlink(missing_ok=True)
                skipped.append(source)
                continue
            # The package of a shader of 3D also follows the features of 3D that the app or its own graph leaves out.
            left_out = ",".join(self.left_out(source, AppShaders.owner(prefix), str(package.to_package(source))))
            graph = AppShaders.file_digest(source) if FileSuffix.of(source) == AppShaders.GRAPH else ""
            inputs = hashlib.sha256(f"{shared}:{name}:{left_out}:{graph}".encode()).hexdigest()
            entry = {"inputs": inputs, "package": AppShaders.file_digest(output)}
            if entry["package"] is None or record.get(name) != entry:
                self.write(package, source, port_tool, prefix)
                entry["package"] = AppShaders.file_digest(output)
                compiled.append(source)
                fresh.append(name)
            if entry["package"] is not None:
                kept[name] = entry
        # A source that was saved while the compiler read it may not be the one that the packages hold, so they compile again.
        if AppShaders.source_stamp(package) != saved:
            kept |= {name: {**kept[name], "inputs": AppShaders.UNKNOWN} for name in fresh if name in kept}
        if kept != record:
            StagedFiles.write(record_file, json.dumps(kept, indent=2, sort_keys=True) + "\n")
        AppShaders.remove_stale(package, {AppShaders.output(package, source) for source in AppShaders.sources(package)})
        if skipped:
            shown = ", ".join(f"`{Repository.shown(source)}`" for source in skipped)
            self.context.terminal.note(
                f'The app draws nothing in 3D, since "graphics3d.features" of `haylen.json` is empty, so its shaders of 3D {shown} do not compile and the app carries none of them.'
            )
        return compiled

    @staticmethod
    def output(package: PackageLayout, source: Path) -> Path:
        """The shader package of a source in the import cache of the app, at the package path of the source with the suffix `.shader`, such as `content/shaders/glow.shader` for `content/shaders/glow.glsl`."""
        return package.imported / Path(str(package.to_package(source))).with_suffix(".shader")

    @staticmethod
    def remove_stale(package: PackageLayout, outputs: set[Path]) -> None:
        """Deletes the shader packages of the import cache whose sources went away or no longer compile, so the package never carries a shader without its source."""
        for _, folder in AppShaders.folders(package):
            compiled = package.imported / str(package.to_package(folder))
            for path in compiled.rglob("*.shader") if compiled.is_dir() else []:
                if path not in outputs:
                    path.unlink()

    @staticmethod
    def read_record(record_file: Path) -> dict[str, dict[str, str | None]]:
        """The record of the packages of the app, empty when the app compiled none here yet or the record is damaged, so every package compiles again."""
        try:
            record = json.loads(record_file.read_text(encoding="utf-8"))
        except FileNotFoundError, json.JSONDecodeError:
            return {}
        return record

    @staticmethod
    def owner(prefix: str) -> str:
        """Names the plugin of a shader in a message, or nothing for a shader of the app."""
        return f' of the plugin "{prefix[1:-1]}"' if prefix else ""

    @staticmethod
    def problem(source: Path, path: str, output: str) -> tuple[int, str]:
        """The line of the first problem that the compiler reports in the source and that problem, or line 0 with the first problem it reports elsewhere, such as in a file that the source includes, which names that file and its line, or with no sentence of its own when it reports none."""
        problems = list(AppShaders.PROBLEM.finditer(output))
        for found in problems:
            if Path(found["file"]).resolve() == source.resolve():
                return int(found["line"] or 0), found["problem"].strip()
        if problems:
            found = problems[0]
            where = f"{Repository.shown(Path(found['file']))}:{found['line']}" if found["line"] else Repository.shown(Path(found["file"]))
            return 0, f'{found["problem"].strip()} It lies at "{where}".'
        return 0, f'The shader "{path}" does not compile.'

    def write(self, package: PackageLayout, source: Path, port_tool: Path | None, prefix: str) -> None:
        """Compiles a source aside and puts its package in place, or leaves the package as it is for a source that went away."""
        output = AppShaders.output(package, source)
        with StagedFiles.folder(package.imported) as folder:
            staged = folder / output.name
            self.compile(source, staged, port_tool, AppShaders.owner(prefix), str(package.to_package(source)))
            if staged.is_file():
                StagedFiles.place(staged, output)
                self.context.terminal.success(f"Compiled `{Repository.shown(source)}` into `{Repository.shown(output)}`.")

    @staticmethod
    def is_known(text: str) -> bool:
        """Whether a source is of a kind that the engine runs, by the libraries that it includes and the vertex stages of its programs."""
        if any(library.search(text) is not None for library in (AppShaders.SURFACE, AppShaders.SKY, AppShaders.RAW)):
            return True
        stages = [stage for _, stage, _ in AppShaders.PROGRAM.findall(text)]
        computes = AppShaders.COMPUTE.search(text) is not None
        if not stages:
            return computes
        if all(stage == AppShaders.SCREEN_STAGE for stage in stages):
            return AppShaders.SCREEN.search(text) is not None
        return len(stages) == 1 and stages[0] in AppShaders.KINDS and not computes

    @staticmethod
    def check_source(source: Path, text: str, owner: str, path: str) -> None:
        """Refuses a source that declares no program of a kind that the engine draws with, or another program than its library asks for, and a material graph beside a source of the same name, which would write the same package."""
        if FileSuffix.of(source) == AppShaders.GRAPH:
            if source.with_suffix(".glsl").is_file():
                rule = f'writes the same package as "{source.stem}.glsl" beside it. Give one of them another name.'
                raise ShaderError(f"The material graph `{Repository.shown(source)}`{owner} {rule}", path=path, line=0, problem=f"The material graph {rule}")
            return
        declared = AppShaders.PROGRAM.findall(text)
        if AppShaders.SURFACE.search(text) and declared:
            rule = 'declares a "@program", while "haylen/3d/surface3d.glsl" declares the program of every surface shader. Remove its "@program" line.'
            raise ShaderError(f"The surface shader `{Repository.shown(source)}`{owner} {rule}", path=path, line=0, problem=f"The surface shader {rule}")
        sky = AppShaders.SKY.search(text) is not None
        if sky and declared:
            rule = 'declares a "@program", while "haylen/3d/sky3d.glsl" declares the program of every sky shader. Remove its "@program" line.'
            raise ShaderError(f"The sky shader `{Repository.shown(source)}`{owner} {rule}", path=path, line=0, problem=f"The sky shader {rule}")
        raw = AppShaders.RAW.search(text) is not None
        if raw and (len(declared) != 1 or declared[0][0] != AppShaders.RAW_PROGRAM):
            rule = 'must declare exactly one "@program", named "raw3d", that pairs its vertex and fragment stages.'
            raise ShaderError(f"The raw shader `{Repository.shown(source)}`{owner} {rule}", path=path, line=0, problem=f"The raw shader {rule}")
        if not AppShaders.is_known(text):
            kinds = 'exactly one "@program" whose vertex shader is "haylen_vs" from "haylen/material.glsl", "haylen_output3d_vs" from "haylen/3d/output3d.glsl" or "haylen_post3d_vs" from "haylen/3d/post3d.glsl", include "haylen/3d/surface3d.glsl" for a surface of 3D or "haylen/3d/sky3d.glsl" for a sky of 3D, include "haylen/3d/raw3d.glsl" and declare the program "raw3d" for a raw shader of 3D, include "haylen/screen.glsl" and give every "@program" its vertex shader "screen_vs" for a simulation in textures, or declare programs of one compute stage each, such as "@program sort sort_cs", for a compute shader.'
            raise ShaderError(f"The shader `{Repository.shown(source)}`{owner} must declare {kinds}", path=path, line=0, problem=f"The shader must declare {kinds}")

    def compile(self, source: Path, output: Path, port_tool: Path | None, owner: str, path: str, library: str | None = None) -> None:
        """Compiles a source into a package, with the Metal libraries of the kind of device that `library` names to the compiler, or nothing for a source that went away."""
        try:
            text = source.read_text(encoding="utf-8")
        except FileNotFoundError:
            return
        AppShaders.check_source(source, text, owner, path)
        port = self.port_arguments(port_tool) if port_tool is not None else []
        # A graph, a surface, a sky or a raw shader leaves out the variants of the features of 3D that the app does not draw with, as the content tool keeps the shaders of 3D of the engine, and a graph also those of the features that its own list lacks.
        left_out = self.left_out(source, owner, path)
        without = [part for feature in left_out for part in ("--without", feature)]
        command = [
            str(ShaderCompiler.path(self.context)),
            str(source.resolve()),
            "--output",
            str(output.resolve()),
            "--include",
            str(AppShaders.LIBRARY),
            *ShaderStages.app_arguments(self.context),
            *port,
            *without,
            *(("--metal-library", library) if library is not None else ()),
        ]
        compiled = self.context.process.attempt(command, seconds=AppShaders.COMPILE_SECONDS)
        if compiled.code != 0:
            output_text = f"{compiled.text}{compiled.error_text}".strip()
            line, problem = AppShaders.problem(source, path, output_text)
            kind = "material graph" if FileSuffix.of(source) == AppShaders.GRAPH else "shader"
            message = f"The {kind} `{Repository.shown(source)}`{owner} does not compile, and the Haylen shader compiler names the lines below."
            raise ShaderError(message, path=path, line=line, problem=problem, details=output_text)

    def graph_digest(self) -> str:
        """Hashes everything besides the text of a material graph that decides its package, for a graph that the tooling makes from another asset, such as the material of a model."""
        inputs = self.inputs_digest(AppShaders.library_files(), self.port_tool())
        return hashlib.sha256(f"{inputs}:{','.join(self.features.left_out)}:{AppShaders.GRAPH}".encode()).hexdigest()

    def compile_graph(self, graph: Path, owner: str, path: str) -> None:
        """Writes the package of a material graph that the tooling made beside the graph, whose owner and package path name it in a failure. The graph stays, since an Apple product compiles the Metal libraries of its kind of device from it."""
        self.compile(graph, graph.with_suffix(".shader"), self.port_tool(), owner, path)

    def left_out(self, source: Path, owner: str, path: str) -> tuple[str, ...]:
        """The features of the shaders of 3D whose variants a source leaves out, none for a source of 2D. A material graph that names its `features` keeps only what they keep, and a name that is no feature of 3D, or that the features of the app leave out, stops the build. The compiler reports a graph that is no JSON and a list of anything but names."""
        if not AppShaders.is_3d(source):
            return ()
        named = AppShaders.graph_features(source)
        if named is None:
            return self.features.left_out
        for name in named:
            if name not in self.features.names:
                rule = f'names "{name}" in its "features", while a feature of 3D is one of {", ".join(f'"{known}"' for known in self.features.names)}.'
            elif name not in self.features.kept:
                rule = f'names "{name}" in its "features", while "graphics3d.features" of `haylen.json` leaves it out of the app. Add "{name}" to "graphics3d.features", or take it out of the graph.'
            else:
                continue
            raise ShaderError(f"The material graph `{Repository.shown(source)}`{owner} {rule}", path=path, line=0, problem=f"The material graph {rule}")
        return self.features.left_out_by(named)

    @staticmethod
    def graph_features(source: Path) -> list[str] | None:
        """The names in the `features` of a material graph, or nothing for a graph without a list of names and for any other source."""
        if FileSuffix.of(source) != AppShaders.GRAPH:
            return None
        try:
            document = json.loads(source.read_text(encoding="utf-8"))
        except FileNotFoundError, json.JSONDecodeError:
            return None
        named = document.get("features") if isinstance(document, dict) else None
        return named if isinstance(named, list) and all(isinstance(name, str) for name in named) else None

    def port_arguments(self, tool: Path) -> list[str]:
        """The arguments that run the shader tool of a port through the compiler, on the code of the first shader language of the port, as the build of the engine runs it: a CMake script through `cmake -P`, and any other tool as it is."""
        assert self.sdk is not None
        description = json.loads(self.sdk.manifest.path(AppShaders.PORT_FILE.as_posix()).read_text(encoding="utf-8"))
        command = ["cmake", "-P", str(tool)] if tool.suffix == ".cmake" else [str(tool)]
        return ["--port-from", str(description["shaderLanguages"][0]), *(part for argument in command for part in ("--port-command", argument))]
