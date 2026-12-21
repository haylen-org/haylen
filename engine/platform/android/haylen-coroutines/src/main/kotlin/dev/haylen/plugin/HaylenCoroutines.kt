package dev.haylen.plugin

import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.launch
import kotlin.coroutines.cancellation.CancellationException

// Adds handlers of a plugin written as suspending functions. Each call runs in a coroutine on the main thread, and its result answers the call. A thrown `HaylenFailure` fails it with its code and data, any other exception fails it with the code `exception`, and the coroutine is cancelled when the app cancels the call or its timeout passes.
object HaylenCoroutines {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)

    // Answers `<id>.<method>` of the plugin with the suspending function, until the connection ends or a later handler of the method replaces it.
    @JvmStatic
    fun addHandler(context: HaylenPluginContext, method: String, handler: suspend (params: Any?) -> Any?): HaylenConnection = context.addHandler(method, suspending(handler))

    private fun suspending(function: suspend (params: Any?) -> Any?) = HaylenHandler { params, reply ->
        val job = scope.launch {
            try {
                reply.success(function(params))
            } catch (cancelled: CancellationException) {
                throw cancelled
            } catch (error: Exception) {
                reply.failure(error)
            }
        }

        reply.onCancel { job.cancel() }
    }
}
