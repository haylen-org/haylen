from collections.abc import Mapping

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.frozen import Frozen
from haylen.core.tooling_context import ToolingContext
from haylen.model.resolved_project import ResolvedProject
from haylen.platforms.apple.apple_contributions import AppleContributions
from haylen.platforms.apple.xcode_target import XcodeTarget
from haylen.toolchains.xcode_provisioning import XcodeProvisioning


class AppleSigning:
    """How the code of an Apple app is signed: automatically with the development team of the app on devices, and ad hoc on simulators and this Mac. The system of a Mac runs an app with an entitlement that Apple ties to a provisioning profile only when a profile of a team allows it, so an app that declares one signs with the team of the app there too, and a build without a team leaves those entitlements out, in Debug and in Release alike, and names each one. A simulator asks for no profile, so an app keeps every entitlement there."""

    TEAM_VARIABLE = "HAYLEN_APPLE_TEAM"
    APPLICATION_GROUPS = "com.apple.security.application-groups"
    # The entitlements of a Mac app that need no profile are those of the App Sandbox, of the hardened runtime and of the debugger, whose names all start so. An application group does too, and it needs a team all the same: a group of `group.` needs a profile, and one that starts with the identifier of a team needs the signature of that team. The page https://developer.apple.com/documentation/technotes/tn3125-inside-code-signing-provisioning-profiles lists them.
    UNRESTRICTED = "com.apple.security."
    AD_HOC = "-"

    def __init__(self, context: ToolingContext, project: ResolvedProject, target: XcodeTarget) -> None:
        self.context = context
        self.project = project
        self.target = target

    @staticmethod
    def needs_profile(entitlement: str) -> bool:
        """Whether a Mac app holds the entitlement only with the signature of a team."""
        return entitlement == AppleSigning.APPLICATION_GROUPS or not entitlement.startswith(AppleSigning.UNRESTRICTED)

    def given_settings(self) -> dict[str, object]:
        return dict(Frozen.thaw(self.project.setting(AppleContributions.APPLE_SECTION, "buildSettings", {})))

    def named_team(self) -> str | None:
        team = self.project.setting(AppleContributions.APPLE_SECTION, "team")
        return str(team) if team else None

    def known_team(self) -> str | None:
        """The development team of the app: the `team` of the `apple` section of `haylen.json`, or the `DEVELOPMENT_TEAM` of its `buildSettings`, or else the team of this machine that the variable `HAYLEN_APPLE_TEAM` names, such as in continuous integration."""
        team = self.named_team() or self.given_settings().get("DEVELOPMENT_TEAM") or self.context.environment.get(AppleSigning.TEAM_VARIABLE)
        return str(team) if team else None

    def team(self) -> str:
        """The team that signs the apps of devices and of the store, which fail without one."""
        team = self.known_team()
        if team is None:
            raise InvalidManifestError(
                f'The apps of "{self.target.name}" are signed with a development team. Name it in "platforms.apple.team" of `{self.project.app.origin}`, or in the variable "{AppleSigning.TEAM_VARIABLE}".',
                origin=self.project.app.origin,
            )
        return team

    def restricted(self) -> tuple[str, ...]:
        """The entitlements of a Mac app and its app extensions that only the signature of a team allows, and none for every other app, whose signing the team of a device or the simulator settles."""
        if not self.target.runs_on_mac:
            return ()
        declared = {AppleSigning.APPLICATION_GROUPS} if self.project.app.app_groups else set()
        for contribution in self.project.of_type(AppleContributions.ENTITLEMENTS):
            declared |= set(contribution.fields["values"])
        for extension in self.project.of_type(AppleContributions.APP_EXTENSION):
            declared |= set(extension.fields.get("entitlements") or {})
        return tuple(sorted(entitlement for entitlement in declared if AppleSigning.needs_profile(entitlement)))

    def signs_mac_with_team(self) -> bool:
        """Whether a Mac app takes the signature of its team, which it does only for an entitlement that needs it, since every other one runs signed ad hoc on every Mac that builds it."""
        return bool(self.restricted()) and "CODE_SIGN_IDENTITY" not in self.given_settings() and self.known_team() is not None

    def left_out(self) -> tuple[str, ...]:
        """The entitlements that the app declares and that its build leaves out, since it signs ad hoc."""
        if self.signs_mac_with_team():
            return ()
        identity = self.given_settings().get("CODE_SIGN_IDENTITY", AppleSigning.AD_HOC)
        return self.restricted() if identity == AppleSigning.AD_HOC else ()

    def kept(self, entitlements: Mapping[str, object]) -> dict[str, object]:
        """The entitlements that the app is signed with."""
        out = self.left_out()
        return {name: value for name, value in entitlements.items() if name not in out}

    def settings(self) -> dict[str, str]:
        """The settings that sign the app, its App Clip, its watch app and its app extensions."""
        if self.target.device:
            return {"CODE_SIGN_STYLE": "Automatic", "DEVELOPMENT_TEAM": self.team()}
        if self.signs_mac_with_team():
            settings = {"CODE_SIGN_STYLE": "Automatic", "DEVELOPMENT_TEAM": self.team()}
            # Xcode puts the application groups of a Mac app into the profile that it makes only with this setting.
            return settings | ({"REGISTER_APP_GROUPS": "YES"} if AppleSigning.APPLICATION_GROUPS in self.restricted() else {})
        return {"CODE_SIGN_IDENTITY": AppleSigning.AD_HOC}

    def report(self) -> None:
        """Names the entitlements that the build leaves out, why, and what brings them back."""
        out = self.left_out()
        if not out:
            return
        named = ", ".join(f'"{entitlement}"' for entitlement in out)
        missing, them = ("the entitlement", "it") if len(out) == 1 else ("the entitlements", "them")
        if self.known_team() is None:
            advice = f'Name your team in "platforms.apple.team" of `{self.project.app.origin}`, or in the variable "{AppleSigning.TEAM_VARIABLE}", and the build signs the app with {them}.'
        else:
            advice = f'Take "CODE_SIGN_IDENTITY" out of "platforms.apple.buildSettings" of `{self.project.app.origin}`, and the build signs the app with {them} and your team.'
        self.context.terminal.warning(
            f"The app is signed ad hoc, without {missing} {named}, since macOS allows {them} only to an app that a development team signs. What needs {them} does not work in this build.", advice
        )

    def provisioning(self) -> XcodeProvisioning:
        """What Xcode may change in the account of the team while it signs the app, which the `provisioning` of the `apple` section of `haylen.json` and the environment choose."""
        return XcodeProvisioning(self.context, self.project.setting(AppleContributions.APPLE_SECTION, "provisioning"))

    def without_team(self) -> str | None:
        """What builds an app of the Mac whose team has no profile for its entitlements, and nothing for the app of a device, which needs one."""
        if not self.signs_mac_with_team():
            return None
        named = ", ".join(f'"{entitlement}"' for entitlement in self.restricted())
        return f'Without the team in "platforms.apple" of `{self.project.app.origin}` and in the variable "{AppleSigning.TEAM_VARIABLE}", the build leaves out {named}, which only a profile allows on a Mac.'
