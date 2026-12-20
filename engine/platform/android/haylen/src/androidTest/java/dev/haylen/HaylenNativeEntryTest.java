package dev.haylen;

import static org.junit.Assert.assertTrue;

import androidx.test.ext.junit.runners.AndroidJUnit4;
import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStreamReader;
import java.lang.reflect.Method;
import java.nio.charset.StandardCharsets;
import org.junit.BeforeClass;
import org.junit.Test;
import org.junit.runner.RunWith;

@RunWith(AndroidJUnit4.class)
public class HaylenNativeEntryTest {
    private static final long LOG_WAIT_MILLISECONDS = 5000;

    @BeforeClass
    public static void loadLibrary() {
        System.loadLibrary("haylen-android-tests");
    }

    // A native method whose C++ fails, here on languages that are not JSON, returns to Java and leaves an engine error that names it, instead of ending the process.
    @Test
    public void turnsAFailedNativeMethodIntoAnEngineError() throws Exception {
        Method languages = HaylenSystemState.class.getDeclaredMethod("nativeLanguages", byte[].class);
        languages.setAccessible(true);
        languages.invoke(null, (Object) "not json".getBytes(StandardCharsets.UTF_8));

        assertTrue("The log of the process names the native method that failed.", waitForError("Java_dev_haylen_HaylenSystemState_nativeLanguages"));
    }

    // The log of the engine reaches logcat with the tag of the engine, where the process reads its own lines.
    private static boolean waitForError(String entry) throws IOException, InterruptedException {
        long deadline = System.currentTimeMillis() + LOG_WAIT_MILLISECONDS;
        while (System.currentTimeMillis() < deadline) {
            if (readErrors().contains("\"" + entry + "\"")) {
                return true;
            }

            Thread.sleep(50);
        }

        return false;
    }

    private static String readErrors() throws IOException, InterruptedException {
        String[] command = {"logcat", "-d", "--pid=" + android.os.Process.myPid(), "-s", "haylen:E"};
        Process logcat = new ProcessBuilder(command).redirectErrorStream(true).start();
        StringBuilder lines = new StringBuilder();
        try (BufferedReader reader = new BufferedReader(new InputStreamReader(logcat.getInputStream(), StandardCharsets.UTF_8))) {
            for (String line = reader.readLine(); line != null; line = reader.readLine()) {
                lines.append(line).append('\n');
            }
        }

        logcat.waitFor();
        return lines.toString();
    }
}
