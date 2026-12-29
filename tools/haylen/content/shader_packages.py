import json
from dataclasses import dataclass
from pathlib import Path

from haylen.content.content_tool import ContentTool
from haylen.core.errors.incompatible_sdk_error import IncompatibleSdkError
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.package_layout import PackageLayout
from haylen.model.resolved_product import ResolvedProduct
from haylen.model.sdk_slice import SdkSlice


@dataclass(frozen=True)
class ShaderPackages:
    """Writes the shader packages of 3D of a product with the content tool, from the full packages of the SDK of its target, into the folder of the product that its package carries as `haylen-shaders`: every package that the features of `graphics3d.features` of `haylen.json` need, each with the variants that those features keep, or every variant for an app without the key, in the languages that the devices of the target read. Debug and Release builds write them alike, and `project inspect` measures them without writing anything."""

    context: ToolingContext
    tool: ContentTool

    def write(self, product: ResolvedProduct) -> dict[str, object]:
        """Writes the packages and returns the report of the tool: whether the app declares its features, the bytes it carries and the bytes of the full packages, and each package with the variants and the bytes it keeps."""
        folder = product.package.shaders
        assert folder is not None
        report = self.report(product, ["--output", folder])
        if not report["declared"]:
            self.context.terminal.note(
                f'The app carries every variant of the shaders of 3D, {ShaderPackages.size(report["fullBytes"])}. List the features of 3D it draws with in "graphics3d.features" of `haylen.json`, or [] for an app without 3D, to carry only what they need.'
            )
        return report

    def measure(self, product: ResolvedProduct) -> dict[str, object]:
        """Returns the report of the packages that a build of the product writes, without writing them."""
        return self.report(product, [])

    def report(self, product: ResolvedProduct, output: list[object]) -> dict[str, object]:
        sdk = ShaderPackages.sdk_folder(product)
        needs = ShaderPackages.needs(product.primary.sdk.slice.shader_languages)
        return json.loads(self.tool.capture(["shaders", "--app", product.app.folder, "--sdk", sdk, *output, *needs, "--json"]))

    @staticmethod
    def needs(languages: tuple[str, ...]) -> list[object]:
        """The options of the content tool that leave every language out of shader packages that no device of a target reads. A slice that names no language, such as one of a port, keeps everything."""
        return ["--languages", ",".join(languages)] if languages else []

    @staticmethod
    def sdk_folder(product: ResolvedProduct) -> Path:
        """The folder of the SDK of the product that holds its full shader packages of 3D in `haylen-shaders`, or fails with the command that builds the SDK again when the SDK holds none."""
        sdk = product.primary.sdk
        folder = sdk.file(SdkSlice.SHADERS) if sdk.has_file(SdkSlice.SHADERS) else None
        if folder is None or not (folder / PackageLayout.SHADERS).is_dir():
            build = f'"haylen sdk build --target {product.target_name} --config {sdk.manifest.configuration.value}"'
            raise IncompatibleSdkError(
                f'The SDK `{Repository.shown(sdk.manifest.folder)}` of "{product.target_name}" is incomplete, since it holds no shader packages of 3D. Build it again with {build}.'
            )
        return folder

    @staticmethod
    def size(count: int) -> str:
        """The bytes of a package as people read them, in kilobytes below a megabyte and in megabytes from there."""
        if count < 1_000_000:
            return f"{count / 1_000:.0f} KB"
        return f"{count / 1_000_000:.1f} MB"
