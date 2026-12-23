import pytest

from haylen.content.content_tool import ContentTool
from haylen.content.model_tool import ModelTool
from haylen.core.errors.incompatible_sdk_error import IncompatibleSdkError
from haylen.core.host import Host
from haylen.sdk.host_tools import HostTools
from tests.support.host_tools_fixture import HostToolsFixture


class HostToolsTest:
    BUILD = 'Build it with "haylen sdk build --target host".'

    def test_finds_the_tool_of_this_machine_in_a_current_sdk_and_prefers_a_release_sdk(self, tmp_path):
        debug = HostToolsFixture.sdk(tmp_path / "debug", "Debug")
        release = HostToolsFixture.sdk(tmp_path / "release")

        assert HostTools.find([debug, release], ContentTool.TOOL, HostToolsFixture.REVISION, HostToolsTest.BUILD) == release.folder / "bin" / Host.executable(ContentTool.TOOL.name)
        assert HostTools.find([debug], ModelTool.TOOL, HostToolsFixture.REVISION, HostToolsTest.BUILD) == debug.folder / "bin" / Host.executable(ModelTool.TOOL.name)

    def test_never_runs_a_tool_of_other_sources_another_system_or_a_missing_file(self, tmp_path):
        stale = HostToolsFixture.sdk(tmp_path / "stale", revision="b" * 64)
        foreign = HostToolsFixture.sdk(tmp_path / "foreign", system="otheros")
        incomplete = HostToolsFixture.sdk(tmp_path / "incomplete", tool=False)

        with pytest.raises(IncompatibleSdkError) as raised:
            HostTools.find([stale, foreign, incomplete], ContentTool.TOOL, HostToolsFixture.REVISION, HostToolsTest.BUILD)

        message = raised.value.message
        assert f'No installed SDK holds the content tool "{ContentTool.TOOL.name}" for "{Host.system()}"' in message
        assert HostToolsTest.BUILD in message
        assert "built from other engine sources" in message
        assert "which does not exist" in message
        assert "foreign" not in message
