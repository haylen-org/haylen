package com.haylen.plugins.ridescar

import android.content.pm.ApplicationInfo
import androidx.car.app.CarAppService
import androidx.car.app.Session
import androidx.car.app.SessionInfo
import androidx.car.app.validation.HostValidator

// The car app service that Android Auto and Android Automotive OS bind to when the driver opens Ride Hailing in the car. A debuggable build takes every host, such as the test host of an emulator, and a release build only the hosts that the Car App Library lists as those of Android Auto and Android Automotive OS.
class RidesCarService : CarAppService() {
    override fun createHostValidator(): HostValidator {
        if (applicationInfo.flags and ApplicationInfo.FLAG_DEBUGGABLE != 0) {
            return HostValidator.ALLOW_ALL_HOSTS_VALIDATOR
        }

        return HostValidator.Builder(applicationContext).addAllowedHosts(androidx.car.app.R.array.hosts_allowlist_sample).build()
    }

    override fun onCreateSession(sessionInfo: SessionInfo): Session = RidesCarSession()
}
