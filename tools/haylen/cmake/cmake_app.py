from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.repository import Repository
from haylen.model.app_kind import AppKind
from haylen.model.app_manifest import AppManifest
from haylen.model.engine_part import EnginePart


class CMakeApp:
    """Writes the CMake text that builds the binary of an app with `haylen_add_app` in the projects that backends generate: the folder of the app, which the binary names as `app/`, the kind of the app, the C++ sources of a C++ app with its include folders and definitions and the Lua layer for one that runs Lua, the content that the app ships, for a release its bootstrap, and the list of the engine parts of its plugins with their static libraries. Values reach CMake as bracket arguments, which keep every character as it is."""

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
    def lines(app: AppManifest, target: str, content: str, bootstrap: str | None, plugins: str, parts: tuple[EnginePart, ...], *, console: bool = False) -> list[str]:
        """The call of `haylen_add_app` for a target, with `content`, `bootstrap` and the list `plugins` of the engine parts as CMake expressions, the console subsystem of Windows when `console` asks for it, the include folders and definitions of a C++ app, and the engine parts that link statically."""
        app_lines = CMakeApp.app_lines(app, target, content, bootstrap, console)
        engine_lines = [f"target_sources({target} PRIVATE {plugins})", *CMakeApp.engine_parts(parts, shared=False)]
        engine_lines += [f"target_link_libraries({target} PRIVATE {part.target})" for part in parts]
        return [*app_lines, *engine_lines]

    @staticmethod
    def engine_parts(parts: tuple[EnginePart, ...], *, shared: bool) -> list[str]:
        """Adds the CMake project of every engine part, whose target `haylen-plugin-<id>` builds as a static library that the app links in, or as a shared library that the players load, in a block that keeps `BUILD_SHARED_LIBS` from the rest of the project."""
        if not parts:
            return []
        lines = ["block()", f"  set(BUILD_SHARED_LIBS {'ON' if shared else 'OFF'})"]
        lines += [f"  add_subdirectory({CMakeApp.text(part.cmake.as_posix())} {CMakeApp.text('haylen-plugins/' + part.id)})" for part in parts]
        return [*lines, "endblock()"]

    @staticmethod
    def app_lines(app: AppManifest, target: str, content: str, bootstrap: str | None, console: bool) -> list[str]:
        release = f" BOOTSTRAP {bootstrap}" if bootstrap is not None else ""
        subsystem = " CONSOLE" if console else ""
        # The binary names the folder of the app as `app/`, which `haylen_add_app` maps.
        folder = f"set(HAYLEN_APP_SOURCE_DIR {CMakeApp.text(app.folder.as_posix())})"
        if app.kind is AppKind.LUA:
            return [folder, f"haylen_add_app({target} LUA{subsystem} CONTENT {content}{release})"]

        cpp = app.cpp
        files = cpp.files()
        objective = [file for file in files if file.suffix in CMakeApp.OBJECTIVE_C]
        if objective:
            names = ", ".join(f"`{Repository.shown(file)}`" for file in objective)
            raise InvalidManifestError(
                f'The "cpp" section of `{app.origin}` names the Objective-C files {names}, which compile only on Apple platforms. Name them in "platforms.apple.sources".', origin=app.origin
            )
        sources = " ".join(CMakeApp.text(file.as_posix()) for file in files)
        lua = " WITH_LUA" if cpp.lua else ""
        lines = [folder, f"haylen_add_app({target} CPP{lua}{subsystem} SOURCES {sources} CONTENT {content}{release})"]
        if cpp.include_directories:
            lines.append(f"target_include_directories({target} PRIVATE {' '.join(CMakeApp.text(path.as_posix()) for path in cpp.include_directories)})")
        if cpp.definitions:
            lines.append(f"target_compile_definitions({target} PRIVATE {' '.join(CMakeApp.text(definition) for definition in cpp.definitions)})")
        return lines
