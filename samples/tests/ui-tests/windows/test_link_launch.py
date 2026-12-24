from haylen_ui_test_case import HaylenUiTestCase


class LinkLaunchTests(HaylenUiTestCase):
    """A link of the URL scheme of the plugin "native-demo" opens the app while it is closed, with the command that the installer registers for the scheme, and the app hears the link that launched it once."""

    LINK = "haylendemo://hello"
    options = ("--link", LINK)
    launch_arguments = ("--test", "PLG-013")

    def test_a_link_opens_the_closed_app(self) -> None:
        self.wait_for_start(f'Info: Arrival 1. The link "{LinkLaunchTests.LINK}" came from the engine')
        self.wait_for_start('Pass: A link opens the app. The engine published 1 as "linkOpened"')
        self.save_screenshot("windows-link-launch")
