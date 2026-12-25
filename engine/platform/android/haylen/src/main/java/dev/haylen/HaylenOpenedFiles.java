package dev.haylen;

import android.content.ContentResolver;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.util.Log;
import androidx.core.content.IntentCompat;
import java.io.File;
import java.io.FileNotFoundException;
import java.io.IOException;
import java.io.InputStream;

// The files of the types that the app declares, which another app opens with it as a `content` URI that only the activity that received it may read, and only while it lives. The link activity opens each file at once, and the app copies it on a thread of its own into the folder `opened` of its cache, which the system empties when it needs room, so the engine hands the app a path that it reads whenever it wants.
final class HaylenOpenedFiles {
    private static final String TAG = "haylen";
    private static final String FILE_EXTRA = "dev.haylen.openedFile";
    private static final String NAME_EXTRA = "dev.haylen.openedName";

    private HaylenOpenedFiles() {}

    // Takes the extras of an opened file out of an intent that came from outside the app, since another app could name a file of its own and a place outside the cache with them.
    static void clear(Intent intent) {
        intent.removeExtra(FILE_EXTRA);
        intent.removeExtra(NAME_EXTRA);
    }

    // Opens the file of an intent that views a `content` URI while the activity that received it holds the grant to read it, and keeps it in the intent with its name.
    static void open(Context context, Intent intent) {
        clear(intent);
        Uri uri = intent.getData();
        if (!Intent.ACTION_VIEW.equals(intent.getAction()) || uri == null || !ContentResolver.SCHEME_CONTENT.equals(uri.getScheme())) {
            return;
        }

        ContentResolver resolver = context.getContentResolver();
        try {
            ParcelFileDescriptor file = resolver.openFileDescriptor(uri, "r");
            if (file == null) {
                Log.e(TAG, "The app could not read the file that opened it, because its provider handed none.");
                return;
            }

            intent.putExtra(FILE_EXTRA, file);
            intent.putExtra(NAME_EXTRA, HaylenFileCopies.readName(resolver, uri));
        } catch (FileNotFoundException | SecurityException error) {
            Log.e(TAG, "The app could not read the file that opened it: " + error.getMessage());
        }
    }

    // Whether the intent holds a file that `open` opened.
    static boolean holds(Intent intent) {
        return intent.hasExtra(FILE_EXTRA);
    }

    // Copies the file of the intent into the cache of the app on a thread of its own and reports its `file` URL with the links once the copy is complete.
    static void copy(Context context, Intent intent) {
        ParcelFileDescriptor file = IntentCompat.getParcelableExtra(intent, FILE_EXTRA, ParcelFileDescriptor.class);
        String name = intent.getStringExtra(NAME_EXTRA);
        intent.removeExtra(FILE_EXTRA);
        if (file == null || name == null) {
            return;
        }

        Thread thread = new Thread(() -> report(context, file, name), "haylen-opened-file");
        thread.start();
    }

    private static void report(Context context, ParcelFileDescriptor file, String name) {
        File target;
        try (InputStream input = new ParcelFileDescriptor.AutoCloseInputStream(file)) {
            target = HaylenFileCopies.write(context, "opened", name, input);
        } catch (IOException error) {
            Log.e(TAG, "The app could not copy the file that opened it: " + error.getMessage());
            return;
        }

        HaylenActivity.reportOpenedFile(Uri.fromFile(target).toString());
    }
}
