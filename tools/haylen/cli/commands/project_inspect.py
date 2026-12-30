import argparse
import json
from collections.abc import Mapping

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.content.shader_packages import ShaderPackages
from haylen.core.environment_values import EnvironmentValues
from haylen.core.frozen import Frozen
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal
from haylen.model.engine_sections import EngineSections
from haylen.model.resolved_product import ResolvedProduct
from haylen.pipeline.tool_steps import ToolSteps


class ProjectInspectCommand(Command):
    PATH = ("project", "inspect")
    HELP = 'Show the resolved project of an app for a target and a build profile: every value with its origin and why it has it, the plugins in load order with where "haylen.json" lists them and their parameters, every key of the sections of the engine with its origin, the merged contributions with their owners, the conditions of the contributions of the plugins with their results, the SDK slice of every architecture, the shader packages of 3D with the variants and the bytes that the app keeps, and the reports of the tool extensions of the plugins.'

    PROJECT_COLUMNS = (
        Terminal.Column("Target", style=Terminal.EXPRESSION),
        Terminal.Column("SDK", shrink=2, cut=True),
        Terminal.Column("Minimum system"),
        Terminal.Column("Reason", shrink=1),
    )
    PLUGIN_COLUMNS = (
        Terminal.Column("Plugin", style=Terminal.EXPRESSION),
        Terminal.Column("Version"),
        Terminal.Column("Parts"),
        Terminal.Column("Folder", shrink=2, cut=True),
        Terminal.Column("Origin", shrink=1),
        Terminal.Column("Parameters", shrink=1),
    )
    SETTING_COLUMNS = (
        Terminal.Column("Setting", style=Terminal.EXPRESSION),
        Terminal.Column("Value", shrink=1),
        Terminal.Column("Origin", shrink=2, cut=True),
    )
    SECTION_COLUMNS = (
        Terminal.Column("Key", style=Terminal.EXPRESSION),
        Terminal.Column("Value", shrink=1),
        Terminal.Column("Origin", shrink=2, cut=True),
    )
    CONTRIBUTION_COLUMNS = (
        Terminal.Column("Type", style=Terminal.EXPRESSION),
        Terminal.Column("Owners", shrink=2),
        Terminal.Column("Fields", shrink=1),
    )
    CONDITION_COLUMNS = (
        Terminal.Column("Type", style=Terminal.EXPRESSION),
        Terminal.Column("Owner"),
        Terminal.Column("Condition", shrink=1),
        Terminal.Column("Result"),
    )
    ENVIRONMENT_COLUMNS = (
        Terminal.Column("Variable", style=Terminal.EXPRESSION),
        Terminal.Column("State"),
        Terminal.Column("Key", shrink=1),
        Terminal.Column("File", shrink=2, cut=True),
    )
    REPORT_COLUMNS = (
        Terminal.Column("Name", style=Terminal.EXPRESSION),
        Terminal.Column("Value", shrink=1),
    )
    SHADER_COLUMNS = (
        Terminal.Column("Package", style=Terminal.EXPRESSION),
        Terminal.Column("Variants"),
        Terminal.Column("Bytes"),
    )

    def configure(self, parser: argparse.ArgumentParser) -> None:
        Arguments.add_product(parser)

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        product = session.pipeline.resolve(Arguments.request(arguments, session), build_sdk=False)
        shaders = session.pipeline.shader_packages().measure(product)
        reports = ToolSteps(session.context, product).reports()
        if not session.structured:
            ProjectInspectCommand.show(session.terminal, product, shaders, reports)
        return {**product.describe(), "shaders": shaders, "reports": reports}

    @staticmethod
    def show(terminal: Terminal, product: ResolvedProduct, shaders: Mapping[str, object], reports: list[Mapping[str, object]]) -> None:
        """Prints the projects of every architecture, then the plugins in load order, the settings of the platform sections, the keys of the sections of the engine, the merged contributions and the conditions of the contributions of the plugins of the primary project, the shader packages of 3D that the app keeps and the reports of the tool extensions of the plugins, each as a group with a table."""
        profile = f", the profile {product.app.profile.name}" if product.app.profile is not None else ""
        terminal.group(f"{product.app.name} for {product.target_name}, {product.configuration.value}{profile}, with the backend {product.backend}")
        terminal.group("Projects", len(product.projects))
        projects = []
        for project in product.projects:
            minimum = project.minimum_system_version
            projects.append((project.target.text, Repository.shown(project.sdk.manifest.folder), minimum.value, Terminal.plain(f"From {minimum.origin}. {minimum.justification}")))
        terminal.table(ProjectInspectCommand.PROJECT_COLUMNS, projects)

        primary = product.primary
        plugins = [
            (
                plugin.id,
                plugin.manifest.version.text,
                ", ".join(plugin.part_names),
                Repository.shown(plugin.folder),
                Terminal.plain(plugin.reference.origin[0].upper() + plugin.reference.origin[1:]),
                json.dumps(Frozen.thaw(plugin.parameters)),
            )
            for plugin in primary.plugins
        ]
        if plugins:
            terminal.group("Plugins", len(plugins))
            terminal.table(ProjectInspectCommand.PLUGIN_COLUMNS, plugins)

        settings = []
        for section, values in primary.setting_origins().items():
            for key, setting in values.items():
                origin = "The default of the backend" if key in primary.defaulted_settings.get(section, frozenset()) else product.app.origin
                settings.append((f"platforms.{section}.{key}", json.dumps(setting["value"]), origin))
        if settings:
            terminal.group("Settings", len(settings))
            terminal.table(ProjectInspectCommand.SETTING_COLUMNS, settings)

        readings = [(reading.variable, "Set" if reading.set else "Not set", EnvironmentValues.key(reading.path), reading.file) for reading in primary.readings()]
        if readings:
            terminal.group("Environment variables", len(readings))
            terminal.table(ProjectInspectCommand.ENVIRONMENT_COLUMNS, readings)

        sections = []
        for key, value in EngineSections.values(product.app).items():
            shown = None if value.origin == EngineSections.DEFAULT_ORIGIN else json.dumps(value.value)
            sections.append((key, shown, Terminal.plain(f"From {value.origin}. {value.justification}")))
        terminal.group("Sections of the engine", len(sections))
        terminal.table(ProjectInspectCommand.SECTION_COLUMNS, sections)

        contributions = [(contribution.type, ", ".join(contribution.owners), json.dumps(contribution.describe()["fields"])) for contribution in primary.contributions]
        if contributions:
            terminal.group("Contributions", len(contributions))
            terminal.table(ProjectInspectCommand.CONTRIBUTION_COLUMNS, contributions)

        conditions = [(condition.type, condition.owner, condition.condition.describe(), "Holds" if condition.holds else "Does not hold") for condition in primary.conditions]
        if conditions:
            terminal.group("Conditions", len(conditions))
            terminal.table(ProjectInspectCommand.CONDITION_COLUMNS, conditions)

        packages = []
        for package in shaders["packages"]:
            variants = f"{package['keptVariants']} of {package['variants']}"
            size = f"{ShaderPackages.size(package['bytes'])} of {ShaderPackages.size(package['fullBytes'])}"
            packages.append((package["name"], variants, size))
        terminal.group("Shaders of 3D", len(packages))
        terminal.table(ProjectInspectCommand.SHADER_COLUMNS, packages)

        for report in reports:
            rows = [(row["name"], row["value"]) for row in report["rows"]]
            terminal.group(str(report["title"]), len(rows))
            terminal.table(ProjectInspectCommand.REPORT_COLUMNS, rows)
