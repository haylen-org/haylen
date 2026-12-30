from collections.abc import Mapping
from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.schema_validator import SchemaValidator
from haylen.core.staged_files import StagedFiles
from haylen.core.tooling_context import ToolingContext
from haylen.extensions.tool_extension import ToolExtension
from haylen.extensions.tool_tasks import ToolTasks
from haylen.model.build_product import BuildProduct
from haylen.model.core_contributions import CoreContributions
from haylen.model.package_request import PackageRequest
from haylen.model.resolved_product import ResolvedProduct


class ToolSteps:
    """Runs the tool extensions of the plugins of a product at the steps of its pipeline, in the order of the plugins: the preparation steps on a generated project, the build steps on a product, the symbol processors on the symbols of a Release build, the package formats, package steps and signers of `app package`, which also stops on a format that a plugin does not work in, and the reports of `project inspect`."""

    def __init__(self, context: ToolingContext, product: ResolvedProduct) -> None:
        self.context = context
        self.product = product
        self.tasks = ToolTasks(context)

    def extensions(self, kind: str) -> tuple[ToolExtension, ...]:
        return ToolExtension.of(self.product.primary.plugins, self.product.primary.contributions, kind)

    def run(self, extension: ToolExtension, kind: str, request: Mapping[str, object]) -> Mapping[str, object]:
        self.context.terminal.step(f'Running the {kind} "{extension.name}" of the plugin "{extension.plugin.id}"')
        return self.tasks.run(extension, kind, request, app=self.product.app, target=self.product.target_name, configuration=self.product.configuration)

    def preparation(self, project: Path) -> bool:
        """Runs the preparation steps on a generated project and tells whether any ran."""
        steps = self.extensions("preparationStep")
        for extension in steps:
            self.run(extension, "preparationStep", {"project": str(project)})
        return bool(steps)

    def build(self, product: BuildProduct) -> None:
        request = {"product": str(product.path)}
        for component in product.components:
            if component.kind == "executable":
                request["executable"] = str(component.path)
        for extension in self.extensions("buildStep"):
            self.run(extension, "buildStep", request)

    def symbols(self, folder: Path) -> None:
        for extension in self.extensions("symbolProcessor"):
            self.run(extension, "symbolProcessor", {"symbols": str(folder)})

    def formats(self) -> tuple[str, ...]:
        """The package formats that the package formats of the plugins add."""
        return tuple(format_name for extension in self.extensions("packageFormat") for format_name in extension.formats)

    def check_format(self, format_name: str) -> None:
        """Stops on a format that a plugin of the app does not work in, which names both."""
        for contribution in self.product.primary.of_type(CoreContributions.PACKAGE_FORMATS):
            formats = contribution.field("formats")
            if format_name not in formats:
                raise InvalidOptionError(
                    f'The plugin "{contribution.owners[0]}" works in the package formats {SchemaValidator.choices(sorted(formats), "and")}, not in "{format_name}". Package the app in one of those formats.'
                )

    def package(self, product: Path, request: PackageRequest) -> tuple[str, ...] | None:
        """Runs the package steps of the format and, when a plugin adds the format, its package format, whose packages it returns, or nothing for a format of the backend."""
        for extension in self.extensions("packageStep"):
            if not extension.formats or request.format in extension.formats:
                self.run(extension, "packageStep", {"product": str(product), "format": request.format})
        for extension in self.extensions("packageFormat"):
            if request.format in extension.formats:
                return self.package_format(extension, product, request)
        return None

    def package_format(self, extension: ToolExtension, product: Path, request: PackageRequest) -> tuple[str, ...]:
        """Packages the product in a format of a plugin, whose extension writes into a folder of its own, so a package reaches the output whole and an extension that fails leaves the packages of the last run there."""
        with StagedFiles.folder(request.output / request.format) as staged:
            result = self.run(extension, "packageFormat", {"product": str(product), "format": request.format, "output": str(staged)})
            names = tuple(result["files"])
            missing = [name for name in names if not (staged / name).is_file() or not (staged / name).resolve().is_relative_to(staged.resolve())]
            if missing:
                raise BuildError(
                    f"{extension.title} names the packages {SchemaValidator.choices(missing, 'and')}, which are no files of the folder that it was asked to write into. Fix the extension."
                )
            for name in names:
                StagedFiles.place(staged / name, request.output / name)
        return tuple(str(request.output / name) for name in names)

    def sign(self, files: tuple[str, ...], format_name: str) -> None:
        for extension in self.extensions("signer"):
            if not extension.formats or format_name in extension.formats:
                for file in files:
                    self.run(extension, "signer", {"file": file, "format": format_name})

    def reports(self) -> list[Mapping[str, object]]:
        return [self.run(extension, "report", {}) for extension in self.extensions("report")]
