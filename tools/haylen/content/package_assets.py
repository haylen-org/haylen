from haylen.content.asset_ids import AssetIds
from haylen.content.content_tool import ContentTool
from haylen.content.imported_models import ImportedModels
from haylen.content.model_tool import ModelTool
from haylen.content.prepared_assets import PreparedAssets
from haylen.core.tooling_context import ToolingContext
from haylen.model.package_layout import PackageLayout
from haylen.model.selected_sdk import SelectedSdk
from haylen.shaders.app_shaders import AppShaders


class PackageAssets:
    """The assets of a package that the tooling makes from its files before anything reads it: the compiled shaders, the models of other formats that Blender converts into glTF, the assets that the model tool prepares by the profiles of `haylen.json` and the index of the ids of the assets."""

    def __init__(self, context: ToolingContext, content_tool: ContentTool, model_tool: ModelTool, sdk: SelectedSdk | None = None) -> None:
        self.context = context
        self.content_tool = content_tool
        self.model_tool = model_tool
        self.sdk = sdk

    def update(self, layout: PackageLayout) -> None:
        """Brings the assets of the package up to date, each one only when what it is made from changed."""
        shaders = AppShaders(self.context, self.content_tool.shader_features(layout.folder), self.sdk)
        shaders.update(layout)
        ImportedModels(self.context).update(layout)
        PreparedAssets(self.context, self.model_tool, shaders).update(layout)
        AssetIds.update(layout)
