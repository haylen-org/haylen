import shlex
from pathlib import Path


class Repository:
    """The folders of the Haylen checkout that the tooling runs from: the engine, the templates, the build folder and the tools that the tooling downloads."""

    ROOT = Path(__file__).resolve().parents[3]
    ENGINE = ROOT / "engine"
    # The Gradle project of the Android libraries of the engine.
    ANDROID_LIBRARIES = ENGINE / "platform" / "android"
    TEMPLATES = ROOT / "templates"
    BUILD = ROOT / "build"
    TOOLS = ROOT / ".tools"
    LOGS = BUILD / "logs"
    APPS = BUILD / "apps"
    SDKS = BUILD / "sdk"
    ENGINE_BUILDS = BUILD / "engine"
    PLUGIN_CHECKOUTS = BUILD / "plugin-repositories"
    PLUGIN_ARCHIVES = BUILD / "plugin-archives"

    @staticmethod
    def engine_version() -> str:
        return (Repository.ENGINE / "VERSION").read_text(encoding="utf-8").strip()

    @staticmethod
    def typed(path: Path) -> str:
        """Shows a path as a person types it in a command, in quotes when it holds a space or another character that a shell reads."""
        return shlex.quote(Repository.shown(path))

    @staticmethod
    def shown(path: Path) -> str:
        """Shows a path relative to the current folder when it lies inside it, and absolute otherwise."""
        resolved = path.resolve()
        try:
            return resolved.relative_to(Path.cwd().resolve()).as_posix() or "."
        except ValueError:
            return resolved.as_posix()
