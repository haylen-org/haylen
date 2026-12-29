from abc import ABC, abstractmethod
from collections.abc import Callable, Mapping

from haylen.core.errors.missing_operation_error import MissingOperationError
from haylen.core.tooling_context import ToolingContext
from haylen.model.app_manifest import AppManifest
from haylen.model.build_product import BuildProduct
from haylen.model.device import Device
from haylen.model.environment_report import EnvironmentReport
from haylen.model.launch_request import LaunchRequest
from haylen.model.package_request import PackageRequest
from haylen.model.platform_description import PlatformDescription
from haylen.model.prebuild_request import PrebuildRequest
from haylen.model.prebuilt_library import PrebuiltLibrary
from haylen.model.prepared_project import PreparedProject
from haylen.model.product_folders import ProductFolders
from haylen.model.resolved_product import ResolvedProduct
from haylen.model.signing_request import SigningRequest
from haylen.model.start_check_request import StartCheckRequest
from haylen.model.target import Target
from haylen.model.ui_test_request import UiTestRequest
from haylen.model.verification_report import VerificationReport


class PlatformBackend(ABC):
    """The contract of a backend, which turns a resolved product into a native project, builds it with the native tools of its platform, verifies what it built and, where it declares the operations, lists devices, runs, packages, signs and tests apps, checks how they start and builds the prebuilt engine parts of plugins. A backend registers itself through the entry point group `haylen.backends`, the internal ones like any other, and the core reaches it only through this contract. Its failures are the typed errors of `haylen.core.errors`, and none of them means that another backend should try."""

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    @abstractmethod
    def describe(self) -> PlatformDescription:
        """Declares the targets, operations, tools, contribution types and settings of the backend. It never touches the machine."""

    @abstractmethod
    def check_environment(self, target: Target) -> EnvironmentReport:
        """Finds the tools that a target needs on this machine, without downloading proprietary SDKs or accepting licenses."""

    @abstractmethod
    def check_app(self, app: AppManifest, target: str) -> None:
        """Fails when a choice of `haylen.json` contradicts a target of the backend, such as an app for iPhones alone and the Mac Catalyst app, before the SDK or the app builds."""

    @abstractmethod
    def prepare(self, product: ResolvedProduct, folders: ProductFolders) -> PreparedProject:
        """Generates the native project of a product into its folders, the same way for the same inputs, writing only what changed."""

    @abstractmethod
    def build(self, prepared: PreparedProject) -> BuildProduct:
        """Builds a prepared project with the native tools of the platform."""

    @abstractmethod
    def verify(self, product: BuildProduct) -> VerificationReport:
        """Examines a built product for what only this platform knows, such as its architectures, metadata, bundles and modules."""

    def prebuild(self, request: PrebuildRequest) -> tuple[PrebuiltLibrary, ...]:
        """Builds the engine part of a plugin for a target into the binaries that its apps link and its players load, each one checked by the rules of `EnginePartSymbols`, for `haylen plugin package`."""
        raise MissingOperationError(f'The backend "{self.describe().name}" builds no prebuilt engine parts.')

    def devices(self) -> tuple[Device, ...]:
        raise MissingOperationError(f'The backend "{self.describe().name}" lists no devices.')

    def run_architectures(self, target: str, device: str | None) -> tuple[str, ...] | None:
        """The architectures that `app run` builds for the device that it plays on, by the identifier that `haylen devices` lists or the default device of the target, such as the ABI of an Android device, or None for the default architectures of the target, which already hold only what the devices of most targets run. An `--architecture` of the command wins over them."""
        return None

    def run(self, product: BuildProduct, launch: LaunchRequest) -> None:
        raise MissingOperationError(f'The backend "{self.describe().name}" does not run apps.')

    def package_architectures(self, target: str) -> tuple[str, ...] | None:
        """The architectures that `app package` builds, such as both of the Mac, which a run on one machine does not need, or None for the default architectures of the target. An `--architecture` of the command wins over them."""
        return None

    def check_package(self, product: ResolvedProduct, request: PackageRequest) -> None:
        """Fails for a request that the backend cannot package, such as a format that needs an option or a credential that the machine lacks, before anything builds."""
        return

    def package(self, product: BuildProduct, request: PackageRequest) -> tuple[str, ...]:
        raise MissingOperationError(f'The backend "{self.describe().name}" does not package apps.')

    def sign(self, request: SigningRequest) -> tuple[str, ...]:
        raise MissingOperationError(f'The backend "{self.describe().name}" does not create signing keys.')

    def test(self, request: UiTestRequest, build: Callable[[tuple[str, ...] | None], BuildProduct]) -> Mapping[str, object]:
        """Runs the UI tests of an app on a device of its target and returns what they ran on. The backend first checks what it can before anything builds, then calls `build` once with the architectures of the device that the tests run on, or None for those of the request, which resolves, prepares, builds and verifies the product."""
        raise MissingOperationError(f'The backend "{self.describe().name}" runs no UI tests.')

    def check(self, request: StartCheckRequest, build: Callable[[tuple[str, ...] | None], BuildProduct]) -> Mapping[str, object]:
        """Checks that an app starts and ends as it should on a device of its target and returns what it checked. The backend first checks what it can before anything builds, then calls `build` once as `test` does."""
        raise MissingOperationError(f'The backend "{self.describe().name}" checks no start of apps.')
