package dev.haylen;

import android.content.ContentResolver;
import android.content.Context;
import android.database.Cursor;
import android.net.Uri;
import android.provider.OpenableColumns;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.UUID;

// Copies the files that other apps hand over as `content` URIs, which the app may read only for a while, into the cache of the app, which the system empties when it needs room, so the engine hands the app paths that it reads whenever it wants. Each file keeps its name in a folder of its own.
final class HaylenFileCopies {
    private static final int BUFFER_BYTES = 64 * 1024;

    private HaylenFileCopies() {}

    // Writes the file with the name into the group of the cache, such as `opened`, and returns the copy. The caller closes the input.
    static File write(Context context, String group, String name, InputStream input) throws IOException {
        File folder = new File(new File(context.getCacheDir(), group), UUID.randomUUID().toString());
        if (!folder.mkdirs()) {
            throw new IOException("The folder " + folder + " could not be made.");
        }

        File target = new File(folder, name);
        try (OutputStream output = new FileOutputStream(target)) {
            byte[] buffer = new byte[BUFFER_BYTES];
            int read;
            while ((read = input.read(buffer)) > 0) {
                output.write(buffer, 0, read);
            }
        }
        return target;
    }

    // The name that the provider gives the file, without the separators of a path, or a name of its own when the provider gives none.
    static String readName(ContentResolver resolver, Uri uri) {
        String name = null;
        try (Cursor cursor = resolver.query(uri, new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (cursor != null && cursor.moveToFirst()) {
                name = cursor.getString(0);
            }
        }

        if (name == null || name.isEmpty()) {
            name = uri.getLastPathSegment();
        }

        if (name == null || name.isEmpty() || name.equals(".") || name.equals("..")) {
            return "file";
        }

        return name.replace('/', '_');
    }
}
