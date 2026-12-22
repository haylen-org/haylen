from types import MappingProxyType

from haylen.extensions.contract import Contract
from haylen.extensions.engine_port import EnginePort
from haylen.model.capability import Capability
from haylen.model.engine_target import EngineTarget
from haylen.model.environment_report import EnvironmentReport
from haylen.model.port_description import PortDescription
from haylen.model.sdk_manifest import SdkManifest
from haylen.model.sdk_request import SdkRequest
from haylen.model.target import Target
from haylen.model.target_environment import TargetEnvironment
from haylen.model.xr_runtime import XrRuntime


class FakePort(EnginePort):
    """An engine port of the tests whose target has another name than the device target of the fake backend, since a port and a backend match by what they describe, never by name."""

    CAPABILITIES = frozenset({Capability.DYNAMIC_LIBRARIES})

    @staticmethod
    def variant(name: str, capabilities: frozenset[Capability]) -> type:
        return type(name, (FakePort,), {"CAPABILITIES": capabilities})

    def describe(self) -> PortDescription:
        abis = MappingProxyType({"arm64": "fake-arm64", "x86_64": "fake-x86_64"})
        target = Target(name="fake-device", system="fakeos", environment=TargetEnvironment.DEVICE, architectures=abis, toolchain="fakecc", minimum_system_version="1.0")
        engine = EngineTarget(target=target, runtime="libfake", graphics_apis=("fakeGl",), shader_languages=(), xr_runtimes=XrRuntime.WINDOW, capabilities=self.CAPABILITIES)
        return PortDescription(name="fake", contract=Contract.ENGINE_PORT, version="1.0.0", targets=(engine,), tools=(), host_tools=(), operations=frozenset())

    def check_environment(self, target: str) -> EnvironmentReport:
        return EnvironmentReport(tools=(), problems=())

    def build_sdk(self, request: SdkRequest) -> SdkManifest:
        raise NotImplementedError
