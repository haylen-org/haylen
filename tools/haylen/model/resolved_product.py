from dataclasses import dataclass
from pathlib import Path

from haylen.model.app_manifest import AppManifest
from haylen.model.configuration import Configuration
from haylen.model.engine_sections import EngineSections
from haylen.model.package_layout import PackageLayout
from haylen.model.product_request import ProductRequest
from haylen.model.resolved_plugin import ResolvedPlugin
from haylen.model.resolved_project import ResolvedProject
from haylen.model.xr_runtime import XrRuntime


@dataclass(frozen=True)
class ResolvedProduct:
    """The product that one request builds, such as an APK for several Android ABIs or a universal macOS app: one resolved project per effective target, and an identity of the aggregate that differs from the identity of each target. The targets of one product share the app, its platform and its plugins, and only their architecture and SDK slice differ."""

    request: ProductRequest
    backend: str
    identity: str
    projects: tuple[ResolvedProject, ...]
    # The content tool of this machine, which writes the shader packages of 3D of the product and the protected release of a Release product. The pipeline locates it once the resolution succeeded, and a product that only the resolver made holds none.
    content_tool: Path | None
    # The model tool of this machine, which converts the OpenEXR images of the product into textures, located with the content tool.
    model_tool: Path | None

    @property
    def app(self) -> AppManifest:
        return self.projects[0].app

    @property
    def package(self) -> PackageLayout:
        return self.projects[0].package

    @property
    def platform(self) -> str:
        return self.projects[0].platform

    @property
    def target_name(self) -> str:
        return self.request.target

    @property
    def configuration(self) -> Configuration:
        return self.request.configuration

    @property
    def plugins(self) -> tuple[ResolvedPlugin, ...]:
        return self.projects[0].plugins

    @property
    def primary(self) -> ResolvedProject:
        """The project of the first architecture, whose values every target of the product shares."""
        return self.projects[0]

    @property
    def uses_open_xr(self) -> bool:
        """Whether the app turns on `xr.openXr`, which reaches the XR runtime of the system through OpenXR on Windows, Linux and Android."""
        return self.app.section("xr").get("openXr", False) is True

    def require_open_xr(self) -> None:
        """Fails, for an app that turns on `xr.openXr`, when the SDK of a project compiles no runtime `openXr`, which the backends of Windows, Linux and Android check before they write a project."""
        if not self.uses_open_xr:
            return
        for project in self.projects:
            project.require_xr_runtime(XrRuntime.OPEN_XR, "xr.openXr")

    def describe(self) -> dict[str, object]:
        return {
            "app": {
                "folder": str(self.app.folder),
                "name": self.app.name,
                "identifier": self.app.identifier,
                "identifierGenerated": self.app.identifier_generated,
                "version": self.app.version,
                "build": self.app.build,
                "category": self.app.category.value if self.app.category is not None else None,
                "kind": self.app.kind_name,
            },
            "profile": {"name": self.app.profile.name, "formats": list(self.app.profile.formats)} if self.app.profile is not None else None,
            "backend": self.backend,
            "identity": self.identity,
            "targets": [project.describe() for project in self.projects],
            "engineSections": EngineSections.describe(self.app),
        }
