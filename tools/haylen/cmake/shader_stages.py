import shutil
from pathlib import Path

from haylen.cmake.cmake_tree import CMakeTree
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext


class ShaderStages:
    """The folders where the shader compiler keeps the stages that it compiled, with the size of each one. The whole packages of 3D of the engine need gigabytes that no app does, and the compiler lets go of the oldest stages of a folder by the size of the command that ends, so the engine and the apps keep folders of their own."""

    ENGINE = "haylen-shader-stages"
    APPS = "haylen-app-shader-stages"
    # The sizes in GiB: what holds every package of 3D of a Debug build with one change of the largest, and what holds the shaders of apps.
    ENGINE_SIZE = 13
    APPS_SIZE = 2
    # The engine takes its size only where it is at most this share of the free disk.
    FREE_SHARE = 10
    FOLDER_OPTION = "HAYLEN_SHADER_STAGES_DIR"
    SIZE_OPTION = "HAYLEN_SHADER_STAGES_SIZE"

    @staticmethod
    def app_arguments(context: ToolingContext) -> list[str]:
        """The arguments that make the compiler keep the stages of the shaders of apps."""
        return ["--cache", str(Path(CMakeTree.cpm_cache(context.environment)) / ShaderStages.APPS), "--cache-size", str(ShaderStages.APPS_SIZE)]

    @staticmethod
    def engine_options(tree: CMakeTree) -> list[str]:
        """The options of the first configure of a tree of the engine, which decides the size of its stages for good, since another size would compile every shader of the tree again. A machine whose stages something else keeps, such as a job of continuous integration, names the size in the variable of the option."""
        if tree.cache_value(ShaderStages.SIZE_OPTION) is not None:
            return []
        folder = Path(CMakeTree.cpm_cache(tree.context.environment)) / ShaderStages.ENGINE
        shown = Repository.shown(folder)
        shared = f"-D{ShaderStages.FOLDER_OPTION}={folder.as_posix()}"
        chosen = tree.context.environment.get(ShaderStages.SIZE_OPTION)
        if chosen:
            tree.context.terminal.note(f'The compiled stages of the shaders take up to {chosen} GiB in `{shown}`, as "{ShaderStages.SIZE_OPTION}" says.')
            return [shared, f"-D{ShaderStages.SIZE_OPTION}={chosen}"]
        existing = next(path for path in folder.parents if path.is_dir())
        free = shutil.disk_usage(existing).free >> 30
        if free < ShaderStages.ENGINE_SIZE * ShaderStages.FREE_SHARE:
            tree.context.terminal.note(
                f"The compiled stages of the shaders keep the default size of the shader compiler in `{shown}`, since {ShaderStages.ENGINE_SIZE} GiB are more than a tenth of the {free} GiB that are free."
            )
            return [shared, f"-D{ShaderStages.SIZE_OPTION}="]
        tree.context.terminal.note(f"The compiled stages of the shaders take up to {ShaderStages.ENGINE_SIZE} GiB in `{shown}`.")
        return [shared, f"-D{ShaderStages.SIZE_OPTION}={ShaderStages.ENGINE_SIZE}"]
