from haylen.platforms.android.android_apk import AndroidApk
from haylen.toolchains.android_sdk import AndroidSdk
from tests.support.recorded_commands import RecordedCommands


class AndroidApkTest:
    def test_a_certificate_counts_once_in_every_form_that_apksigner_prints(self, tmp_path, monkeypatch):
        monkeypatch.setattr(AndroidSdk, "build_tool", lambda sdk, name: tmp_path / name)
        key, other, stamp = "aa" * 32, "bb" * 32, "cc" * 32
        printed = [
            f"Signer #1 certificate SHA-256 digest: {key}",
            f"V2 Signer: certificate SHA-256 digest: {key}",
            f"V3.0 Signer: certificate SHA-256 digest: {key}",
            f"V3.1 Signer: (minSdkVersion=33) certificate SHA-256 digest: {other}",
            "Signer #1 certificate SHA-1 digest: dd",
            f"Source Stamp Signer certificate SHA-256 digest: {stamp}",
        ]
        commands = RecordedCommands(tmp_path, answer=lambda command: "\n".join(printed) + "\n")
        assert AndroidApk(tmp_path / "app.apk").certificates(commands.context) == {key, other}
