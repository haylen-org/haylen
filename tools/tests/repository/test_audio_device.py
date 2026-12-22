import re

from tests.support.engine_sources import EngineSources


class AudioDeviceTest:
    """Only the audio plugin, which owns the mixer, and the audio context control the audio output: they make the mixer, stop and resume its output, mute it, restart it and run its interruptions. So one owner follows the app state, the covers and the interruptions, and a plugin that replaces the audio plugin replaces all of it."""

    CONTROL = re.compile(r"\b(?:suspendOutput|resumeOutput|restartOutput|setOutputMuted|beginInterruption|endInterruption)\s*\(|make_unique\s*<\s*(?:audio::)?Mixer\s*>")
    OWNERS = ("engine/src/audio/", "engine/include/haylen/audio/", "engine/lua/src/audio/", "engine/lua/include/haylen/lua/audio/")
    # The tests drive mixers of their own to check what the output does, and the fakes of the test kit only record the calls that reach them.
    OUTSIDE = ("engine/tests/", "engine/lua/tests/", "engine/bench/", "engine/test/")

    @staticmethod
    def controls() -> list[str]:
        found = []
        for path, text in EngineSources.read().items():
            if path.startswith(AudioDeviceTest.OWNERS + AudioDeviceTest.OUTSIDE):
                continue

            for number, line in enumerate(text.splitlines(), start=1):
                if AudioDeviceTest.CONTROL.search(line):
                    found.append(f"{path}:{number}")
        return found

    def test_finds_the_controls_of_the_audio_plugin(self):
        text = EngineSources.read()["engine/src/audio/AudioPlugin.cpp"]
        assert len(AudioDeviceTest.CONTROL.findall(text)) >= 5

    def test_only_the_audio_plugin_controls_the_audio_output(self):
        controls = AudioDeviceTest.controls()
        assert controls == [], f"These sources control the audio output outside the audio plugin, which owns the mixer. Ask the audio plugin through its service instead: {sorted(controls)}."
