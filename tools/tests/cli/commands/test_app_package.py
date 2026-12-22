import re

import pytest

from haylen.cli.commands.app_package import AppPackageCommand
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.model.build_profile import BuildProfile


class AppPackageTest:
    STEAM = BuildProfile("steam", ("steam", "installer"), frozenset(), frozenset())

    def test_a_profile_packages_every_format_it_ships_or_the_one_that_the_command_names(self):
        assert AppPackageCommand.formats(None, AppPackageTest.STEAM) == ("steam", "installer")
        assert AppPackageCommand.formats("installer", AppPackageTest.STEAM) == ("installer",)
        assert AppPackageCommand.formats("bundle", None) == ("bundle",)

    def test_refuses_a_format_outside_the_profile_and_a_package_without_a_format(self):
        with pytest.raises(InvalidOptionError, match=re.escape('The build profile "steam" ships the formats "steam" and "installer", not "bundle".')):
            AppPackageCommand.formats("bundle", AppPackageTest.STEAM)
        with pytest.raises(InvalidOptionError, match=re.escape('The command needs the format of the package with "--format", since no build profile names them.')):
            AppPackageCommand.formats(None, None)
