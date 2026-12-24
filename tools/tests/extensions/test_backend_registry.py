import dataclasses
import re
import types
from importlib import metadata

import pytest

from haylen.core.errors.incompatible_extension_error import IncompatibleExtensionError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.extensions.backend_registry import BackendRegistry
from haylen.extensions.contract import Contract
from haylen.model.app_kind import AppKind
from haylen.model.core_contributions import CoreContributions
from haylen.model.merge_mode import MergeMode
from haylen.model.platform_description import PlatformDescription
from haylen.model.target_environment import TargetEnvironment
from tests.support.fake_backend import FakeBackend
from tests.support.fake_port import FakePort
from tests.support.tooling_fixture import ToolingFixture


class BackendRegistryTest:
    class StrayBackend(FakeBackend):
        """A backend whose name is not the one its contribution types start with."""

        def describe(self) -> PlatformDescription:
            return dataclasses.replace(super().describe(), name="stray-kit")

    class NoticesBackend(FakeBackend):
        """A second backend of the fake platform, which reads the licenses of the core as every backend does, or with a merge of its own."""

        MERGE = MergeMode.UNIQUE

        def describe(self) -> PlatformDescription:
            kind = CoreContributions.product_types(frozenset({FakeBackend.PLATFORM}), "the notices hold")[CoreContributions.LICENSE]
            types = {kind.name: dataclasses.replace(kind, merge=self.MERGE)}
            return dataclasses.replace(super().describe(), name=type(self).__name__, targets=(), override_sections={}, contribution_types=types)

    def test_finds_a_target_with_its_backend(self, tmp_path):
        registry = ToolingFixture(tmp_path).registry()
        target = registry.target("fake-simulator")
        assert target.target.environment is TargetEnvironment.SIMULATOR
        assert registry.entry("fake-simulator").description.name == "fake"

    def test_refuses_another_contract_version(self, tmp_path):
        registry = ToolingFixture(tmp_path).registry([FakeBackend.variant("OtherContractBackend", CONTRACT=99)])
        with pytest.raises(IncompatibleExtensionError, match=re.escape(f'The backend "OtherContractBackend" implements the backend contract 99, and this tooling implements {Contract.BACKEND}.')):
            registry.target("fake")

    def test_an_extension_that_does_not_load_stops_the_commands_that_need_targets(self, tmp_path):
        registry = ToolingFixture(tmp_path).registry([FakeBackend, FakeBackend.variant("BrokenBackend", FAILURE="its module needs a newer tooling")])
        with pytest.raises(IncompatibleExtensionError, match=re.escape('The backend "BrokenBackend" does not load, since it fails with "RuntimeError: its module needs a newer tooling".')):
            registry.target("fake")

    def test_refuses_two_packages_that_bring_a_backend_of_one_name(self, tmp_path, monkeypatch):
        points = [types.SimpleNamespace(name="fake", load=lambda: FakeBackend), types.SimpleNamespace(name="fake", load=lambda: FakeBackend.variant("Twin"))]
        monkeypatch.setattr(metadata, "entry_points", lambda group: points if group == Contract.BACKEND_GROUP else [])
        registry = BackendRegistry.discover(ToolingFixture(tmp_path).context)
        with pytest.raises(IncompatibleExtensionError, match=re.escape('2 installed packages bring the backend "fake", so nothing tells which one serves its targets.')):
            registry.target("fake")

    def test_refuses_two_backends_of_one_target(self, tmp_path):
        registry = ToolingFixture(tmp_path).registry([FakeBackend, FakeBackend.variant("Twin")])
        with pytest.raises(IncompatibleExtensionError, match=re.escape('The backends "FakeBackend" and "Twin" both declare the target "fake"')):
            registry.target("fake")

    def test_a_backend_names_its_contribution_types_after_itself(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        registry = BackendRegistry(fixture.context, [("stray", lambda: BackendRegistryTest.StrayBackend)], [])
        message = 'The backend "stray" declares the contribution type "fake.package". Its types are types of the core or start with "strayKit.", such as "strayKit.package".'
        with pytest.raises(IncompatibleExtensionError, match=re.escape(message)):
            registry.target("fake")

    def test_backends_of_one_platform_read_a_type_of_the_core_in_one_way(self, tmp_path):
        notices = BackendRegistryTest.NoticesBackend
        registry = ToolingFixture(tmp_path).registry([FakeBackend, notices, type("Shared", (notices,), {})])
        assert registry.target("fake").name == "fake"

        other = type("Other", (notices,), {"MERGE": MergeMode.ACCUMULATE})
        registry = ToolingFixture(tmp_path / "other").registry([FakeBackend, notices, other])
        with pytest.raises(IncompatibleExtensionError, match=re.escape('The backends "NoticesBackend" and "Other" read the contribution type "license" on "fake" in two ways.')):
            registry.target("fake")

    def test_no_default_target_without_a_backend_that_marks_one(self, tmp_path):
        registry = ToolingFixture(tmp_path).registry()
        with pytest.raises(UnsupportedTargetError, match=re.escape('No single target is the default of "lua" apps')):
            registry.default_target(AppKind.LUA)

    def test_matches_a_port_by_what_it_describes(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        registry = BackendRegistry(fixture.context, [("fake", lambda: FakeBackend)], [("fake", lambda: FakePort)])
        port, target = registry.port_for(registry.target("fake"))
        assert target.name == "fake-device"
        assert isinstance(port.port, FakePort)

        with pytest.raises(UnsupportedTargetError, match=re.escape('No installed engine port builds the engine for "fake-simulator"')):
            registry.port_for(registry.target("fake-simulator"))

    def test_a_port_without_the_capabilities_of_the_backend_does_not_match(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        limited = FakePort.variant("LimitedPort", frozenset())
        registry = BackendRegistry(fixture.context, [("fake", lambda: FakeBackend)], [("limited", lambda: limited)])
        target = registry.target("fake")
        assert limited(fixture.context).describe().targets[0].mismatch(target) == 'It lacks the capabilities "dynamicLibraries" that the backend needs.'
        with pytest.raises(UnsupportedTargetError, match=re.escape('The installed engine port "limited" builds for that system, but does not match. It lacks the capabilities "dynamicLibraries"')):
            registry.port_for(target)
