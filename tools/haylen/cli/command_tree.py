from typing import ClassVar

from haylen.cli.commands.app_bake_boolean import AppBakeBooleanCommand
from haylen.cli.commands.app_bake_collision import AppBakeCollisionCommand
from haylen.cli.commands.app_bake_fracture import AppBakeFractureCommand
from haylen.cli.commands.app_bake_impostors import AppBakeImpostorsCommand
from haylen.cli.commands.app_bake_lightmaps import AppBakeLightmapsCommand
from haylen.cli.commands.app_bake_navmesh import AppBakeNavmeshCommand
from haylen.cli.commands.app_bake_vertex_animation import AppBakeVertexAnimationCommand
from haylen.cli.commands.app_build import AppBuildCommand
from haylen.cli.commands.app_capture import AppCaptureCommand
from haylen.cli.commands.app_check import AppCheckCommand
from haylen.cli.commands.app_export import AppExportCommand
from haylen.cli.commands.app_import import AppImportCommand
from haylen.cli.commands.app_new import AppNewCommand
from haylen.cli.commands.app_package import AppPackageCommand
from haylen.cli.commands.app_prepare import AppPrepareCommand
from haylen.cli.commands.app_run import AppRunCommand
from haylen.cli.commands.app_serve import AppServeCommand
from haylen.cli.commands.app_sign import AppSignCommand
from haylen.cli.commands.app_test import AppTestCommand
from haylen.cli.commands.app_verify import AppVerifyCommand
from haylen.cli.commands.app_zip import AppZipCommand
from haylen.cli.commands.content_build import ContentBuildCommand
from haylen.cli.commands.content_compact import ContentCompactCommand
from haylen.cli.commands.content_diff import ContentDiffCommand
from haylen.cli.commands.content_inspect import ContentInspectCommand
from haylen.cli.commands.content_keys import ContentKeysCommand
from haylen.cli.commands.content_publish import ContentPublishCommand
from haylen.cli.commands.content_verify import ContentVerifyCommand
from haylen.cli.commands.devices import DevicesCommand
from haylen.cli.commands.doctor import DoctorCommand
from haylen.cli.commands.engine_api import EngineApiCommand
from haylen.cli.commands.engine_bench import EngineBenchCommand
from haylen.cli.commands.engine_build import EngineBuildCommand
from haylen.cli.commands.engine_clean import EngineCleanCommand
from haylen.cli.commands.engine_commits import EngineCommitsCommand
from haylen.cli.commands.engine_configure import EngineConfigureCommand
from haylen.cli.commands.engine_consumers import EngineConsumersCommand
from haylen.cli.commands.engine_contract import EngineContractCommand
from haylen.cli.commands.engine_coverage import EngineCoverageCommand
from haylen.cli.commands.engine_deliverables import EngineDeliverablesCommand
from haylen.cli.commands.engine_examples import EngineExamplesCommand
from haylen.cli.commands.engine_format import EngineFormatCommand
from haylen.cli.commands.engine_fuzz import EngineFuzzCommand
from haylen.cli.commands.engine_test import EngineTestCommand
from haylen.cli.commands.engine_tidy import EngineTidyCommand
from haylen.cli.commands.engine_tools import EngineToolsCommand
from haylen.cli.commands.plugin_add import PluginAddCommand
from haylen.cli.commands.plugin_list import PluginListCommand
from haylen.cli.commands.plugin_new import PluginNewCommand
from haylen.cli.commands.plugin_package import PluginPackageCommand
from haylen.cli.commands.plugin_remove import PluginRemoveCommand
from haylen.cli.commands.plugin_run import PluginRunCommand
from haylen.cli.commands.plugin_test import PluginTestCommand
from haylen.cli.commands.plugin_update import PluginUpdateCommand
from haylen.cli.commands.project_inspect import ProjectInspectCommand
from haylen.cli.commands.sdk_build import SdkBuildCommand
from haylen.cli.commands.sdk_join import SdkJoinCommand
from haylen.cli.commands.sdk_list import SdkListCommand
from haylen.cli.commands.serve import ServeCommand


class CommandTree:
    """The commands of the command line, by the words that name them, and the help of the groups that hold them. A command that only some targets serve, such as packaging, asks the backend of its target through the pipeline, so a new platform adds no command."""

    GROUPS: ClassVar[dict[tuple[str, ...], str]] = {
        ("app",): "Create an app, prepare, build, verify, run, check, test, package and sign it for a target, bake its assets, and import and export its models through Blender.",
        (
            "app",
            "bake",
        ): "Bake the assets of an app ahead of time, such as the convex hulls of the colliders of its models, their pieces, their impostors, their lightmaps and the navigation meshes of their ground.",
        (
            "engine",
        ): "Configure, build, test, benchmark, fuzz, measure, format and clean the engine itself, generate its plugin contract, keep the list of its public API, check its commit messages, check that other projects consume it, and build everything that ships.",
        ("content",): "Build, verify, inspect, compare and publish the protected releases of an app, and show its keys.",
        ("plugin",): "Add, update, remove and list the plugins of an app and run the commands that they add, and create, test and package a plugin.",
        ("project",): "Inspect the resolved project of an app.",
        ("sdk",): "Build, join and list the engine SDKs that apps build against.",
    }

    COMMANDS = (
        DoctorCommand,
        DevicesCommand,
        PluginAddCommand,
        PluginUpdateCommand,
        PluginRemoveCommand,
        PluginListCommand,
        PluginNewCommand,
        PluginPackageCommand,
        PluginRunCommand,
        PluginTestCommand,
        ProjectInspectCommand,
        SdkBuildCommand,
        SdkJoinCommand,
        SdkListCommand,
        AppNewCommand,
        AppPrepareCommand,
        AppBuildCommand,
        AppVerifyCommand,
        AppRunCommand,
        AppTestCommand,
        AppCheckCommand,
        AppPackageCommand,
        AppSignCommand,
        AppZipCommand,
        AppBakeBooleanCommand,
        AppBakeCollisionCommand,
        AppBakeFractureCommand,
        AppBakeImpostorsCommand,
        AppBakeLightmapsCommand,
        AppBakeNavmeshCommand,
        AppBakeVertexAnimationCommand,
        AppImportCommand,
        AppExportCommand,
        AppServeCommand,
        AppCaptureCommand,
        ServeCommand,
        ContentBuildCommand,
        ContentVerifyCommand,
        ContentInspectCommand,
        ContentDiffCommand,
        ContentPublishCommand,
        ContentCompactCommand,
        ContentKeysCommand,
        EngineConfigureCommand,
        EngineBuildCommand,
        EngineTestCommand,
        EngineBenchCommand,
        EngineFuzzCommand,
        EngineCoverageCommand,
        EngineExamplesCommand,
        EngineFormatCommand,
        EngineTidyCommand,
        EngineContractCommand,
        EngineApiCommand,
        EngineCommitsCommand,
        EngineCleanCommand,
        EngineToolsCommand,
        EngineConsumersCommand,
        EngineDeliverablesCommand,
    )
