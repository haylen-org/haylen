from types import MappingProxyType

from haylen.extensions.contract import Contract
from haylen.extensions.platform_backend import PlatformBackend
from haylen.model.app_kind import AppKind
from haylen.model.app_manifest import AppManifest
from haylen.model.app_target import AppTarget
from haylen.model.build_product import BuildProduct
from haylen.model.capability import Capability
from haylen.model.contribution_type import ContributionType
from haylen.model.environment_report import EnvironmentReport
from haylen.model.merge_mode import MergeMode
from haylen.model.operation import Operation
from haylen.model.override_section import OverrideSection
from haylen.model.platform_description import PlatformDescription
from haylen.model.plugin_part import PluginPart
from haylen.model.prepared_project import PreparedProject
from haylen.model.product_folders import ProductFolders
from haylen.model.resolved_product import ResolvedProduct
from haylen.model.target import Target
from haylen.model.target_environment import TargetEnvironment
from haylen.model.verification_report import VerificationReport


class FakeBackend(PlatformBackend):
    """A backend of the tests that declares the platform `fake` with a device target of two architectures and a simulator target, a few contribution types of each merge mode, the section `fake` and, unless `DEVELOPMENT_ENVIRONMENT` is false, the development environment of its runs. It never builds, since the tests of the core check only what reaches a backend."""

    PLATFORM = "fake"
    CONTRACT = Contract.BACKEND
    FAILURE: str | None = None
    DEVELOPMENT_ENVIRONMENT = True

    @staticmethod
    def variant(name: str, **attributes: object) -> type:
        """Returns a backend class of another name with other class attributes, such as another `CONTRACT` or a `FAILURE` that its description raises."""
        return type(name, (FakeBackend,), attributes)

    def describe(self) -> PlatformDescription:
        if self.FAILURE is not None:
            raise RuntimeError(self.FAILURE)
        platforms = frozenset({FakeBackend.PLATFORM})
        package = {
            "type": "object",
            "additionalProperties": False,
            "required": ["url", "version"],
            "properties": {"url": {"type": "string"}, "version": {"type": "string"}, "products": {"type": "array", "items": {"type": "string"}}},
        }
        dictionary = {"type": "object", "additionalProperties": False, "required": ["values"], "properties": {"values": {"type": "object"}}}
        exclusive = {"type": "object", "properties": {"packs": {"type": "array"}}}
        types = {
            "fake.package": ContributionType(
                name="fake.package", platforms=platforms, schema=MappingProxyType(package), identity=("url",), merge=MergeMode.UNIQUE, description="A package.", joined=("products",)
            ),
            "fake.settings": ContributionType(name="fake.settings", platforms=platforms, schema=MappingProxyType(dictionary), identity=(), merge=MergeMode.DICTIONARY, description="Settings."),
            "fake.packs": ContributionType(name="fake.packs", platforms=platforms, schema=MappingProxyType(exclusive), identity=(), merge=MergeMode.EXCLUSIVE, description="Packs."),
        }
        section = {
            "type": "object",
            "additionalProperties": False,
            "properties": {"settings": {"type": "object"}, "signing": {"type": "string"}, "screens": {"type": "array", "default": ["small", "large"]}},
        }
        sections = {
            "fake": OverrideSection(
                name="fake", platforms=platforms, schema=MappingProxyType(section), contribution_keys=MappingProxyType({"settings": "fake.settings"}), description="The fake platform."
            )
        }
        targets = (
            FakeBackend.target("fake", TargetEnvironment.DEVICE, {"arm64": "fake-arm64", "x86_64": "fake-x86_64"}, ("arm64",)),
            FakeBackend.target("fake-simulator", TargetEnvironment.SIMULATOR, {"arm64": "fake-arm64"}, ("arm64",)),
        )
        operations = frozenset({Operation.PREPARE, Operation.BUILD, Operation.VERIFY})
        return PlatformDescription(
            name="fake",
            contract=self.CONTRACT,
            version="1.0.0",
            targets=targets,
            operations=operations,
            tools=(),
            contribution_types=MappingProxyType(types),
            plugin_parts=MappingProxyType({PluginPart.ENGINE: platforms}),
            override_sections=MappingProxyType(sections),
            development_environment=platforms if self.DEVELOPMENT_ENVIRONMENT else frozenset(),
        )

    @staticmethod
    def target(name: str, environment: TargetEnvironment, abis: dict[str, str], defaults: tuple[str, ...]) -> AppTarget:
        return AppTarget(
            target=Target(name=name, system="fakeos", environment=environment, architectures=MappingProxyType(abis), toolchain="fakecc", minimum_system_version="1.0"),
            platform=FakeBackend.PLATFORM,
            default_architectures=defaults,
            kinds=frozenset({AppKind.LUA, AppKind.CPP}),
            hosts=frozenset({"macos", "linux", "windows"}),
            host_default=frozenset(),
            requires=frozenset({Capability.DYNAMIC_LIBRARIES}),
            release_profile="fake",
            description=f"The fake {environment.value}.",
        )

    def check_app(self, app: AppManifest, target: str) -> None:
        """Every app suits the targets of this backend, whatever `haylen.json` chooses."""

    def check_environment(self, target: Target) -> EnvironmentReport:
        return EnvironmentReport(tools=(), problems=())

    def prepare(self, product: ResolvedProduct, folders: ProductFolders) -> PreparedProject:
        raise NotImplementedError

    def build(self, prepared: PreparedProject) -> BuildProduct:
        raise NotImplementedError

    def verify(self, product: BuildProduct) -> VerificationReport:
        raise NotImplementedError
