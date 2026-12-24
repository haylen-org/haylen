package com.haylen.app.uitests

import android.Manifest.permission.CAMERA
import android.Manifest.permission.RECORD_AUDIO
import org.junit.Test

// PLG-016: the default and the front cameras fill the video stream, a photo arrives as JPEG bytes that decode into a texture, and the microphone fills its stream with its level, after the permission dialogs that the screens of the plugin show.
class CameraTests : TestProjectCase() {
    override val code = "PLG-016"
    override val revokedPermissions = listOf(CAMERA, RECORD_AUDIO)

    @Test
    fun theCamerasThePhotoAndTheMicrophoneReachTheApp() {
        tap("Start the camera")
        answerPermission(*ALLOW_WHILE_USING)
        expectCheck("The frames of the camera reach the texture", containing = "reached the texture")
        tap("Take a photo")
        expectCheck("A photo arrives as JPEG bytes", containing = "decoded into a texture")
        saveScreenshot("camera")
        tap("Stop the camera")
        tap("Start the front camera")
        expectCheck("The frames of the front camera reach the texture", containing = "of the front camera")
        saveScreenshot("front-camera")
        tap("Stop the front camera")

        tap("Start the microphone")
        answerPermission(*ALLOW_WHILE_USING)
        expectCheck("The microphone fills its stream and reports its level", containing = "level reports arrived")
        saveScreenshot("microphone")
    }
}
