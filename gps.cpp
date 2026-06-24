#include "gps.h"
#include <HardwareSerial.h>
#include <TinyGPSPlus.h>
#include <math.h>

#define GPS_SERIAL_NUM 1
#define GPS_RX_PIN 34
#define GPS_TX_PIN 12
#define GPS_RX_BUFFER_SIZE 1024

HardwareSerial GPSSerial(GPS_SERIAL_NUM);
TinyGPSPlus gps;

void initGPS() {
  // Veci RX bafer je potreban jer ga ne citamo na svakih par milisekundi
  // (u loop() ima delay() pozivi), pa bi sa default baferom (256B na ESP32)
  // dolazilo do gubljenja NMEA podataka pre nego stignemo da ih procitamo.
  GPSSerial.setRxBufferSize(GPS_RX_BUFFER_SIZE);
  GPSSerial.begin(9600, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  Serial.println("GPS INICIJALIZOVAN");
}

bool isGPSAvailable() {
  if (GPSSerial.available() > 0) {
    Serial.println("Gps is Available: ");
    return true;
  }
  Serial.println("Gps is NOT Available");
  return false;
}

bool isGPSValid(LatLong *localLatlong) {
  if (localLatlong->latitude == 0.000 || localLatlong->longitude == 0.000) {
    return false;
  }
  return true;
}

void getLatLong(struct LatLong *ll) {
  // ISPRAVKA: ranije se citao samo JEDAN bajt po pozivu (gps.encode(GPSSerial.read())).
  // GPS modul salje desetine/stotine bajtova u sekundi, pa se NMEA recenica
  // skoro nikad nije uspela kompletno sastaviti, a localLatlong je ostajao {0,0}.
  // Sada se isprazne SVI trenutno dostupni bajtovi iz bafera pri svakom pozivu.
  while (GPSSerial.available() > 0) {
    gps.encode(GPSSerial.read());
  }

  if (gps.location.isUpdated()) {
    ll->latitude = gps.location.lat();   // double TinyGPSLocation::lat()
    ll->longitude = gps.location.lng();  // double TinyGPSLocation::lng()
  }
}

bool isGPSsameAsLastKnown(struct LatLong *lastKnown, struct LatLong *currentKnown) {
  if (lastKnown->latitude == currentKnown->latitude) {
    if (lastKnown->longitude == currentKnown->longitude) {
      return true;
    }
  }

  return false;
}

// Haversine formula - racuna rastojanje (u metrima) izmedju dve GPS tacke.
// Bila je deklarisana u gps.h ali nigde implementirana - dodato da bi
// lastKnownHaversineDistanceMillis logika iz main.cpp mogla da se iskoristi
// kad budes hteo da racunas koliko si daleko od poslednje poznate/peer pozicije.
double distance(double lat1, double lng1, double lat2, double lng2) {
  const double EARTH_RADIUS_M = 6371000.0;

  double lat1Rad = lat1 * M_PI / 180.0;
  double lat2Rad = lat2 * M_PI / 180.0;
  double deltaLatRad = (lat2 - lat1) * M_PI / 180.0;
  double deltaLngRad = (lng2 - lng1) * M_PI / 180.0;

  double a = sin(deltaLatRad / 2.0) * sin(deltaLatRad / 2.0) +
             cos(lat1Rad) * cos(lat2Rad) *
             sin(deltaLngRad / 2.0) * sin(deltaLngRad / 2.0);
  double c = 2.0 * atan2(sqrt(a), sqrt(1.0 - a));

  return EARTH_RADIUS_M * c;
}
