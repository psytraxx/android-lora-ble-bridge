package com.example.lorabridge.data.location

import android.annotation.SuppressLint
import android.content.Context
import android.os.Build
import android.location.Location
import android.location.LocationListener
import android.location.LocationManager
import android.util.Log
import com.example.lorabridge.domain.model.LocationData
import com.google.android.gms.location.FusedLocationProviderClient
import com.google.android.gms.location.LocationServices
import com.google.android.gms.location.Priority
import com.google.android.gms.tasks.CancellationTokenSource
import dagger.hilt.android.qualifiers.ApplicationContext
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.ExperimentalCoroutinesApi
import kotlinx.coroutines.Job
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.launch
import kotlinx.coroutines.tasks.await
import javax.inject.Inject
import javax.inject.Singleton

/**
 * Repository for GPS/Location operations
 * Uses FusedLocationProviderClient for best accuracy
 */
@Singleton
class LocationRepository @Inject constructor(
    @param:ApplicationContext private val context: Context
) {
    private val scope = CoroutineScope(Dispatchers.IO + Job())

    private val locationManager =
        context.getSystemService(Context.LOCATION_SERVICE) as LocationManager
    private val fusedLocationClient: FusedLocationProviderClient =
        LocationServices.getFusedLocationProviderClient(context)

    private val _currentLocation = MutableStateFlow<LocationData?>(null)
    val currentLocation: StateFlow<LocationData?> = _currentLocation.asStateFlow()

    // Track if single update is in progress
    private var singleUpdateJob: Job? = null
    private var gpsListener: LocationListener? = null
    private var networkListener: LocationListener? = null

    companion object {
        private const val TAG = "LocationRepository"
        private const val LOCATION_CACHE_VALIDITY_MS = 60_000L  // 1 minute
    }

    /**
     * Request a single fresh GPS update (event-driven)
     * Used when user sends a message
     * @see UC-2.1: Request Single GPS Update
     */
    @OptIn(ExperimentalCoroutinesApi::class)
    @SuppressLint("MissingPermission")
    fun requestSingleUpdate() {
        Log.d(TAG, "Requesting single GPS update")

        // Cancel any pending update
        cancelSingleUpdate()

        singleUpdateJob = scope.launch {
            try {
                // Try Fused Location Provider first (most accurate + efficient)
                // Cancelling the job also cancels the request, which turns the GPS off
                val cancellation = CancellationTokenSource()
                val location = fusedLocationClient.getCurrentLocation(
                    Priority.PRIORITY_HIGH_ACCURACY,
                    cancellation.token
                ).await(cancellation)

                if (location != null) {
                    updateLocation(location, "Fused")
                    Log.d(TAG, "Got location from Fused provider")
                } else {
                    Log.w(
                        TAG,
                        "Fused provider returned null, falling back to traditional providers"
                    )
                    requestFromTraditionalProviders()
                }
            } catch (e: CancellationException) {
                throw e
            } catch (e: Exception) {
                Log.e(TAG, "Error getting fused location", e)
                requestFromTraditionalProviders()
            }
        }
    }

    /**
     * Fallback to traditional GPS/Network providers
     */
    @SuppressLint("MissingPermission")
    private fun requestFromTraditionalProviders() {
        // GPS provider
        if (locationManager.isProviderEnabled(LocationManager.GPS_PROVIDER)) {
            requestSingleUpdateCompat(LocationManager.GPS_PROVIDER, "GPS") { gpsListener = it }
        }

        // Network provider (fallback)
        if (locationManager.isProviderEnabled(LocationManager.NETWORK_PROVIDER)) {
            requestSingleUpdateCompat(LocationManager.NETWORK_PROVIDER, "Network") {
                networkListener = it
            }
        }
    }

    /**
     * One-shot location request. requestSingleUpdate() is deprecated, so API 30+
     * uses getCurrentLocation(); older devices keep the listener-based path, which
     * is why the caller still hands us a slot to store the listener in.
     */
    @SuppressLint("MissingPermission")
    private fun requestSingleUpdateCompat(
        provider: String,
        label: String,
        storeListener: (LocationListener) -> Unit
    ) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            locationManager.getCurrentLocation(
                provider,
                null,
                context.mainExecutor
            ) { location ->
                location?.let { updateLocation(it, label) }
            }
        } else {
            val listener = LocationListener { location ->
                updateLocation(location, label)
                removeListeners()
            }
            storeListener(listener)
            @Suppress("DEPRECATION")
            locationManager.requestSingleUpdate(provider, listener, null)
        }
        Log.d(TAG, "Requested single update from $label")
    }

    /**
     * Get last known location (from cache or system)
     * @see UC-2.2: Get Last Known Location
     */
    @SuppressLint("MissingPermission")
    suspend fun getLastKnownLocation(): LocationData? {
        // Return cached if recent
        _currentLocation.value?.let { cached ->
            if (System.currentTimeMillis() - cached.timestamp < LOCATION_CACHE_VALIDITY_MS) {
                Log.d(
                    TAG,
                    "Returning cached location (${System.currentTimeMillis() - cached.timestamp}ms old)"
                )
                return cached
            }
        }

        // Try Fused provider
        try {
            val fusedLocation = fusedLocationClient.lastLocation.await()
            if (fusedLocation != null) {
                updateLocation(fusedLocation, "Fused")
                return _currentLocation.value
            }
        } catch (e: Exception) {
            Log.e(TAG, "Error getting fused last location", e)
        }

        // Fallback to GPS, then network
        for ((provider, label) in listOf(
            LocationManager.GPS_PROVIDER to "GPS",
            LocationManager.NETWORK_PROVIDER to "Network"
        )) {
            locationManager.getLastKnownLocation(provider)?.let {
                updateLocation(it, label)
                return _currentLocation.value
            }
        }

        Log.w(TAG, "No location available")
        return _currentLocation.value
    }

    /**
     * Update current location
     */
    private fun updateLocation(location: Location, provider: String) {
        val locationData = location.toLocationData(provider)
        _currentLocation.value = locationData
        Log.d(TAG, "Location updated: $locationData")
    }

    /**
     * Cancel single update request
     */
    fun cancelSingleUpdate() {
        singleUpdateJob?.cancel()
        removeListeners()
    }

    /**
     * Remove location listeners to prevent memory leaks
     */
    private fun removeListeners() {
        gpsListener?.let { locationManager.removeUpdates(it) }
        networkListener?.let { locationManager.removeUpdates(it) }
        gpsListener = null
        networkListener = null
        Log.d(TAG, "Location listeners removed")
    }

    /**
     * Convert Android Location to domain LocationData
     */
    private fun Location.toLocationData(provider: String): LocationData {
        return LocationData(
            latitude = latitude,
            longitude = longitude,
            provider = provider,
            timestamp = time
        )
    }
}
