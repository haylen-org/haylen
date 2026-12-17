package com.haylen.plugins.musiccar

import android.content.ContentProvider
import android.content.ContentValues
import android.content.Context
import android.content.Intent
import android.database.Cursor
import android.net.Uri
import android.os.ParcelFileDescriptor
import android.util.Log
import java.io.FileNotFoundException
import java.io.IOException
import java.util.concurrent.ConcurrentHashMap

// The pictures of the library at content addresses, which Android Auto reads the artwork of media items from. The plugin keeps the bytes of each PNG picture that the app handed over, and every app that browses the library receives the right to read the addresses of the pictures, which the provider never exports to other apps. Binder threads read the pictures while the main thread publishes them.
class MusicCarArtwork : ContentProvider() {
    companion object {
        private const val TAG = "music-car"
        private val pictures = ConcurrentHashMap<String, ByteArray>()
        private val clients = ConcurrentHashMap.newKeySet<String>()

        // Keeps the picture of an item and returns its address, which every app that browses the library may read.
        fun publish(context: Context, id: String, bytes: ByteArray): Uri {
            val name = Uri.encode(id) + ".png"
            pictures[name] = bytes
            val address = address(context, name)
            for (client in clients) {
                context.grantUriPermission(client, address, Intent.FLAG_GRANT_READ_URI_PERMISSION)
            }
            return address
        }

        // Lets an app that browses the library read every picture, the ones published already and the ones to come.
        fun allow(context: Context, client: String) {
            if (!clients.add(client)) {
                return
            }
            for (name in pictures.keys) {
                context.grantUriPermission(client, address(context, name), Intent.FLAG_GRANT_READ_URI_PERMISSION)
            }
        }

        private fun address(context: Context, name: String): Uri = Uri.Builder().scheme("content").authority("${context.packageName}.music-car").appendPath(name).build()
    }

    override fun onCreate(): Boolean = true

    override fun getType(uri: Uri): String = "image/png"

    // The bytes go through a pipe that a thread of the provider writes, so the reader streams them as a file. A reader that closes the pipe before the end only stops the copy, which the log tells.
    override fun openFile(uri: Uri, mode: String): ParcelFileDescriptor {
        val bytes = pictures[uri.lastPathSegment] ?: throw FileNotFoundException("The library has no picture at $uri.")
        val (reader, writer) = ParcelFileDescriptor.createPipe()
        Thread {
            try {
                ParcelFileDescriptor.AutoCloseOutputStream(writer).use { stream -> stream.write(bytes) }
            } catch (closed: IOException) {
                Log.i(TAG, "The reader of $uri closed it before its end: ${closed.message}")
            }
        }.start()
        return reader
    }

    override fun query(uri: Uri, projection: Array<out String>?, selection: String?, selectionArgs: Array<out String>?, sortOrder: String?): Cursor? = null

    override fun insert(uri: Uri, values: ContentValues?): Uri? = throw UnsupportedOperationException("The pictures of the library are read only.")

    override fun delete(uri: Uri, selection: String?, selectionArgs: Array<out String>?): Int = throw UnsupportedOperationException("The pictures of the library are read only.")

    override fun update(uri: Uri, values: ContentValues?, selection: String?, selectionArgs: Array<out String>?): Int = throw UnsupportedOperationException("The pictures of the library are read only.")
}
