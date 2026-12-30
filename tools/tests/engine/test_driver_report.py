import json
import shutil

import pytest

from haylen.engine.web_checks import WebChecks
from tests.support.tooling_fixture import ToolingFixture


class DriverReportTest:
    """The report that a driver of the web checks prints as it ends."""

    @pytest.mark.skipif(shutil.which("node") is None, reason="This machine has no Node on its path, which runs the drivers.")
    def test_a_report_longer_than_a_pipe_holds_arrives_whole(self, tmp_path):
        support = (WebChecks.DRIVERS / "support" / "driver-report.mjs").as_uri()
        log = "The page writes a long line of its log. " * 10_000
        script = f"import {{ DriverReport }} from {json.dumps(support)}; DriverReport.print({{ log: 'The page writes a long line of its log. '.repeat(10_000) }}); console.log('The driver went on.');"
        output = ToolingFixture(tmp_path).context.process.capture(["node", "--input-type=module", "--eval", script])
        assert json.loads(output) == {"log": log}
