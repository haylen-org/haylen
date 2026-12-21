import pytest

from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.extensions.backend_registry import BackendRegistry
from haylen.model.configuration import Configuration
from haylen.sdk.sdk_builder import SdkBuilder
from tests.support.fake_backend import FakeBackend
from tests.support.fake_port import FakePort
from tests.support.tooling_fixture import ToolingFixture


class SdkBuilderTest:
    """Only an engine port that declares the operation `dynamicRuntime` builds a dynamic runtime, and asking another port for one stops before anything builds."""

    def test_refuses_a_dynamic_runtime_of_a_port_without_one(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        registry = BackendRegistry(fixture.context, [("FakeBackend", lambda: FakeBackend)], [("FakePort", lambda: FakePort)])

        with pytest.raises(UnsupportedTargetError, match='The engine port "fake" builds no dynamic runtime'):
            SdkBuilder(fixture.context, registry).build(("fake",), Configuration.RELEASE, None, tmp_path / "sdk", dynamic_runtime=True)
