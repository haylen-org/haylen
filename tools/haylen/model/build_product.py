from dataclasses import dataclass
from pathlib import Path

from haylen.model.prepared_project import PreparedProject
from haylen.model.product_component import ProductComponent


@dataclass(frozen=True, kw_only=True)
class BuildProduct:
    """What a build made: the path of the product, its kind, such as `app`, `apk`, `executable` or `site`, the prepared project it came from, its components per target and the files that go with it, such as symbol files, which never ship, and the folder where the program finds the libraries that the native code of plugins opens while it runs, on the platforms where a plugin puts them there. The verification examines these files, never only the exit status of the build."""

    prepared: PreparedProject
    path: Path
    kind: str
    components: tuple[ProductComponent, ...]
    auxiliary: tuple[Path, ...]
    libraries: Path | None = None

    def describe(self) -> dict[str, object]:
        return {
            "identity": self.prepared.product.identity,
            "path": str(self.path),
            "kind": self.kind,
            "components": [component.describe() for component in self.components],
            "auxiliary": [str(path) for path in self.auxiliary],
        }
