import json
import shutil
from pathlib import Path

import test_native_layers


class TransparentWindowTests(test_native_layers.NativeLayerTests):
    """The same view in a copy of the app whose "haylen.json" opens a transparent window, which Windows composes without a surface of its own, so a plain child window would never show."""

    SCREENSHOT = "windows-transparent-window-scrolled"

    def executable(self) -> Path:
        built = super().executable()
        copy = built.parent.with_name("transparent-window")
        shutil.copytree(built.parent, copy, dirs_exist_ok=True)

        manifest = copy / "app" / "haylen.json"
        assert manifest.is_file(), 'The test changes the "haylen.json" of the app, which only a Debug build keeps as a file.'
        settings = json.loads(manifest.read_text(encoding="utf-8"))
        settings["window"]["transparent"] = True
        settings["clearColor"] = "#00000000"
        manifest.write_text(json.dumps(settings), encoding="utf-8")
        return copy / built.name
