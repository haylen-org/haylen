import ast

from haylen.core.repository import Repository


class ToolingLayersTest:
    """The packages of the tooling stand in layers, and a module imports only its own package and the packages of the layers below it. The backends in `haylen.platforms.<name>` never import each other, so what several backends share lies in a layer below them, and only the command line discovers the installed extensions."""

    PACKAGE = Repository.ROOT / "tools" / "haylen"
    # The layers from the lowest up. The packages of one layer never import each other.
    LAYERS = (
        ("core",),
        ("model",),
        ("contract", "toolchains"),
        ("cmake",),
        ("extensions",),
        ("native",),
        ("sdk", "shaders"),
        ("resolution",),
        ("content",),
        ("pipeline",),
        ("development",),
        ("engine",),
        ("platforms",),
        ("scaffold",),
        ("cli",),
    )

    @staticmethod
    def layer(package: str) -> int:
        layer = next((index for index, packages in enumerate(ToolingLayersTest.LAYERS) if package in packages), None)
        assert layer is not None, f'The package "{package}" of the tooling has no layer. Add it to the layers of this test.'
        return layer

    @staticmethod
    def imports(source: str) -> list[str]:
        found = []
        for node in ast.walk(ast.parse(source)):
            if isinstance(node, ast.ImportFrom) and node.module:
                found.append(node.module)
            elif isinstance(node, ast.Import):
                found += [alias.name for alias in node.names]
        return [name for name in found if name.startswith("haylen.")]

    @staticmethod
    def problems(module: str, source: str) -> list[str]:
        """Returns the imports of a module of the tooling that reach its own layer in another package, a layer above it or another backend."""
        parts = module.split(".")
        found = []
        for name in ToolingLayersTest.imports(source):
            imported = name.split(".")
            if imported[1] == parts[1]:
                other_backend = parts[1] == "platforms" and len(parts) > 3 and len(imported) > 3 and imported[2] != parts[2]
                if other_backend:
                    found.append(f"{module} imports {name}, a module of another backend")
                continue
            if ToolingLayersTest.layer(imported[1]) >= ToolingLayersTest.layer(parts[1]):
                found.append(f"{module} imports {name}, which is not in a layer below it")
        return found

    def test_every_module_imports_only_the_layers_below_it(self):
        problems = []
        for path in sorted(ToolingLayersTest.PACKAGE.rglob("*.py")):
            module = ".".join(path.relative_to(ToolingLayersTest.PACKAGE.parent).with_suffix("").parts)
            if len(module.split(".")) > 2:
                problems += ToolingLayersTest.problems(module, path.read_text(encoding="utf-8"))
        assert problems == []
