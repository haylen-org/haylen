package com.haylen.app.uitests

import android.content.ContentValues
import android.content.Intent
import android.net.Uri
import android.os.Build
import android.provider.MediaStore
import org.junit.After
import org.junit.Assume.assumeTrue
import org.junit.Test

// PLG-036: a note of the type that the plugin "native-demo" declares opens the app from another app, which lets it read the note only through its "content" URI, as the Files app does. The app that runs hears it as "fileOpened" and reads its text from the copy that the engine made. The space in the name of the note reaches the app as it is.
class OpenedFileTests : TestProjectCase() {
    companion object {
        const val OPENED = "A file opens the app"
        const val NAME = "island note.demonote"
        const val MIME_TYPE = "application/x-native-demo-note"
        const val TEXT = "The tide turns at noon."
    }

    override val code = "PLG-036"

    private var note: Uri? = null

    @After
    fun removeNote() {
        note?.let { instrumentation.context.contentResolver.delete(it, null, null) }
    }

    @Test
    fun aFileReachesTheAppThatRuns() {
        assumeTrue("Android 9 and earlier have no shared folder that a test writes to without a permission.", Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q)
        expectCheck(OPENED, state = "Waiting")
        val shared = saveNote()
        note = shared
        val intent = Intent(Intent.ACTION_VIEW)
        intent.setDataAndType(shared, MIME_TYPE)
        intent.setPackage(identifier)
        intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_GRANT_READ_URI_PERMISSION)
        instrumentation.context.startActivity(intent)
        expectCheck(OPENED, containing = "Files: 1. The file \"$NAME\" says \"$TEXT\".")
        saveScreenshot("file-opened")
    }

    // Saves the note in the downloads that the device shares between its apps, as a download of a browser, and returns its "content" URI.
    private fun saveNote(): Uri {
        val resolver = instrumentation.context.contentResolver
        val values = ContentValues()
        values.put(MediaStore.MediaColumns.DISPLAY_NAME, NAME)
        values.put(MediaStore.MediaColumns.MIME_TYPE, MIME_TYPE)
        val uri = resolver.insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, values) ?: error("The device saves no file in its downloads.")
        val output = resolver.openOutputStream(uri) ?: error("The device opens no file of its downloads.")
        output.use { it.write("$TEXT\n".toByteArray()) }
        return uri
    }
}
