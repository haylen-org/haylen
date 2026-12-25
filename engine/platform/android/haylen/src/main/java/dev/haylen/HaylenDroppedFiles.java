package dev.haylen;

import android.app.Activity;
import android.content.ClipData;
import android.content.ContentResolver;
import android.content.Context;
import android.net.Uri;
import android.util.Log;
import android.view.DragAndDropPermissions;
import android.view.DragEvent;
import android.view.View;
import java.io.FileNotFoundException;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;

// Takes the files that the person drags from another app beside this one and drops on the window, which arrive as `content` URIs that the app may read only while it holds the permissions of the drop. A thread of its own copies them into the folder `dropped` of the cache, gives the permissions back and reports the copies of one drop together. A view of a plugin over the app that takes the drop keeps it.
final class HaylenDroppedFiles implements View.OnDragListener {
    private static final String TAG = "haylen";

    private final Activity activity;

    HaylenDroppedFiles(Activity activity) {
        this.activity = activity;
    }

    // Android tells what a drag holds only as it drops, so the app follows every drag and refuses the drop of one without files, such as a text.
    @Override
    public boolean onDrag(View view, DragEvent event) {
        if (event.getAction() != DragEvent.ACTION_DROP) {
            return true;
        }

        List<Uri> files = findFiles(event.getClipData());
        if (files.isEmpty()) {
            return false;
        }

        // Android hands no permissions for files that every app may read.
        DragAndDropPermissions permissions = activity.requestDragAndDropPermissions(event);
        Context context = activity.getApplicationContext();
        float x = event.getX();
        float y = event.getY();
        Thread thread = new Thread(() -> receive(context, files, permissions, x, y), "haylen-dropped-files");
        thread.start();
        return true;
    }

    private static List<Uri> findFiles(ClipData data) {
        List<Uri> files = new ArrayList<>();
        for (int index = 0; index < data.getItemCount(); ++index) {
            Uri uri = data.getItemAt(index).getUri();
            if (uri != null && ContentResolver.SCHEME_CONTENT.equals(uri.getScheme())) {
                files.add(uri);
            }
        }
        return files;
    }

    private static void receive(Context context, List<Uri> files, DragAndDropPermissions permissions, float x, float y) {
        List<byte[]> paths = new ArrayList<>();
        try {
            for (Uri uri : files) {
                String path = copy(context, uri);
                if (path != null) {
                    paths.add(path.getBytes(StandardCharsets.UTF_8));
                }
            }
        } finally {
            if (permissions != null) {
                permissions.release();
            }
        }

        if (!paths.isEmpty()) {
            nativeDrop(paths.toArray(new byte[0][]), x, y);
        }
    }

    // The path of the copy, or null for a file that its provider does not hand over, which the log tells, so the other files of the drop still reach the app. Android raises what fails inside the provider of another app here as a runtime exception.
    private static String copy(Context context, Uri uri) {
        ContentResolver resolver = context.getContentResolver();
        try (InputStream input = resolver.openInputStream(uri)) {
            if (input == null) {
                throw new FileNotFoundException("Its provider handed none.");
            }

            return HaylenFileCopies.write(context, "dropped", HaylenFileCopies.readName(resolver, uri), input).getPath();
        } catch (IOException | RuntimeException error) {
            Log.e(TAG, "The app could not read a file that fell on its window: " + error.getMessage());
            return null;
        }
    }

    // Takes the paths of the copies as UTF-8 and the point of the drop in pixels of the window.
    private static native void nativeDrop(byte[][] paths, float x, float y);
}
