package dev.haylen;

import static org.junit.Assert.assertNotNull;
import static org.junit.Assert.assertTrue;
import static org.junit.Assume.assumeTrue;

import android.app.job.JobInfo;
import android.app.job.JobScheduler;
import android.content.Context;
import android.os.Build;
import android.os.SystemClock;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;
import org.junit.Test;
import org.junit.runner.RunWith;

@RunWith(AndroidJUnit4.class)
public class HaylenBackgroundHoldsTest {
    private static final long LEAVE_WAIT_MILLISECONDS = 5000;

    private final Context context = InstrumentationRegistry.getInstrumentation().getTargetContext();

    // While the holds last, the app has an expedited job of its own, which leaves once the last hold ends, as soon as the system hears that the job finished or was cancelled.
    @Test
    public void keepsAnExpeditedJobWhileTheHoldsLast() {
        assumeTrue("Android has expedited jobs from Android 12 on.", Build.VERSION.SDK_INT >= Build.VERSION_CODES.S);
        JobScheduler scheduler = context.getSystemService(JobScheduler.class);

        assertTrue(HaylenBackgroundHolds.begin(context));
        JobInfo job = scheduler.getPendingJob(HaylenBackgroundHolds.JOB_ID);
        assertNotNull(job);
        assertTrue(job.isExpedited());

        HaylenBackgroundHolds.end(context);
        long deadline = SystemClock.uptimeMillis() + LEAVE_WAIT_MILLISECONDS;
        while (scheduler.getPendingJob(HaylenBackgroundHolds.JOB_ID) != null) {
            assertTrue("The job of the holds is still there after the last hold ended.", SystemClock.uptimeMillis() < deadline);
            SystemClock.sleep(50);
        }
    }
}
