from collections.abc import Callable
from pathlib import Path

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.toolchains.xcode_provisioning import XcodeProvisioning
from tests.support.recorded_commands import RecordedCommands


class XcodeProvisioningTest:
    TEAM = "ABCDE12345"
    SIGN = ("xcodebuild", "build")

    @staticmethod
    def failing(lines: list[str]) -> Callable[..., None]:
        """A run of `xcodebuild` that writes the lines and fails."""

        def run(command: list[object], *, read: Callable[[str], None], **options: object) -> None:
            for line in lines:
                read(line)
            raise BuildError('The command "xcodebuild" failed with exit code 65.', details="\n".join(lines))

        return run

    @pytest.mark.parametrize(
        ("app", "machine", "updates"),
        [(None, None, True), ("update", None, True), ("existing", None, False), (None, "existing", False), ("update", "existing", False), ("existing", "update", False)],
    )
    def test_xcode_reaches_the_account_only_while_nobody_refuses_and_says_so_first(self, tmp_path: Path, app: str | None, machine: str | None, updates: bool):
        recorded = RecordedCommands(tmp_path, {XcodeProvisioning.VARIABLE: machine} if machine else {})
        said: list[str] = []
        recorded.context.terminal.info = said.append
        XcodeProvisioning(recorded.context, app).run(XcodeProvisioningTest.SIGN, XcodeProvisioningTest.TEAM)
        assert recorded.commands[-1] == [*XcodeProvisioningTest.SIGN, *(["-allowProvisioningUpdates"] if updates else [])]
        assert [XcodeProvisioningTest.TEAM in text and "certificates" in text for text in said] == ([True] if updates else [])

    @pytest.mark.parametrize(
        ("line", "said"),
        [
            (
                "error: No profiles for 'com.haylen.app.garden' were found: Xcode couldn't find any iOS App Development provisioning profiles matching 'com.haylen.app.garden'.",
                'no provisioning profile of the kind "iOS App Development" for "com.haylen.app.garden"',
            ),
            ("error: exportArchive No profiles for 'com.haylen.app.garden' were found", 'no provisioning profile for "com.haylen.app.garden"'),
            ('error: exportArchive No signing certificate "iOS Distribution" found', 'no signing certificate "iOS Distribution"'),
            ('error: "Garden" requires a provisioning profile. Enable development signing in the editor.', "no provisioning profile"),
        ],
    )
    @pytest.mark.parametrize(("choice", "advice"), [(XcodeProvisioning.EXISTING, "Ask who manages the team"), (XcodeProvisioning.UPDATE, "Sign in to Xcode with an account of the team")])
    def test_a_signing_names_what_the_mac_lacks_and_what_to_do(self, tmp_path: Path, line: str, said: str, choice: str, advice: str):
        context = RecordedCommands(tmp_path).context
        context.process.run = XcodeProvisioningTest.failing([line])
        with pytest.raises(BuildError) as failure:
            XcodeProvisioning(context, choice).run(XcodeProvisioningTest.SIGN, XcodeProvisioningTest.TEAM)
        assert said in failure.value.message
        assert advice in failure.value.message
        assert failure.value.details == line

    def test_a_choice_that_does_not_exist_stops_before_xcode_starts(self, tmp_path: Path):
        context = RecordedCommands(tmp_path, {XcodeProvisioning.VARIABLE: "never"}).context
        with pytest.raises(InvalidOptionError, match='takes "update" or "existing", not "never"'):
            XcodeProvisioning(context)
