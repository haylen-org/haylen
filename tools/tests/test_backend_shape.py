import ast
import tomllib
from pathlib import Path

from haylen.core.repository import Repository
from haylen.extensions.platform_backend import PlatformBackend


class BackendShapeTest:
    """Every backend of `haylen.platforms` has one shape: the folder `<name>` holds `<name>_backend.py` with the class `<Name>Backend` that the entry point `<name>` of `haylen.backends` names, and `<name>_port.py` with the class `<Name>Port` where the entry point `<name>` of `haylen.engine_ports` names one. The class of a backend holds only the methods of `PlatformBackend`, and the modules of its parts hold the rest. The backend and the port never import each other, so what both declare lies in `<name>_platform.py`."""

    PLATFORMS = Repository.ROOT / "tools" / "haylen" / "platforms"
    PROJECT = Repository.ROOT / "pyproject.toml"
    CONTRACT = frozenset(name for name in vars(PlatformBackend) if not name.startswith("_"))

    @staticmethod
    def class_name(name: str, part: str) -> str:
        return "".join(word.capitalize() for word in name.split("_")) + part

    @staticmethod
    def entry_points() -> tuple[dict[str, str], dict[str, str]]:
        entries = tomllib.loads(BackendShapeTest.PROJECT.read_text(encoding="utf-8"))["project"]["entry-points"]
        return dict(entries["haylen.backends"]), dict(entries["haylen.engine_ports"])

    @staticmethod
    def methods(source: str, class_name: str) -> list[str]:
        for node in ast.parse(source).body:
            if isinstance(node, ast.ClassDef) and node.name == class_name:
                return [item.name for item in node.body if isinstance(item, ast.FunctionDef)]
        return []

    @staticmethod
    def imported(source: str) -> set[str]:
        return {node.module for node in ast.walk(ast.parse(source)) if isinstance(node, ast.ImportFrom) and node.module}

    @staticmethod
    def problems(platforms: Path, backends: dict[str, str], ports: dict[str, str]) -> list[str]:
        """Returns what breaks the shape of the backends in a folder of backends with the entry points that register them."""
        found = []
        names = sorted(path.parent.name for path in platforms.glob("*/__init__.py"))
        for name in names:
            backend = f"haylen.platforms.{name}.{name}_backend:{BackendShapeTest.class_name(name, 'Backend')}"
            if backends.get(name) != backend:
                found.append(f'The backend "{name}" is registered as "{backends.get(name)}" instead of "{backend}".')
            port = f"haylen.platforms.{name}.{name}_port:{BackendShapeTest.class_name(name, 'Port')}"
            if name in ports and ports[name] != port:
                found.append(f'The engine port "{name}" is registered as "{ports[name]}" instead of "{port}".')
            backend_file = platforms / name / f"{name}_backend.py"
            if not backend_file.is_file():
                continue

            source = backend_file.read_text(encoding="utf-8")
            extra = [method for method in BackendShapeTest.methods(source, BackendShapeTest.class_name(name, "Backend")) if method not in BackendShapeTest.CONTRACT]
            found += [f'The backend "{name}" defines "{method}", which belongs in the module of one of its parts.' for method in extra]
            port_file = platforms / name / f"{name}_port.py"
            if f"haylen.platforms.{name}.{name}_port" in BackendShapeTest.imported(source):
                found.append(f'The backend "{name}" imports its engine port, while what both declare belongs in "{name}_platform.py".')
            if port_file.is_file() and f"haylen.platforms.{name}.{name}_backend" in BackendShapeTest.imported(port_file.read_text(encoding="utf-8")):
                found.append(f'The engine port "{name}" imports its backend, while what both declare belongs in "{name}_platform.py".')
        found += [f'The entry point "{name}" of "haylen.backends" names no folder of a backend.' for name in sorted(set(backends) - set(names))]
        found += [f'The entry point "{name}" of "haylen.engine_ports" names no folder of a backend.' for name in sorted(set(ports) - set(names))]
        return found

    def test_every_backend_has_the_shape_of_the_backends(self):
        backends, ports = BackendShapeTest.entry_points()
        assert BackendShapeTest.problems(BackendShapeTest.PLATFORMS, backends, ports) == []

    def test_a_backend_out_of_shape_is_found(self, tmp_path: Path):
        folder = tmp_path / "sky"
        folder.mkdir()
        (folder / "__init__.py").write_text("", encoding="utf-8")
        (folder / "sky_backend.py").write_text(
            "from haylen.platforms.sky.sky_port import SkyPort\n\n\nclass SkyBackend:\n    def describe(self):\n        pass\n\n    def symbols(self):\n        pass\n", encoding="utf-8"
        )
        (folder / "sky_port.py").write_text("from haylen.platforms.sky.sky_backend import SkyBackend\n", encoding="utf-8")
        backends = {"sky": "haylen.platforms.sky.sky_backend:SkyBackend", "sea": "haylen.platforms.sea.sea_backend:SeaBackend"}
        ports = {"sky": "haylen.platforms.sky.sky_engine_port:SkyEnginePort"}

        assert BackendShapeTest.problems(tmp_path, backends, ports) == [
            'The engine port "sky" is registered as "haylen.platforms.sky.sky_engine_port:SkyEnginePort" instead of "haylen.platforms.sky.sky_port:SkyPort".',
            'The backend "sky" defines "symbols", which belongs in the module of one of its parts.',
            'The backend "sky" imports its engine port, while what both declare belongs in "sky_platform.py".',
            'The engine port "sky" imports its backend, while what both declare belongs in "sky_platform.py".',
            'The entry point "sea" of "haylen.backends" names no folder of a backend.',
        ]
