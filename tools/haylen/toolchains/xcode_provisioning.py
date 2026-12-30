import re
from collections.abc import Sequence

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.schema_validator import SchemaValidator
from haylen.core.tooling_context import ToolingContext


class XcodeProvisioning:
    """What Xcode may change in the developer account of a team while it signs for devices. With `update` it creates and renews the profiles, the app identifiers and the certificates that the signing needs, which `xcodebuild` does only when its command allows it, and with `existing` it signs with what this Mac has or fails. The key `platforms.apple.provisioning` of `haylen.json` and the variable of the environment each choose, and `existing` in either one wins, so neither the app nor a machine ever allows what the other refuses."""

    VARIABLE = "HAYLEN_APPLE_PROVISIONING"
    KEY = "platforms.apple.provisioning"
    UPDATE = "update"
    EXISTING = "existing"
    CHOICES = (UPDATE, EXISTING)

    ALLOW = "-allowProvisioningUpdates"
    MISSING_PROFILE = re.compile(r"No profiles for '(?P<identifier>[^']+)' were found(?:.*? find any (?P<kind>.+?) provisioning profiles)?")
    UNNAMED_PROFILE = "requires a provisioning profile"
    MISSING_CERTIFICATE = re.compile(r'No signing certificate "(?P<kind>[^"]+)" found')

    def __init__(self, context: ToolingContext, app_choice: object = None) -> None:
        self.context = context
        machine_choice = context.environment.get(XcodeProvisioning.VARIABLE) or None
        if machine_choice not in (None, *XcodeProvisioning.CHOICES):
            raise InvalidOptionError(f'The variable "{XcodeProvisioning.VARIABLE}" takes {SchemaValidator.choices(XcodeProvisioning.CHOICES)}, not "{machine_choice}".')
        self.updates = XcodeProvisioning.EXISTING not in (app_choice, machine_choice)

    def options(self, team: str) -> list[str]:
        """The options of `xcodebuild` for the choice, which says before Xcode starts what it may change in the account of the team."""
        if not self.updates:
            return []
        self.context.terminal.info(
            f'Xcode signs for the team "{team}" and may create or renew provisioning profiles, app identifiers and certificates in its developer account. '
            f'Set "{XcodeProvisioning.KEY}" of `haylen.json` or the variable "{XcodeProvisioning.VARIABLE}" to "{XcodeProvisioning.EXISTING}" to sign only with what this Mac has.'
        )
        return [XcodeProvisioning.ALLOW]

    def run(self, command: Sequence[object], team: str, otherwise: str | None = None) -> None:
        """Runs a command of `xcodebuild` that signs, and names the profile or the certificate that this Mac lacks when Xcode may not or cannot create it, with what the person may do otherwise."""
        lacking: list[str] = []
        try:
            self.context.process.run([*command, *self.options(team)], read=lambda line: lacking.extend(XcodeProvisioning.lacking(line)))
        except BuildError as error:
            if not lacking:
                raise
            if self.updates:
                reason = "and Xcode could not create it. Sign in to Xcode with an account of the team that may create it."
            else:
                reason = (
                    f'and Xcode may not create it, since "{XcodeProvisioning.KEY}" of `haylen.json` or the variable "{XcodeProvisioning.VARIABLE}" is "{XcodeProvisioning.EXISTING}". '
                    f'Ask who manages the team for it and install it on this Mac, or set the choice to "{XcodeProvisioning.UPDATE}".'
                )
            message = f'This Mac has {lacking[0]} for the team "{team}", {reason}'
            raise BuildError(f"{message} {otherwise}" if otherwise else message, details=error.details) from error

    @staticmethod
    def lacking(line: str) -> list[str]:
        """What a line of the output of `xcodebuild` says that the signing lacks, or nothing."""
        if (profile := XcodeProvisioning.MISSING_PROFILE.search(line)) is not None:
            kind = f' of the kind "{profile["kind"]}"' if profile["kind"] else ""
            return [f'no provisioning profile{kind} for "{profile["identifier"]}"']
        if (certificate := XcodeProvisioning.MISSING_CERTIFICATE.search(line)) is not None:
            return [f'no signing certificate "{certificate["kind"]}"']
        if XcodeProvisioning.UNNAMED_PROFILE in line:
            return ["no provisioning profile"]
        return []
