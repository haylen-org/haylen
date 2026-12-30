import re

from haylen.core.repository import Repository


class RemoteKeysTest:
    """On the Apple TV, UIKit hands the app every press of Menu, select and play and pause of the Siri Remote as a key, and GameController reports the same press again as a whole pair of down and up, so a key made from GameController too makes one press of Menu go back twice. No UI test sees it, since the presses of `XCUIRemote` come through UIKit alone."""

    RUNTIME = Repository.ENGINE / "src" / "runtime"
    # The code that hears a controller of GameController or drives how the presses of controllers travel.
    CONTROLLERS = re.compile(r"\bGC(?:Controller|MicroGamepad|EventViewController)\b")
    KEY_EVENT = re.compile(r"Event::Type::Key(?:Down|Up)\b")
    MENU_HANDLER = re.compile(r"\bbuttonMenu\s*\.\s*\w*[hH]andler\s*=")

    @staticmethod
    def sources() -> dict[str, str]:
        files = [path for folder in ("apple", "sdl/apple") for path in (RemoteKeysTest.RUNTIME / folder).glob("*.mm")]
        texts = {path.name: path.read_text(encoding="utf-8") for path in files}
        return {name: text for name, text in texts.items() if RemoteKeysTest.CONTROLLERS.search(text)}

    def test_no_reader_of_controllers_makes_a_key_of_a_button(self):
        sources = RemoteKeysTest.sources()

        assert {"ControllerInput.mm", "Gamepads.mm", "Remote.mm"} <= set(sources)
        assert sorted(name for name, text in sources.items() if RemoteKeysTest.KEY_EVENT.search(text)) == []
        assert sorted(name for name, text in sources.items() if RemoteKeysTest.MENU_HANDLER.search(text)) == []
