import dataclasses

import pytest

from haylen.model.app_target import AppTarget
from haylen.model.build_product import BuildProduct
from haylen.model.contribution_type import ContributionType
from haylen.model.device import Device
from haylen.model.device_group import DeviceGroup
from haylen.model.engine_target import EngineTarget
from haylen.model.environment_report import EnvironmentReport
from haylen.model.host_tool import HostTool
from haylen.model.override_section import OverrideSection
from haylen.model.platform_description import PlatformDescription
from haylen.model.port_description import PortDescription
from haylen.model.product_component import ProductComponent
from haylen.model.sdk_manifest import SdkManifest
from haylen.model.target import Target
from haylen.model.tool_status import ToolStatus
from haylen.model.verification_report import VerificationReport


class ContractValuesTest:
    """The values that backends and engine ports build for the tooling take their fields by name alone, so a field that the contract adds stops every backend and port that does not give it with an error that names the field, instead of moving the values of the fields after it."""

    VALUES = (
        AppTarget,
        BuildProduct,
        ContributionType,
        Device,
        DeviceGroup,
        EngineTarget,
        EnvironmentReport,
        HostTool,
        OverrideSection,
        PlatformDescription,
        PortDescription,
        ProductComponent,
        SdkManifest,
        Target,
        ToolStatus,
        VerificationReport,
    )

    @pytest.mark.parametrize("value", VALUES, ids=[value.__name__ for value in VALUES])
    def test_every_field_is_given_by_name(self, value: type):
        assert all(field.kw_only for field in dataclasses.fields(value) if field.init)

    def test_a_missing_field_names_itself(self):
        with pytest.raises(TypeError, match="missing 1 required keyword-only argument: 'checks'"):
            VerificationReport()
