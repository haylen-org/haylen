import json
from dataclasses import dataclass

from haylen.content.content_tool import ContentTool
from haylen.core.resolved_product import ResolvedProduct
from haylen.core.tooling_context import ToolingContext
from haylen.sdk.sdk_slice import SdkSlice


@dataclass(frozen=True)
class ShaderPackages:
    """Writes the shader packages of 3D of a product with the content tool, from the full packages of the SDK of its target, into the folder of the product that its package carries as `haylen-shaders`: every package that the features of `graphics3d.features` of `haylen.json` need, each with the variants that those features keep, or every package as it is for an app without the key. Debug and Release builds write them alike."""

    context: ToolingContext
    tool: ContentTool

    def write(self, product: ResolvedProduct) -> dict[str, object]:
        """Writes the packages and returns the report of the tool: whether the app declares its features, the bytes it carries and the bytes of the full packages, and each package with the variants and the bytes it keeps."""
        folder = product.package.shaders
        assert folder is not None
        sdk = product.primary.sdk.file(SdkSlice.SHADERS)
        report = json.loads(self.tool.capture(["shaders", "--app", product.app.folder, "--sdk", sdk, "--output", folder, "--json"]))
        if not report["declared"]:
            megabytes = report["fullBytes"] / 1_000_000
            self.context.terminal.note(
                f'The app carries every variant of the shaders of 3D, {megabytes:.1f} MB. List the features of 3D it draws with in "graphics3d.features" of `haylen.json`, or [] for an app without 3D, to carry only what they need.'
            )
        return report
