import re

import pytest

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.resolution.toolchain_requirements import ToolchainRequirements
from tests.platforms.apple.apple_fixture import AppleFixture


class ToolchainRequirementsTest:
    """The oldest versions of the tools of the build that plugins need, checked against the tools that the tooling pins and the tools of the machine, through the Apple backend, whose plugins name Xcode."""

    @pytest.fixture
    def apple(self, tmp_path, monkeypatch) -> AppleFixture:
        return AppleFixture(tmp_path, monkeypatch)

    def project(self, apple: AppleFixture, version: str):
        app = apple.app({"plugins": {"vendor": {}}})
        requirement = {"type": "toolchainRequirement", "platforms": ["ios"], "tool": "xcode", "version": version}
        apple.plugin(app, "vendor", {"platforms": ["ios"], "parts": {"lua": {}}, "contributions": [requirement]})
        return apple.resolve(app).primary

    @staticmethod
    def tool(version: str | None, pinned: bool) -> dict[str, ToolchainRequirements.Tool]:
        return {"xcode": ToolchainRequirements.Tool("Xcode", lambda: version, pinned, "Install a newer Xcode.")}

    @pytest.mark.parametrize("found", ["Xcode 27.0", "Xcode 27.2.1"])
    def test_a_tool_of_the_version_or_newer_passes(self, apple, found: str):
        ToolchainRequirements.check(self.project(apple, "27.0"), ToolchainRequirementsTest.tool(found, False))

    @pytest.mark.parametrize(
        ("found", "pinned", "error", "message"),
        [
            ("Xcode 26.2", False, MissingToolchainError, 'The plugin "vendor" needs Xcode 27.0 or newer, and this machine has Xcode 26.2. Install a newer Xcode.'),
            (None, False, MissingToolchainError, 'The plugin "vendor" needs Xcode 27.0 or newer, and this machine has no Xcode. Install a newer Xcode.'),
            ("26.2", True, InvalidManifestError, "and this version of Haylen builds with Xcode 26.2. Use a version of the plugin that builds with it, or a newer Haylen."),
        ],
    )
    def test_an_older_or_missing_tool_is_refused_with_what_to_do(self, apple, found: str | None, pinned: bool, error: type, message: str):
        with pytest.raises(error, match=re.escape(message)):
            ToolchainRequirements.check(self.project(apple, "27.0"), ToolchainRequirementsTest.tool(found, pinned))

    def test_a_tool_that_builds_no_app_of_the_target_is_refused(self, apple):
        with pytest.raises(InvalidManifestError, match=re.escape('The plugin "vendor" needs the tool "xcode" for "ios-simulator", whose apps build without it.')):
            ToolchainRequirements.check(self.project(apple, "27.0"), {})

    def test_the_preparation_reads_the_xcode_of_the_machine(self, apple):
        app = apple.app({"plugins": {"vendor": {}}})
        requirement = {"type": "toolchainRequirement", "platforms": ["ios"], "tool": "xcode", "version": "999.0"}
        apple.plugin(app, "vendor", {"platforms": ["ios"], "parts": {"lua": {}}, "contributions": [requirement]})
        apple.recorded.answer = lambda command: "Xcode 26.2\nBuild version 17C52\n" if command[:2] == ["xcodebuild", "-version"] else ""

        with pytest.raises(MissingToolchainError, match=re.escape("needs Xcode 999.0 or newer, and this machine has Xcode 26.2")):
            apple.prepare(app)
