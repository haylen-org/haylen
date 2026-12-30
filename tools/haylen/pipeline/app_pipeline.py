import dataclasses
import functools
from collections.abc import Mapping
from dataclasses import dataclass
from pathlib import Path

from haylen.content.content_tool import ContentTool
from haylen.content.empty_rules import EmptyRules
from haylen.content.model_tool import ModelTool
from haylen.content.package_assets import PackageAssets
from haylen.content.release_package import ReleasePackage
from haylen.content.shader_packages import ShaderPackages
from haylen.content.unused_3d import Unused3D
from haylen.core.errors.incompatible_sdk_error import IncompatibleSdkError
from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.extensions.backend_registry import BackendRegistry
from haylen.extensions.platform_backend import PlatformBackend
from haylen.model.app_manifest import AppManifest
from haylen.model.build_product import BuildProduct
from haylen.model.configuration import Configuration
from haylen.model.launch_request import LaunchRequest
from haylen.model.operation import Operation
from haylen.model.package_request import PackageRequest
from haylen.model.prepared_project import PreparedProject
from haylen.model.product_folders import ProductFolders
from haylen.model.product_request import ProductRequest
from haylen.model.resolved_product import ResolvedProduct
from haylen.model.sdk_manifest import SdkManifest
from haylen.model.signing_request import SigningRequest
from haylen.model.start_check_request import StartCheckRequest
from haylen.model.ui_test_request import UiTestRequest
from haylen.model.verification_report import VerificationReport
from haylen.pipeline.generic_verifier import GenericVerifier
from haylen.pipeline.product_record import ProductRecord
from haylen.pipeline.report_printer import ReportPrinter
from haylen.pipeline.tool_assets import ToolAssets
from haylen.pipeline.tool_steps import ToolSteps
from haylen.pipeline.ui_test_server import UiTestServer
from haylen.resolution.plugin_lock import PluginLock
from haylen.resolution.plugin_resolver import PluginResolver
from haylen.resolution.plugin_source import PluginSource
from haylen.resolution.project_resolver import ProjectResolver
from haylen.sdk.host_tools import HostTools
from haylen.sdk.sdk_builder import SdkBuilder
from haylen.sdk.sdk_catalog import SdkCatalog
from haylen.sdk.sdk_selector import SdkSelector
from haylen.shaders.metal_libraries import MetalLibraries


