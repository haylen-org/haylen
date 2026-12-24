import pytest

from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.extensions.backend_registry import BackendRegistry
from haylen.model.configuration import Configuration
from haylen.sdk.sdk_builder import SdkBuilder
from tests.support.fake_backend import FakeBackend
from tests.support.fake_port import FakePort
from tests.support.tooling_fixture import ToolingFixture


class SdkBuilderTest:
    """An engine port builds a dynamic runtime or its slices alone only when it declares the operation, and asking another port for one stops before anything builds."""

    @pytest.mark.parametrize(("option", "problem"), [("dynamic_runtime", "builds no dynamic runtime"), ("slices_only", "builds no parts apart from its slices")])
    def test_refuses_what_the_port_does_not_declare(self, tmp_path, option, problem):
        fixture = ToolingFixture(tmp_path)
        registry = BackendRegistry(fixture.context, [("FakeBackend", lambda: FakeBackend)], [("FakePort", lambda: FakePort)])

        with pytest.raises(UnsupportedTargetError, match=f'The engine port "fake" {problem}'):
            SdkBuilder(fixture.context, registry).build(("fake",), Configuration.RELEASE, None, tmp_path / "sdk", **{option: True})
