from haylen_ui_test_case import HaylenUiTestCase


class NativeLayerTests(HaylenUiTestCase):
    """A view of the plugin "native-demo" in a node of the layered mode, the child window that its engine part makes, shows its picture where its node lies, a button of the GUI over its corner takes the pointer there, a click on the view reaches the plugin, and the view follows its node as the list scrolls, in the test "Layered native views"."""

    CODE = "PLG-033"
    launch_arguments = ("--test", CODE)
    ISLAND = "The island of the demo"
    SCREENSHOT = "windows-native-layers-scrolled"

    def test_a_view_follows_its_node_and_takes_the_pointer_that_lands_on_it(self) -> None:
        self.wait_for_start("Pass: The canvas of the plugin shows in its node.")

        self.click("Over the view")
        self.wait_for_start("Pass: A button over a view takes the pointer there.")
        self.wait_until("The screen shows no sea of the island where the view lies.", self.shows_the_sea)

        self.click(NativeLayerTests.ISLAND)
        self.wait_for_start('Pass: A tap on a view reaches the plugin. The view "video" heard a tap')

        top = self.wait_for(NativeLayerTests.ISLAND).CurrentBoundingRectangle.top
        self.wheel("The island in a canvas", -3)
        self.wait_until(f"The view stays at {top} while the list that holds its node scrolls, or the whole test left the tree.", lambda: self.has_moved(top))
        self.save_screenshot(self.SCREENSHOT)

    def shows_the_sea(self) -> bool:
        """Whether the screen shows the blue of the sea at the left of the view, between two rows of waves, which no color of the GUI comes near."""
        red, green, blue = self.color(NativeLayerTests.ISLAND, 0.06, 0.78)
        return blue > 150 and green > 120 and red < 80

    def has_moved(self, top: int) -> bool:
        """Whether the view of the island left the place where it lay, or the window, while the test still shows."""
        if self.element(NativeLayerTests.CODE) is None:
            return False

        island = self.element(NativeLayerTests.ISLAND)
        return island is None or abs(island.CurrentBoundingRectangle.top - top) > 1
