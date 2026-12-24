package dev.haylen.plugin

import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.launch

// Adds handlers of a plugin written as suspending functions. Each call runs in a coroutine on the main thread, and its result answers the call, with `null` for a function that returns nothing. A thrown `HaylenFailure` fails it with its code and data, any other exception fails it with the code `exception`, and the coroutine is cancelled when the app cancels the call or its timeout passes.
object HaylenCoroutines {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)

    // Answers `<id>.<method>` of the plugin with the suspending function, until the connection ends or a later handler of the method replaces it.
    @JvmStatic
    fun addHandler(context: HaylenPluginContext, method: String, handler: suspend (params: Any?) -> Any?): HaylenConnection = context.addHandler(method, suspending(handler))

    // A handler that ends with a cancellation of its own, such as a timeout that it sets, fails its call like any other exception, while the reply drops the answer of a call that the app gave up.
    private fun suspending(function: suspend (params: Any?) -> Any?) = HaylenHandler { params, reply ->
        val job = scope.launch {
            try {
                val result = function(params)
                reply.success(if (result == Unit) null else result)
            } catch (error: Exception) {
                reply.failure(error)
            }
        }

        reply.onCancel { job.cancel() }
    }
}
