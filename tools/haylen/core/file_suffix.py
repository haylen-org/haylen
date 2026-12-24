from collections.abc import Iterable
from pathlib import PurePath


class FileSuffix:
    """The suffixes of files, which the tooling compares in any case, as the engine does, so `Ship.GLB` is a GLB file as `ship.glb` is."""

    @staticmethod
    def of(path: str | PurePath) -> str:
        """The suffix of a file in lowercase with its dot, such as `.glb`, or an empty text for a file without one."""
        return PurePath(path).suffix.lower()

    @staticmethod
    def ends_with(path: str | PurePath, endings: Iterable[str]) -> bool:
        """Whether a path ends with one of the endings, each of which may hold several suffixes, such as `.tile.json`."""
        return str(path).lower().endswith(tuple(ending.lower() for ending in endings))

    @staticmethod
    def lowered(path: str) -> str:
        """A path or a pattern of paths with its suffix in lowercase and the rest as it is."""
        suffix = PurePath(path).suffix
        return path.removesuffix(suffix) + suffix.lower()
