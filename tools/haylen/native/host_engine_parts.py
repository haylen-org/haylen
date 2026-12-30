import json
import shutil
from pathlib import Path

from haylen.core.folders import Folders
from haylen.core.tooling_context import ToolingContext
from haylen.model.prebuilt_engine_part import PrebuiltEnginePart
from haylen.model.product_folders import ProductFolders
from haylen.model.resolved_project import ResolvedProject
from haylen.native.host_native_libraries import HostNativeLibraries
from haylen.native.prefix_maps import PrefixMaps


class HostEngineParts:
    """Builds the engine parts of the plugins of a project as shared libraries of this machine into one folder, or copies their prebuilt shared libraries, with the list `haylen-plugins.json` that the desktop player and `haylen-headless` read with `--plugins`, since the players link no plugin of an app and load the libraries of its plugins of the engine contract instead."""

    LIST = "haylen-plugins.json"

    def __init__(self, context: ToolingContext) -> None:
        self.libraries = HostNativeLibraries(context)

    @staticmethod
    def folder(folders: ProductFolders) -> Path:
        """The folder of a product with the libraries of the engine parts and their list."""
        return folders.build / "plugins"

    @staticmethod
    def file(folders: ProductFolders) -> Path:
        return HostEngineParts.folder(folders) / HostEngineParts.LIST

    @staticmethod
    def copy_companions(library: Path, folder: Path) -> None:
        """Copies the shared libraries that the project of a part put beside its own, such as the one of an SDK that the part opens at run time, since the part looks for them in its folder."""
        for file in sorted(library.parent.glob(f"*{library.suffix}")):
            if file != library:
                shutil.copy2(file, folder / file.name)

    def place(self, project: ResolvedProject, package: Path, builds: Path, folder: Path, maps: PrefixMaps) -> None:
        """Builds the target `haylen-plugin-<id>` of every engine part that builds from source with the CMake package of the SDK in `package` and its tree under `builds`, and writes the libraries and their list in load order into `folder`, which it empties first, with an item for each entry of a library, each with its scope, the services that `haylen.json` chooses a plugin of the process for and the values of the parameters of its plugin with the secrets that reach the part, which the list in the build folder holds and the package never does. A project without engine parts gets an empty list, so the player always takes one."""
        Folders.remove(folder)
        folder.mkdir(parents=True)
        listed = []
        for part in project.engine_parts:
            if part.cmake is None:
                built = part.path(part.library(PrebuiltEnginePart.Kind.SHARED).file)
            else:
                built = self.libraries.build(part.cmake, part.target, f'the engine part of the plugin "{part.id}"', project.platform, package, builds / part.id, maps)
            placed = HostNativeLibraries.copy_into(built, folder)
            if part.cmake is not None:
                HostEngineParts.copy_companions(built, folder)
            values = part.values()
            if part.entry is not None:
                listed.append({"id": part.id, "library": placed.name, "entry": part.entry, "scope": "engine", "chooses": [], "parameters": values})
            if part.process_entry is not None:
                listed.append({"id": part.id, "library": placed.name, "entry": part.process_entry, "scope": "process", "chooses": list(part.chooses), "parameters": values})
        (folder / HostEngineParts.LIST).write_text(json.dumps({"plugins": listed}, indent=4) + "\n", encoding="utf-8")
