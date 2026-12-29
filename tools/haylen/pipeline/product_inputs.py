import hashlib
import json
from pathlib import Path

from haylen.core.frozen import Frozen
from haylen.extensions.tool_extension import ToolExtension
from haylen.model.app_icon import AppIcon
from haylen.model.package_layout import PackageLayout
from haylen.model.resolved_product import ResolvedProduct


class ProductInputs:
    """Hashes everything a preparation reads from the app and its plugins: the resolved product, the secret parameters that reach the engine parts of the plugins, which the description of the product leaves out, the files of the app that the parameters of the plugins name, the pictures of its icon, the files of the package, the folders of the plugins, the C++ sources of the app, its native libraries and the files and the `afterPrepare` scripts that the sections of `platforms` name. Two preparations with the same digest, the same tooling, backend, template and SDK write the same project."""

    IGNORED = frozenset({".DS_Store", ".git", "build", ".gradle", ".cxx", ".kotlin"})
    # The folders of a plugin that a development run reloads or runs itself: its Lua API, its content and its tool extensions.
    DEVELOPED = frozenset({PackageLayout.SOURCE, PackageLayout.CONTENT, ToolExtension.TOOLING})

    @staticmethod
    def digest(product: ResolvedProduct) -> str:
        hashed = hashlib.sha256()
        hashed.update(json.dumps(product.describe(), sort_keys=True, default=str).encode())
        for part in product.primary.engine_parts:
            for secret in part.secrets:
                hashed.update(f"secret:{part.id}:{secret.name}".encode() + b"\0" + (secret.value or "").encode() + b"\0")
        files = dict(product.package.files())
        for plugin in product.plugins:
            files |= ProductInputs.folder(f"plugin:{plugin.id}", plugin.folder)
        files |= ProductInputs.native(product)
        icon = AppIcon.of(product.app)
        if icon is not None:
            files |= {f"icon:{name}": path for name, path in icon.files.items()}
        for section in product.primary.settings.values():
            for destination, source in Frozen.thaw(section.get("files", {})).items():
                files |= ProductInputs.folder(f"files:{destination}", product.app.folder / source)
            if "afterPrepare" in section:
                files |= ProductInputs.folder(f"afterPrepare:{section['afterPrepare']}", product.app.folder / str(section["afterPrepare"]))
        for name in sorted(files):
            hashed.update(name.encode() + b"\0" + files[name].read_bytes())
        return hashed.hexdigest()

    @staticmethod
    def native(product: ResolvedProduct) -> dict[str, Path]:
        """The files that a build compiles or packs into the native parts of an app: every file of the folders of its plugins besides their Lua API, their content and their tool extensions, the files of the app that their parameters name, the C++ sources of the app and the projects or the prebuilt files of its native libraries."""
        files = {}
        for plugin in product.plugins:
            found = ProductInputs.folder(f"plugin:{plugin.id}", plugin.folder)
            files |= {name: path for name, path in found.items() if path.relative_to(plugin.folder).parts[0] not in ProductInputs.DEVELOPED}
            for name, parameter in plugin.manifest.parameters.items():
                if parameter.type == "file" and name in plugin.parameters:
                    files[f"parameter:{plugin.id}:{name}"] = product.app.folder / str(plugin.parameters[name])
        if product.app.cpp is not None:
            files |= {f"cpp:{path}": path for path in (*product.app.cpp.files(), *product.app.cpp.headers())}
        for library in product.primary.native_libraries:
            source = library.files[product.platform] if library.cmake is None else library.cmake
            files |= ProductInputs.folder(f"native:{library.name}", source)
        return files

    @staticmethod
    def folder(prefix: str, root: Path) -> dict[str, Path]:
        if root.is_file():
            return {prefix: root}
        found = {}
        for path in sorted(root.rglob("*")):
            if path.is_file() and not ProductInputs.IGNORED.intersection(path.relative_to(root).parts):
                found[f"{prefix}/{path.relative_to(root).as_posix()}"] = path
        return found
