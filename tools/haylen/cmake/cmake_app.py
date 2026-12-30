from collections.abc import Mapping

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.repository import Repository
from haylen.model.app_kind import AppKind
from haylen.model.app_manifest import AppManifest
from haylen.model.configuration import Configuration
from haylen.model.engine_part import EnginePart
from haylen.model.prebuilt_engine_part import PrebuiltEnginePart


class CMakeApp:
    """Writes the CMake text that builds the binary of an app with `haylen_add_app` in the projects that backends generate: the folder of the app, which the binary names as `app/`, the kind of the app, the C++ sources of a C++ app with its include folders and definitions and the Lua layer for one that runs Lua, the generated lists as the sources of the app of a language runtime, the content that the app ships, for a release its bootstrap, and the list of the engine parts of its plugins with their static libraries. Values reach CMake as bracket arguments, which keep every character as it is."""

    # Objective-C compiles only on Apple platforms, whose projects take it from the section `apple`.
    OBJECTIVE_C = frozenset({".m", ".mm"})

    @staticmethod
    def text(value: str) -> str:
        """Writes a value as a bracket argument of CMake."""
        level = 0
        while f"]{'=' * level}]" in value:
            level += 1
        return f"[{'=' * level}[{value}]{'=' * level}]"

    @staticmethod
    def msvc_runtime(engine_configuration: Configuration) -> str:
        """The C runtime of MSVC that every target of the project of an app compiles for, the app and the engine parts of its plugins alike: the one of the configuration of its engine SDK, whatever the configuration of the app, since a program holds one."""
        return "MultiThreadedDebugDLL" if engine_configuration is Configuration.DEBUG else "MultiThreadedDLL"

    @staticmethod
    def lines(
        app: AppManifest,
        target: str,
        content: str | None,
        bootstrap: str | None,
        lists: str,
        parts: Mapping[str, tuple[EnginePart, ...]],
        *,
        architecture: str | None = None,
        kind: PrebuiltEnginePart.Kind = PrebuiltEnginePart.Kind.STATIC,
        console: bool = False,
        server: bool = False,
    ) -> list[str]:
        """The call of `haylen_add_app` for a target, with `content`, which is none for a page that hands over its package, `bootstrap` and the generated `lists` of the engine parts and of the native libraries that the app links statically as CMake expressions, the console subsystem of Windows when `console` asks for it, the dedicated server of the desktops when `server` asks for it, the include folders and definitions of a C++ app, and the engine parts that the app links. The engine parts come by architecture: a tree that builds one architecture names one, and a tree that builds several, such as the external native build of Android, names the CMake expression of its architecture in `architecture`, which picks the prebuilt library of each one. Prebuilt parts link their library of `kind`."""
        app_lines = CMakeApp.app_lines(app, target, content, bootstrap, lists, console, server)
        primary = next(iter(parts.values()))
        # The lists of the app of a language runtime are its sources, since they define its application.
        listed = [] if app.runtime is not None else [f"target_sources({target} PRIVATE {lists})"]
        engine_lines = [*listed, *CMakeApp.engine_parts(primary, shared=False)]
        engine_lines += CMakeApp.prebuilt_parts(parts, architecture, kind)
        engine_lines += [f"target_link_libraries({target} PRIVATE {part.target})" for part in primary]
        return [*app_lines, *engine_lines]

    @staticmethod
    def engine_parts(parts: tuple[EnginePart, ...], *, shared: bool) -> list[str]:
        """Adds the CMake project of every engine part that builds from source, whose target `haylen-plugin-<id>` builds as a static library that the app links in, or as a shared library that the players load, in a block that keeps `BUILD_SHARED_LIBS` from the rest of the project."""
        built = [part for part in parts if part.cmake is not None]
        if not built:
            return []
        lines = ["block()", f"  set(BUILD_SHARED_LIBS {'ON' if shared else 'OFF'})"]
        lines += [f"  add_subdirectory({CMakeApp.text(part.cmake.as_posix())} {CMakeApp.text('haylen-plugins/' + part.id)})" for part in built if part.cmake is not None]
        return [*lines, "endblock()"]

    @staticmethod
    def prebuilt_parts(parts: Mapping[str, tuple[EnginePart, ...]], architecture: str | None, kind: PrebuiltEnginePart.Kind) -> list[str]:
        """Imports the library of `kind` of every prebuilt engine part as the target `haylen-plugin-<id>`, with the import library of a DLL, by the architecture of the tree when it builds several."""
        lines = []
        primary = next(iter(parts.values()))
        for index, part in enumerate(primary):
            if part.prebuilt is None:
                continue
            libraries = {selector: architecture_parts[index].library(kind) for selector, architecture_parts in parts.items()}
            lines.append(f"add_library({part.target} {'SHARED' if kind is PrebuiltEnginePart.Kind.SHARED else 'STATIC'} IMPORTED)")
            if len(parts) == 1:
                (library,) = libraries.values()
                location = CMakeApp.text(part.path(library.file).as_posix())
                implib = None if library.import_library is None else CMakeApp.text(part.path(library.import_library).as_posix())
            else:
                assert architecture is not None
                variable = f"HAYLEN_ENGINE_PART_{part.id}"
                for selector, library in libraries.items():
                    lines.append(f"set({variable}_{selector} {CMakeApp.text(part.path(library.file).as_posix())})")
                location = f'"${{{variable}_{architecture}}}"'
                implib = None
            properties = f"IMPORTED_LOCATION {location}" + ("" if implib is None else f" IMPORTED_IMPLIB {implib}")
            lines.append(f"set_target_properties({part.target} PROPERTIES {properties})")
        return lines

    @staticmethod
    def app_lines(app: AppManifest, target: str, content: str | None, bootstrap: str | None, lists: str, console: bool, server: bool) -> list[str]:
        """The call of `haylen_add_app` with the kind of the app: the Lua player for a Lua app, the sources of a C++ app, and for the app of a language runtime the generated `lists`, whose plugin list defines its application, so its binary links no Lua."""
        shipped = f" CONTENT {content}" if content is not None else ""
        shipped += f" BOOTSTRAP {bootstrap}" if bootstrap is not None else ""
        subsystem = " CONSOLE" if console else ""
        subsystem += " SERVER" if server else ""
        # The binary names the folder of the app as `app/`, which `haylen_add_app` maps.
        folder = f"set(HAYLEN_APP_SOURCE_DIR {CMakeApp.text(app.folder.as_posix())})"
        if app.runtime is not None:
            return [folder, f"haylen_add_app({target} CPP{subsystem} SOURCES {lists}{shipped})"]
        if app.kind is AppKind.LUA:
            return [folder, f"haylen_add_app({target} LUA{subsystem}{shipped})"]

        cpp = app.cpp
        files = cpp.files()
        objective = [file for file in files if file.suffix in CMakeApp.OBJECTIVE_C]
        if objective:
            names = ", ".join(f"`{Repository.shown(file)}`" for file in objective)
            raise InvalidManifestError(
                f'The "cpp" section of `{app.origin}` names the Objective-C files {names}, which compile only on Apple platforms. Move them into the Apple part of a plugin of the app, such as `plugins/app/apple/`.',
                origin=app.origin,
            )
        sources = " ".join(CMakeApp.text(file.as_posix()) for file in files)
        lua = " WITH_LUA" if cpp.lua else ""
        lines = [folder, f"haylen_add_app({target} CPP{lua}{subsystem} SOURCES {sources}{shipped})"]
        if cpp.include_directories:
            lines.append(f"target_include_directories({target} PRIVATE {' '.join(CMakeApp.text(path.as_posix()) for path in cpp.include_directories)})")
        if cpp.definitions:
            lines.append(f"target_compile_definitions({target} PRIVATE {' '.join(CMakeApp.text(definition) for definition in cpp.definitions)})")
        return lines
