from collections.abc import Mapping
from pathlib import Path, PurePosixPath
from typing import ClassVar

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.core_contributions import CoreContributions
from haylen.model.resolved_product import ResolvedProduct
from haylen.native.product_binary import ProductBinary
from haylen.native.xc_framework import XcFramework
from haylen.pipeline.generated_tree import GeneratedTree
from haylen.platforms.apple.xcode_target import XcodeTarget
from haylen.resolution.product_contributions import ProductContributions
from haylen.resolution.product_licenses import ProductLicenses


class AppleProductFiles:
    """The binaries and files that the plugins of an Apple app put into its bundle, with the notices of what the app ships. A library is a Mach-O file, a framework or an xcframework, whose slice of the target the backend checks, and the app embeds and signs a dynamic one and links a static one, as the type of its Mach-O file says. The files join the resources of the bundle, the notices in the folder `licenses/`, and a helper executable of macOS lies in `Contents/Helpers`, signed with the app and its hardened runtime. An Apple app links one file for all its architectures, so a binary names one file that holds them all."""

    FILES = "PluginFiles"
    HELPERS = "PluginHelpers"
    # The names at the root of the resources that the system or Xcode gives the bundle.
    SYSTEM_NAMES = frozenset({"Info.plist", "Frameworks", "PlugIns", "Extensions", "_CodeSignature", "SC_Info", "PrivacyInfo.xcprivacy", "Assets.car", ProductLicenses.FOLDER})
    VERIFY_SECONDS: ClassVar[float] = 120

    def __init__(self, context: ToolingContext, product: ResolvedProduct, target: XcodeTarget, tree: GeneratedTree) -> None:
        self.context = context
        self.product = product
        self.target = target
        self.tree = tree

    def dependencies(self) -> list[dict]:
        """The libraries as dependencies of the XcodeGen spec, each embedded and signed when it is dynamic."""
        dependencies = []
        shipped: dict[str, str] = {}
        for library in self.binaries(CoreContributions.PRODUCT_LIBRARY):
            owners = ProductContributions.title(CoreContributions.PRODUCT_LIBRARY, library)
            if library.source.name in shipped:
                raise InvalidManifestError(f'The {shipped[library.source.name]} and the {owners} both ship a file named "{library.source.name}". Keep only one of them.')
            shipped[library.source.name] = owners
            binary = self.slice(library)
            self.verify_signature(library)
            dynamic = ProductBinary.is_dynamic(binary)
            if dynamic and not self.target.runs_on_mac and binary.suffix != ".framework":
                raise InvalidManifestError(
                    f"The {owners} is a dynamic library outside a framework, which {self.target.xcode_platform} loads only from a framework. Ship it as a framework or an xcframework."
                )
            dependencies.append({"framework": str(library.source), "embed": dynamic, "codeSign": dynamic} if dynamic else {"framework": str(library.source), "embed": False})
        return dependencies

    def sources(self, taken: Mapping[str, str]) -> list[dict]:
        """The files, the notices and the helpers as sources of the XcodeGen spec that build phases copy into the bundle, where `taken` names the owner of every name at the root of the resources that the app already holds."""
        sources = []
        for item in ProductContributions.files(self.product.primary):
            root = item.name.split("/", 1)[0]
            owner = taken.get(root, "the system" if root in AppleProductFiles.SYSTEM_NAMES else None)
            if owner is not None:
                title = ProductContributions.title(CoreContributions.PRODUCT_FILE, item)
                raise InvalidManifestError(f'The {title} lies at "{root}" of the resources of the app, which {owner} holds. Give it another destination.')
            sources.append(self.copied(f"{AppleProductFiles.FILES}/{item.name}", item, "resources", str(PurePosixPath(item.name).parent)))
        for relative, content in ProductLicenses.files(self.product).items():
            self.tree.write_bytes(relative, content)
        sources.append({"path": str(self.tree.root / ProductLicenses.FOLDER), "type": "folder", "buildPhase": "resources"})
        for helper in self.binaries(CoreContributions.HELPER_EXECUTABLE):
            source = self.copied(f"{AppleProductFiles.HELPERS}/{helper.name}", helper, "wrapper", "Contents/Helpers")
            source["attributes"] = ["CodeSignOnCopy"]
            sources.append(source)
        return sources

    def copied(self, relative: str, placed: ProductContributions.Placed, destination: str, subpath: str) -> dict:
        """A file that the preparation copies into the project under its name in the product, and that a phase of the build copies into the bundle."""
        path = self.tree.copy(relative, placed.source)
        phase: dict = {"destination": destination}
        if subpath not in ("", "."):
            phase["subpath"] = subpath
        return {"path": str(path), "buildPhase": {"copyFiles": phase}, "group": "Plugins"}

    def binaries(self, kind: str) -> list[ProductContributions.Placed]:
        """The binaries of a kind, each with the one file that every architecture of the product takes, whose xcframework slices the backend checks for every architecture."""
        chosen: dict[str, ProductContributions.Placed] = {}
        for project in self.product.projects:
            for binary in ProductContributions.binaries(project, kind):
                earlier = chosen.setdefault(binary.name, binary)
                if earlier.source != binary.source:
                    title = ProductContributions.title(kind, binary)
                    raise InvalidManifestError(
                        f'The {title} names other files for other architectures, while an Apple app links one file for all its architectures. Give it one "file" that holds them all, such as an xcframework.'
                    )
                if binary.source.suffix == ".xcframework":
                    ProductBinary.check(self.slice(binary), project.target, ProductContributions.title(kind, binary))
        return list(chosen.values())

    def slice(self, library: ProductContributions.Placed) -> Path:
        """The binary of a library for the target, which an xcframework holds in the slice of the platform and the variant of the target."""
        if library.source.suffix != ".xcframework":
            return library.source
        found = XcFramework.library(library.source, self.target.xcframework_platform, self.target.xcframework_variant)
        if found is None:
            title = ProductContributions.title(CoreContributions.PRODUCT_LIBRARY, library)
            raise InvalidManifestError(
                f'The xcframework of the {title} has no slice for "{self.target.name}". Ask its vendor for one that holds it, or leave "{self.target.name}" out of the platforms of the contribution.'
            )
        return found

    def verify_signature(self, library: ProductContributions.Placed) -> None:
        """Verifies the signature of a framework that its vendor signed, so a framework that changed after its vendor signed it never reaches an app."""
        signed = any((library.source / folder / "_CodeSignature").is_dir() for folder in ("", "Versions/Current"))
        if library.source.suffix not in ProductContributions.BUNDLES or not signed:
            return
        answer = self.context.process.attempt(["codesign", "--verify", "--strict", library.source], seconds=AppleProductFiles.VERIFY_SECONDS)
        if answer.code != 0:
            title = ProductContributions.title(CoreContributions.PRODUCT_LIBRARY, library)
            raise InvalidManifestError(
                f"The signature of the {title} `{Repository.shown(library.source)}` does not verify, so the framework changed after its vendor signed it. Take it again from its vendor."
            )
