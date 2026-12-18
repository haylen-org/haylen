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
    # The package of the JSON Schemas, which holds data and no code.
    DATA = ("schemas",)

    @staticmethod
    def layer(package: str) -> int:
        return next(index for index, packages in enumerate(ToolingLayersTest.LAYERS) if package in packages)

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

    def test_every_package_of_the_tooling_has_a_layer(self):
        packages = sorted(path.parent.name for path in ToolingLayersTest.PACKAGE.glob("*/__init__.py"))
        layered = {package for packages in ToolingLayersTest.LAYERS for package in packages}
        assert [package for package in packages if package not in layered and package not in ToolingLayersTest.DATA] == []
        assert [path.name for path in ToolingLayersTest.PACKAGE.glob("*.py") if path.name != "__init__.py"] == []

    def test_every_module_imports_only_the_layers_below_it(self):
        problems = []
        for path in sorted(ToolingLayersTest.PACKAGE.rglob("*.py")):
            module = ".".join(path.relative_to(ToolingLayersTest.PACKAGE.parent).with_suffix("").parts)
            if len(module.split(".")) > 2:
                problems += ToolingLayersTest.problems(module, path.read_text(encoding="utf-8"))
        assert problems == []

    def test_only_the_command_line_discovers_the_extensions(self):
        # Every other part receives the registry, or what it found, from the command that runs, so no backend or layer looks the extensions up again.
        discovering = sorted(
            path.relative_to(ToolingLayersTest.PACKAGE).as_posix() for path in ToolingLayersTest.PACKAGE.rglob("*.py") if "BackendRegistry.discover(" in path.read_text(encoding="utf-8")
        )
        assert discovering == ["cli/command_session.py"]

    def test_an_import_of_a_higher_layer_or_another_backend_is_found(self):
        source = "from haylen.core.terminal import Terminal\nfrom haylen.pipeline.preparation import Preparation\nfrom haylen.platforms.desktop.desktop_project import DesktopProject\nimport haylen.platforms.web.web_site\n"
        assert ToolingLayersTest.problems("haylen.platforms.web.web_backend", source) == [
            "haylen.platforms.web.web_backend imports haylen.platforms.desktop.desktop_project, a module of another backend"
        ]
        assert ToolingLayersTest.problems("haylen.model.app_manifest", source) == [
            "haylen.model.app_manifest imports haylen.pipeline.preparation, which is not in a layer below it",
            "haylen.model.app_manifest imports haylen.platforms.desktop.desktop_project, which is not in a layer below it",
            "haylen.model.app_manifest imports haylen.platforms.web.web_site, which is not in a layer below it",
        ]
        assert ToolingLayersTest.problems("haylen.toolchains.emscripten", "from haylen.contract.contract_names import ContractNames\n") == [
            "haylen.toolchains.emscripten imports haylen.contract.contract_names, which is not in a layer below it"
        ]
