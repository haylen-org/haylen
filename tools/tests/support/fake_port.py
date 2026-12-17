from types import MappingProxyType

from haylen.extensions.engine_port import EnginePort
from haylen.model.environment_report import EnvironmentReport
from haylen.model.port_description import PortDescription
from haylen.model.port_target import PortTarget
from haylen.model.sdk_manifest import SdkManifest
from haylen.model.sdk_request import SdkRequest
from haylen.model.target_environment import TargetEnvironment


class FakePort(EnginePort):
    """An engine port of the tests whose target has another name than the device target of the fake backend, since a port and a backend match by what they describe, never by name."""

    CAPABILITIES = frozenset({"dynamicLibraries"})

    @staticmethod
    def variant(name: str, capabilities: frozenset[str]) -> type:
        return type(name, (FakePort,), {"CAPABILITIES": capabilities})

    def describe(self) -> PortDescription:
        abis = MappingProxyType({"arm64": "fake-arm64", "x86_64": "fake-x86_64"})
        target = PortTarget("fake-device", "fakeos", TargetEnvironment.DEVICE, abis, "fakecc", "libfake", "1.0", ("fakeGl",), (), self.CAPABILITIES)
        return PortDescription("fake", 1, "1.0.0", (target,), (), ())

    def check_environment(self, target: str) -> EnvironmentReport:
        return EnvironmentReport((), ())

    def build_sdk(self, request: SdkRequest) -> SdkManifest:
        raise NotImplementedError
