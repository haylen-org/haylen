from collections.abc import Callable, Mapping

from haylen.content.release_package import ReleasePackage
from haylen.content.release_tool import ReleaseTool
from haylen.core.repository import Repository
from haylen.extensions.contract import Contract
from haylen.extensions.platform_backend import PlatformBackend
from haylen.model.app_kind import AppKind
from haylen.model.app_manifest import AppManifest
from haylen.model.app_target import AppTarget
from haylen.model.build_product import BuildProduct
from haylen.model.configuration import Configuration
from haylen.model.environment_report import EnvironmentReport
from haylen.model.launch_request import LaunchRequest
from haylen.model.operation import Operation
from haylen.model.platform_description import PlatformDescription
from haylen.model.prebuild_request import PrebuildRequest
from haylen.model.prebuilt_library import PrebuiltLibrary
from haylen.model.prepared_project import PreparedProject
from haylen.model.product_component import ProductComponent
from haylen.model.product_folders import ProductFolders
from haylen.model.resolved_product import ResolvedProduct
from haylen.model.start_check_request import StartCheckRequest
from haylen.model.target import Target
from haylen.model.ui_test_request import UiTestRequest
from haylen.model.verification_report import VerificationReport
from haylen.native.symbol_files import SymbolFiles
from haylen.pipeline.generated_tree import GeneratedTree
from haylen.pipeline.preparation import Preparation
from haylen.platforms.web.web_addresses import WebAddresses
from haylen.platforms.web.web_app_check import WebAppCheck
from haylen.platforms.web.web_contributions import WebContributions
from haylen.platforms.web.web_icon import WebIcon
from haylen.platforms.web.web_launcher import WebLauncher
from haylen.platforms.web.web_platform import WebPlatform
from haylen.platforms.web.web_prebuild import WebPrebuild
from haylen.platforms.web.web_project import WebProject
from haylen.platforms.web.web_runtime import WebRuntime
from haylen.platforms.web.web_site import WebSite
from haylen.platforms.web.web_ui_tests import WebUiTests
from haylen.platforms.web.web_verifier import WebVerifier
from haylen.resolution.toolchain_requirements import ToolchainRequirements
from haylen.toolchains.build_tools import BuildTools


class WebBackend(PlatformBackend):
    """The backend of the target `web`, which makes the site of an app that a browser runs through WebGPU or WebGL2. Every build of an app links a runtime of its own against the web SDK with Emscripten, a Debug build with the zipped package of the app and a Release build with the protected release of the app, whose content streams by range from `app/` of the site, and its bootstrap. The run serves the site, in development with the development server on the same port."""

    NAME = "web"
    VERSION = Repository.engine_version()

    def describe(self) -> PlatformDescription:
        target = AppTarget(
            target=WebPlatform.TARGET,
            platform=WebPlatform.PLATFORM,
            default_architectures=(WebPlatform.ARCHITECTURE,),
            kinds=frozenset({AppKind.LUA, AppKind.CPP}),
            hosts=frozenset({"macos", "windows", "linux"}),
            host_default=frozenset(),
            requires=frozenset(),
            release_profile=WebPlatform.RELEASE_PROFILE,
            description="A site that runs the app in a browser through WebGPU or WebGL2.",
        )
        operations = frozenset({Operation.PREPARE, Operation.BUILD, Operation.VERIFY, Operation.PREBUILD, Operation.RUN, Operation.TEST, Operation.CHECK})
        return PlatformDescription(
            name=WebBackend.NAME,
            contract=Contract.BACKEND,
            version=WebBackend.VERSION,
            targets=(target,),
            operations=operations,
            tools=("cmake", "ninja", "Emscripten"),
            contribution_types=WebContributions.types(),
            plugin_parts=WebContributions.parts(),
            override_sections=WebContributions.sections(),
            development_environment=WebContributions.PLATFORMS,
        )

    def check_app(self, app: AppManifest, target: str) -> None:
        """Every app suits the targets of this backend, whatever `haylen.json` chooses."""

    def check_environment(self, target: Target) -> EnvironmentReport:
        """Needs CMake and Ninja to link a runtime. Emscripten installs on the first build that links one."""
        return EnvironmentReport(tools=(BuildTools.CMAKE.status(self.context.process), BuildTools.NINJA.status(self.context.process)), problems=())

    def prepare(self, product: ResolvedProduct, folders: ProductFolders) -> PreparedProject:
        """Generates the site project, after the staged package in Debug, or the protected release with its bootstrap in Release, which the content tool builds every time, since the keys of the app are no input of the preparation."""
        ToolchainRequirements.check(product.primary, WebContributions.toolchain())
        preparation = Preparation(self.context, product, folders, WebBackend.NAME, WebBackend.VERSION, WebProject.TEMPLATE)
        release = product.configuration is Configuration.RELEASE
        content = None
        bootstrap = None
        if release:
            releases = ReleaseTool.of(self.context, product)
            content = releases.build(ReleasePackage.of(product), WebPlatform.RELEASE_PROFILE, product.request.previous_release).shipped
            bootstrap = releases.bootstrap_source(product.app, WebPlatform.RELEASE_PROFILE)
        elif preparation.is_current() and folders.package.is_dir():
            return preparation.unchanged(folders.project)
        else:
            content = product.package.stage(folders.package)

        tree = GeneratedTree(folders.project)
        WebProject(product, content, bootstrap, WebIcon.files(self.context, product)).write(tree)
        return preparation.finish(tree, folders.project)

    def build(self, prepared: PreparedProject) -> BuildProduct:
        """Makes the site in the products of the product with the runtime that Emscripten links from the CMake project of the site, or with that of the web player for a request that asks for it."""
        resolved = prepared.product
        folders = prepared.folders
        runtime = WebRuntime(self.context)
        release = None
        release_files: tuple[str, ...] = ()
        page_runtime = runtime.files(prepared)
        if resolved.configuration is Configuration.RELEASE:
            releases = ReleaseTool.of(self.context, resolved)
            source = ReleasePackage.of(resolved)
            release = ReleaseTool.last(resolved.app, WebPlatform.RELEASE_PROFILE)
            release_files = releases.app_files(source, release)

        site = WebSite(self.context, prepared.project, folders.products)
        site.assemble(page_runtime, release, release_files)
        if release is not None:
            site.minify()
            WebAddresses(folders.products).write()
        components = tuple(ProductComponent(target=project.target, path=folders.products / "haylen.wasm", kind="runtime") for project in resolved.projects)
        auxiliary = ()
        if release is not None:
            auxiliary = (SymbolFiles.place(folders.symbols, runtime.symbol_files(folders)),)
        return BuildProduct(prepared=prepared, path=folders.products, kind="site", components=components, auxiliary=auxiliary)

    def verify(self, product: BuildProduct) -> VerificationReport:
        return WebVerifier(self.context).verify(product)

    def prebuild(self, request: PrebuildRequest) -> tuple[PrebuiltLibrary, ...]:
        return WebPrebuild(self.context).build(request)

    def run(self, product: BuildProduct, launch: LaunchRequest) -> None:
        WebLauncher(self.context).run(product, launch)

    def test(self, request: UiTestRequest, build: Callable[[tuple[str, ...] | None], BuildProduct]) -> Mapping[str, object]:
        return WebUiTests(self.context).run(request, build)

    def check(self, request: StartCheckRequest, build: Callable[[tuple[str, ...] | None], BuildProduct]) -> Mapping[str, object]:
        return WebAppCheck(self.context).run(request, build)
