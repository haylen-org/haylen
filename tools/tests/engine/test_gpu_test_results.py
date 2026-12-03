from haylen.engine.gpu_test_results import GpuTestResults


class GpuTestResultsTest:
    """A run hands the tests on a device, in a simulator or in the test app of Android the variables that the tests read and the variables of GoogleTest, and no other variable of the machine, since the log of a device keeps the command that starts an app."""

    def test_only_the_variables_that_the_tests_read_reach_the_tests(self):
        read = {name: "1" for name in GpuTestResults.VARIABLES}
        google_test = {"GTEST_FILTER": "Gpu*", "GTEST_REPEAT": "2"}
        machine = {"HAYLEN_R2_ENDPOINT": "endpoint", "HAYLEN_R2_KEY_ID": "key", "HAYLEN_R2_SECRET": "secret", "HAYLEN_APPLE_TEAM": "TEAM123456", "HAYLEN_KEYS_DIR": "/keys", "HOME": "/home/me"}
        assert GpuTestResults.variables({**read, **google_test, **machine}) == {**read, **google_test}
