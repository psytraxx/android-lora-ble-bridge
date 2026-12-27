/**
 * GPS coordinates for outgoing messages, from the Web Geolocation API
 */

export interface LocationData {
  latitude: number;
  longitude: number;
  accuracy: number;
  timestamp: number;
}

type LocationListener = (location: LocationData | null) => void;

const CACHE_MS = 60_000;

export class LocationService {
  private cachedLocation: LocationData | null = null;
  private listeners = new Set<LocationListener>();

  /**
   * Get the current location, at most CACHE_MS old, or null if unavailable
   */
  async getCurrentLocation(): Promise<LocationData | null> {
    if (!navigator.geolocation) {
      console.warn('Geolocation not supported');
      return null;
    }

    if (this.cachedLocation && Date.now() - this.cachedLocation.timestamp < CACHE_MS) {
      return this.cachedLocation;
    }

    let location: LocationData | null = null;
    try {
      const { coords } = await new Promise<GeolocationPosition>((resolve, reject) => {
        navigator.geolocation.getCurrentPosition(resolve, reject, {
          enableHighAccuracy: true,
          timeout: 10_000,
          maximumAge: 0
        });
      });
      location = {
        latitude: coords.latitude,
        longitude: coords.longitude,
        accuracy: coords.accuracy,
        timestamp: Date.now()
      };
      this.cachedLocation = location;
    } catch (error) {
      console.error('Failed to get location:', error);
    }

    for (const listener of this.listeners) {
      listener(location);
    }
    return location;
  }

  /**
   * Subscribe to location updates; returns the unsubscribe function
   */
  onLocationChange(listener: LocationListener): () => void {
    this.listeners.add(listener);
    return () => this.listeners.delete(listener);
  }
}

// Singleton instance
export const locationService = new LocationService();
