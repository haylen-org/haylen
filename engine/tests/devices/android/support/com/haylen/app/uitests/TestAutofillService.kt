package com.haylen.app.uitests

import android.app.assist.AssistStructure
import android.os.Build
import android.os.CancellationSignal
import android.service.autofill.AutofillService
import android.service.autofill.Dataset
import android.service.autofill.Field
import android.service.autofill.FillCallback
import android.service.autofill.FillRequest
import android.service.autofill.FillResponse
import android.service.autofill.Presentations
import android.service.autofill.SaveCallback
import android.service.autofill.SaveRequest
import android.view.View
import android.view.autofill.AutofillId
import android.view.autofill.AutofillValue
import android.widget.RemoteViews
import androidx.annotation.RequiresApi

// A password manager of the UI tests, which a test makes the autofill service of the device while it runs: it offers one saved sign in, whose name and password it fills into the fields whose autofill hints name a user name or an email and a password, so a test proves that the fields of an app reach the password managers of the system and take what they fill.
@RequiresApi(Build.VERSION_CODES.TIRAMISU)
class TestAutofillService : AutofillService() {
    companion object {
        // The words of the saved sign in that the menu of the system shows over the field.
        const val PRESENTATION = "Saved sign in of the UI tests"
        const val USERNAME = "ilha@haylen.dev"
        const val PASSWORD = "mar"
        val USERNAME_HINTS = setOf(View.AUTOFILL_HINT_USERNAME, View.AUTOFILL_HINT_EMAIL_ADDRESS)
    }

    override fun onFillRequest(request: FillRequest, cancellationSignal: CancellationSignal, callback: FillCallback) {
        val structure = request.fillContexts.last().structure
        val fields = mutableMapOf<String, AutofillId>()
        for (index in 0 until structure.windowNodeCount) {
            collect(structure.getWindowNodeAt(index).rootViewNode, fields)
        }

        val username = fields["username"]
        val password = fields["password"]
        if (username == null && password == null) {
            callback.onSuccess(null)
            return
        }

        val menu = RemoteViews(packageName, android.R.layout.simple_list_item_1)
        menu.setTextViewText(android.R.id.text1, PRESENTATION)
        val dataset = Dataset.Builder(Presentations.Builder().setMenuPresentation(menu).build())
        if (username != null) {
            dataset.setField(username, Field.Builder().setValue(AutofillValue.forText(USERNAME)).build())
        }

        if (password != null) {
            dataset.setField(password, Field.Builder().setValue(AutofillValue.forText(PASSWORD)).build())
        }

        callback.onSuccess(FillResponse.Builder().addDataset(dataset.build()).build())
    }

    override fun onSaveRequest(request: SaveRequest, callback: SaveCallback) {
        callback.onSuccess()
    }

    // Finds the first field that takes a user name and the first that takes a password, among the views and the virtual views of the window.
    private fun collect(node: AssistStructure.ViewNode, fields: MutableMap<String, AutofillId>) {
        val hints = node.autofillHints?.toSet().orEmpty()
        val id = node.autofillId
        if (id != null && hints.any { hint -> hint in USERNAME_HINTS }) {
            fields.putIfAbsent("username", id)
        }

        if (id != null && View.AUTOFILL_HINT_PASSWORD in hints) {
            fields.putIfAbsent("password", id)
        }

        for (index in 0 until node.childCount) {
            collect(node.getChildAt(index), fields)
        }
    }
}
