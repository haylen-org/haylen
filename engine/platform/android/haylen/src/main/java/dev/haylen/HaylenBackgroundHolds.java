package dev.haylen;

import android.app.job.JobInfo;
import android.app.job.JobParameters;
import android.app.job.JobScheduler;
import android.app.job.JobService;
import android.content.ComponentName;
import android.content.Context;
import android.os.Build;

// The time in the background that the holds of the engine ask for, such as for the writes of the storage that an app starts as it goes to the background. Android gives a cached process limited or no time from Android 13 on, so from Android 12 on an expedited job runs while any hold lasts, which keeps the process in an active state, and the system stops the job when the app has no more time, which the engine hears as the expiry of its holds. Android 8.1 to 11 have no expedited jobs, so there a hold keeps the process running only as long as Android lets it.
public final class HaylenBackgroundHolds extends JobService {
    // The job of the engine, apart from the jobs that the code of the app and its plugins schedule under ids of their own.
    static final int JOB_ID = 0x4861796c;

    // The holds of the process, which `HaylenProcess` keeps, since Android makes a new service for every job: whether a hold lasts, and the job that runs with its service.
    static final class State {
        private boolean holding;
        private JobParameters running;
        private HaylenBackgroundHolds runningService;
    }

    // Called from the frame thread when the first hold begins, and answers whether Android gives the time.
    static boolean begin() {
        return begin(HaylenEngine.context());
    }

    static boolean begin(Context context) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.S) {
            return true;
        }

        State state = state();
        synchronized (state) {
            JobInfo job = new JobInfo.Builder(JOB_ID, new ComponentName(context, HaylenBackgroundHolds.class)).setExpedited(true).build();
            state.holding = context.getSystemService(JobScheduler.class).schedule(job) == JobScheduler.RESULT_SUCCESS;
            return state.holding;
        }
    }

    // Called from any thread when the last hold ends. A job that runs finishes, and a job that has not started yet leaves the queue.
    static void end() {
        end(HaylenEngine.context());
    }

    static void end(Context context) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.S) {
            return;
        }

        State state = state();
        synchronized (state) {
            state.holding = false;
            if (state.running != null) {
                state.runningService.jobFinished(state.running, false);
                state.running = null;
                state.runningService = null;
            } else {
                context.getSystemService(JobScheduler.class).cancel(JOB_ID);
            }
        }
    }

    // A job that starts after the holds ended has nothing to wait for.
    @Override
    public boolean onStartJob(JobParameters params) {
        State state = state();
        synchronized (state) {
            if (!state.holding) {
                return false;
            }

            state.running = params;
            state.runningService = this;
            return true;
        }
    }

    // The engine hears the end of the time outside the lock, since a hold that expires may end the holds from inside its expiry.
    @Override
    public boolean onStopJob(JobParameters params) {
        State state = state();
        synchronized (state) {
            state.holding = false;
            state.running = null;
            state.runningService = null;
        }

        nativeExpired();
        return false;
    }

    private static State state() {
        return HaylenProcess.get().backgroundHolds();
    }

    private static native void nativeExpired();
}