@dataclass(frozen=True)
class AppPipeline:
    """The one pipeline of every app, Lua or C++, on every target: the manifest, the target and its operations, the plugins of the target, the SDK, the resolved product, then the preparation, the build, the verification and the launch by the backend of the target. Each step checks that the backend declares the operation before it calls it, and the commands call these steps instead of any backend directly."""

    # What the step of an SDK that an app command builds tells the developer, since its first build compiles the whole engine.
    SDK_BUILD_NOTE = "No installed SDK holds the engine of these sources for the target, so the command builds it once before the app. A first build compiles the whole engine, which takes about ten minutes with a warm compiler cache and up to an hour without one, and a later build compiles only what changed."

    # What the step of the SDK of this machine that a Release build builds tells the developer.
    HOST_TOOLS_NOTE = "No installed SDK of these sources holds the content tool and the model tool of this machine, which write the shader packages of 3D and the textures of every build and the protected release of a Release build, so the command builds the SDK that carries them once before the app. A first build compiles the whole engine, which takes about ten minutes with a warm compiler cache and up to an hour without one, and a later build compiles only what changed."

    context: ToolingContext
    registry: BackendRegistry

    def resolve(self, request: ProductRequest, *, build_sdk: bool) -> ResolvedProduct:
        """Resolves the product of a request, its target, plugins and contributions, before anything builds, so a project with a problem fails at once. When only the SDK stops the resolution, a command that builds the app builds the SDK of the architectures that no installed SDK of the current engine sources holds, through the engine port, as `haylen sdk build` does, and resolves again, while a command that only reads the product, such as `project inspect`, stops at the missing SDK. A command that builds also builds the SDK of this machine that carries the content tool and the model tool when no installed SDK of the current engine sources holds them, since every build writes its shader packages of 3D and its textures with them."""
        product = self.resolve_with_sdk(request, build_sdk)
        if build_sdk:
            self.build_host_tools(request)
        return dataclasses.replace(product, content_tool=self.content_tool().executable, model_tool=self.model_tool().executable)

    def resolve_with_sdk(self, request: ProductRequest, build_sdk: bool) -> ResolvedProduct:
        app = AppManifest.load(request.app_folder, request.profile, self.context.environment)
        for warning in app.warnings:
            self.context.terminal.warning(warning)
        try:
            return self.resolver(app).resolve(request)
        except IncompatibleSdkError:
            missing = self.missing_architectures(request) if build_sdk else ()
            if not missing:
                raise

        SdkBuilder(self.context, self.registry).build((request.target,), request.engine_configuration, missing, None, AppPipeline.SDK_BUILD_NOTE)
        return self.resolver(app).resolve(request)

    def build_host_tools(self, request: ProductRequest) -> None:
        """Builds the SDK of this machine whose engine port carries the content tool and the model tool, in the configuration of the engine, when no installed SDK of the current engine sources holds them, and fails with the sentence of a tool when no installed port carries it."""
        try:
            self.content_tool()
            self.model_tool()
            return
        except IncompatibleSdkError:
            hosts = HostTools.host_targets(self.registry, ContentTool.TOOL.name)
            if not hosts:
                raise

        SdkBuilder(self.context, self.registry).build(hosts[:1], request.engine_configuration, None, None, AppPipeline.HOST_TOOLS_NOTE)

    def resolver(self, app: AppManifest) -> ProjectResolver:
        source = PluginSource(app.folder, PluginLock.load(app.folder), self.context.process, self.context.terminal)
        selector = SdkSelector(self.installed_sdks(), Repository.engine_revision())
        return ProjectResolver(self.registry, PluginResolver(app, source), selector, self.context.environment)

    def installed_sdks(self) -> tuple[SdkManifest, ...]:
        """The installed SDKs that this tooling uses. One that it cannot use, such as one that an older version of Haylen built, serves no target, so a build builds its targets again."""
        return tuple(SdkCatalog(self.context.environment).manifests())

    def missing_architectures(self, request: ProductRequest) -> tuple[str, ...]:
        """Returns the architectures of the request that no installed SDK of the current engine sources holds in the configuration of the engine, which only a build of the SDK makes."""
        description = self.registry.target(request.target)
        selector = SdkSelector(self.installed_sdks(), Repository.engine_revision())
        app = AppManifest.load(request.app_folder, request.profile, self.context.environment)
        return tuple(target.architecture for target in ProjectResolver.targets(description, request, app) if selector.lacks(target, request.engine_configuration))

    def backend(self, product: ResolvedProduct, operation: Operation) -> PlatformBackend:
        return self.target_backend(product.target_name, operation)

    def target_backend(self, target_name: str, operation: Operation) -> PlatformBackend:
        return self.registry.entry_for(target_name, operation).backend

    def require(self, product: ResolvedProduct, operation: Operation) -> None:
        """Fails when the backend of a resolved product lacks an operation that a command ends with, such as running or packaging, before the command prepares or builds anything."""
        self.backend(product, operation)

    def check_environment(self, product: ResolvedProduct) -> None:
        """Fails before any native tool runs when this machine lacks a tool that the targets of the product need."""
        backend = self.registry.entry(product.target_name).backend
        for project in product.projects:
            report = backend.check_environment(project.target)
            if not report.ready:
                lines = "\n".join(f"  {problem}" for problem in report.missing)
                raise MissingToolchainError(f'This machine lacks what "{product.target_name}" needs. The command "haylen doctor --target {product.target_name}" shows it too:\n{lines}')

    def prepare(self, product: ResolvedProduct) -> PreparedProject:
        backend = self.backend(product, Operation.PREPARE)
        self.check_environment(product)
        ToolAssets(self.context, product).update(product.package)
        self.update_assets(product)
        self.shader_packages().write(product)
        self.context.terminal.step(f'Preparing the project of "{product.app.name}" for "{product.target_name}" in the "{product.configuration.value}" configuration')
        prepared = backend.prepare(product, ProductFolders.of(product.app.folder, product.identity))
        if prepared.changed:
            for note in (*EmptyRules.notes(product.app, product.package), *Unused3D.notes(product.app, product.package)):
                self.context.terminal.note(note)
        return prepared

    def update_assets(self, product: ResolvedProduct) -> None:
        """Brings the assets that the tooling makes for the package of a product up to date, with the Metal libraries of the shaders of the app and its plugins for the kind of device of an Apple product."""
        content_tool = self.content_tool()
        PackageAssets(self.context, content_tool, self.model_tool(), product.primary.sdk).update(product.package)
        library = self.registry.target(product.target_name).metal_library
        if library is not None:
            MetalLibraries(self.context, content_tool.shader_features(product.app.folder)).update(product.package, library)

    def shader_packages(self) -> ShaderPackages:
        """The shader packages of 3D of products, which the content tool of an installed SDK of this machine writes and measures, or fails with the command that builds that SDK."""
        return ShaderPackages(self.context, self.content_tool())

    def content_tool(self) -> ContentTool:
        """The content tool of an installed SDK of this machine, or fails with the command that builds that SDK."""
        return ContentTool.locate(self.context, self.registry)

    def model_tool(self) -> ModelTool:
        """The model tool of an installed SDK of this machine, or fails with the command that builds that SDK."""
        return ModelTool.locate(self.context, self.registry)

    def release_package(self, app_folder: Path, target_name: str, profile: str | None) -> ReleasePackage:
        """The package that `content build` makes the protected release of for a target: the product of the app for the target and the build profile in Release, with the shader packages of 3D that the content tool writes from the SDK of the target first, as a Release build does. It never builds an SDK and stops with the command that builds a missing one."""
        product = self.resolve(ProductRequest(app_folder, target_name, Configuration.RELEASE, Configuration.RELEASE, None, None, profile), build_sdk=False)
        # The protected release brings the other assets of its package up to date itself.
        if self.registry.target(product.target_name).metal_library is not None:
            self.update_assets(product)
        self.shader_packages().write(product)
        return ReleasePackage.of(product)

    def build(self, prepared: PreparedProject) -> BuildProduct:
        backend = self.backend(prepared.product, Operation.BUILD)
        self.context.terminal.step(f'Building "{prepared.product.app.name}" for "{prepared.product.target_name}"')
        product = backend.build(prepared)
        ToolSteps(self.context, prepared.product).build(product)
        ProductRecord.save(product)
        return product

    def last_build(self, product: ResolvedProduct) -> BuildProduct:
        """Returns the product that the last build of a resolved product made, which `app verify` examines without building again."""
        return ProductRecord.load(product, self.registry.entry(product.target_name).description.name)

    def verify(self, product: BuildProduct) -> VerificationReport:
        backend = self.backend(product.prepared.product, Operation.VERIFY)
        report = GenericVerifier.verify(product)
        if report.passed:
            report = report.joined(backend.verify(product))
        symbols = product.prepared.folders.symbols
        if report.passed and product.prepared.product.configuration is Configuration.RELEASE and symbols.is_dir():
            ToolSteps(self.context, product.prepared.product).symbols(symbols)
        return report

    def run_request(self, request: ProductRequest, device: str | None) -> ProductRequest:
        """The request of `app run`, which builds for the device that the app plays on unless the request names its architectures, through the backend of the target when it runs apps. A backend that lists no devices plays the app on this machine, so it takes none."""
        entry = self.registry.entry_for(request.target, Operation.RUN)
        if device is not None and Operation.DEVICES not in entry.description.operations:
            raise UnsupportedTargetError(
                f'The target "{request.target}" runs on this machine, so "app run" takes no "--device" for it. Name the target of the device with "--target", such as "ios-simulator" or "android", or leave out "--device".'
            )
        if request.architectures is not None:
            return request
        architectures = entry.backend.run_architectures(request.target, device)
        return dataclasses.replace(request, architectures=architectures)

    def run(self, product: BuildProduct, launch: LaunchRequest) -> None:
        self.backend(product.prepared.product, Operation.RUN).run(product, launch)

    def package_request(self, request: ProductRequest) -> ProductRequest:
        """The request of `app package`, which builds the architectures that the backend of the target ships unless the request names its own."""
        if request.architectures is not None:
            return request
        backend = self.registry.entry(request.target).backend
        return dataclasses.replace(request, architectures=backend.package_architectures(request.target))

    def require_format(self, product: ResolvedProduct, request: PackageRequest) -> None:
        """Fails before a build for a package that no plugin of the app adds and that the backend of the target cannot make, and for a format that a plugin does not work in."""
        steps = ToolSteps(self.context, product)
        steps.check_format(request.format)
        if request.format not in steps.formats():
            self.backend(product, Operation.PACKAGE).check_package(product, request)

    def package(self, product: BuildProduct, request: PackageRequest) -> tuple[str, ...]:
        """Packages a built product in a format that a plugin adds or else through the backend of its target, after the package steps of the plugins, and signs the packages with the signers of the plugins."""
        steps = ToolSteps(self.context, product.prepared.product)
        files = steps.package(product.path, request)
        if files is None:
            files = self.backend(product.prepared.product, Operation.PACKAGE).package(product, request)
        steps.sign(files, request.format)
        return files

    def test(self, request: UiTestRequest) -> Mapping[str, object]:
        """Runs the UI tests of an app through the backend of its target, which builds the app for the device that the tests run on. The server of the tests, which an app may bring, plays on this machine from the end of the build to the end of the tests, and the devices of Device Farm reach none."""
        backend = self.target_backend(request.product.target, Operation.TEST)
        if request.device_farm:
            return backend.test(request, functools.partial(self.build_verified, request.product))
        with UiTestServer(self.context, self.registry, request.product.app_folder) as server:
            return backend.test(request, functools.partial(self.build_for_tests, server, request.product))

    def build_for_tests(self, server: UiTestServer, request: ProductRequest, architectures: tuple[str, ...] | None) -> BuildProduct:
        """Builds the app that the UI tests drive and then starts the server that they play against."""
        product = self.build_verified(request, architectures)
        server.start()
        return product

    def check(self, request: StartCheckRequest) -> Mapping[str, object]:
        """Checks how an app starts and ends through the backend of its target, which builds the app for the device that the check runs on."""
        backend = self.target_backend(request.product.target, Operation.CHECK)
        return backend.check(request, functools.partial(self.build_verified, request.product))

    def build_verified(self, request: ProductRequest, architectures: tuple[str, ...] | None) -> BuildProduct:
        """Resolves, prepares, builds and verifies the product of a request that a backend tests on a device, for the architectures of the request when it names some, otherwise for those that the backend names, such as the one of the device, or the default architectures of the target for None."""
        if request.architectures is None:
            request = dataclasses.replace(request, architectures=architectures)
        product = self.build(self.prepare(self.resolve(request, build_sdk=True)))
        ReportPrinter.verification(self.verify(product), self.context.terminal, f"`{Repository.shown(product.path)}`")
        return product

    def sign(self, target_name: str, request: SigningRequest) -> tuple[str, ...]:
        """Creates a signing key of an app for a target, which needs no resolved project, through the backend of the target when it declares the operation."""
        return self.target_backend(target_name, Operation.SIGN).sign(request)
