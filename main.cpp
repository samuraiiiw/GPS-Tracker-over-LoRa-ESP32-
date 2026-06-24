#include <SPI.h>  
#include <LoRa.h> 
#include "gps.h"
#include <Wire.h>

#define AXP2101_ADDRESS 0x34

#define AXP2101_POWER_STATUS 0x00
#define AXP2101_GPS_POWER 0x4A

void sendMessage(String outgoing);
void receiveMessage(int packetSize);
void enableGPS();

#define RADIO_CS_PIN 18    
#define RADIO_DI0_PIN 26   
#define RADIO_RST_PIN 23   

byte localAddress = 0xAA;          
byte destinationAddress = 0xBB;    
long lastSendTime = 0;             
int interval = 2000;               
int count = 0;                     

#define GPS_ACCURACY 4
#define PERIOD 2000

unsigned long localGPSFixMillis;
unsigned long receivedGPSFixMillis;
unsigned long lastKnownHaversineDistanceMillis;

LatLong localLatlong = {0.0, 0.0};
LatLong lastKnownLocalLatlong = {0.0, 0.0};
LatLong destinationLatlong = {0.0, 0.0};

void setup() {
  Serial.begin(9600);  
  Serial.println("Starting LoRa"); 
  initGPS();

  LoRa.setPins(RADIO_CS_PIN, RADIO_RST_PIN, RADIO_DI0_PIN); 

  if (!LoRa.begin(915E6)) {   
    Serial.println("LoRa init failed. Check your connections.");  
    while (true) {} 
  }
}

void loop() {
  // enableGPS(); //Probao sam da upalim preko PMU cipa ali nece nesto

  if (isGPSAvailable()) {
    getLatLong(&localLatlong);
    Serial.print("Lat-Long: ");
    Serial.print(localLatlong.latitude, GPS_ACCURACY);
    Serial.print(",");
    Serial.print(localLatlong.longitude, GPS_ACCURACY);
    Serial.print("\n");
    // ISPRAVKA: delay(2000) je ovde brisan. Blokirao je ceo loop() na 2 sekunde
    // (LoRa ne bi mogao da salje/prima u tom periodu), a sad vise nije potreban
    // jer getLatLong() odmah isprazni sve dostupne bajtove iz GPS bafera.
  } 


  if (millis() - lastSendTime > interval) {
    String sensorData = String(count++);

    if (isGPSValid(&localLatlong)) {

      if (!isGPSsameAsLastKnown(&lastKnownLocalLatlong, &localLatlong)) {
        localGPSFixMillis = millis();

        lastKnownLocalLatlong.latitude = localLatlong.latitude;
        lastKnownLocalLatlong.longitude = localLatlong.longitude;
      }

      // ISPRAVKA: latlongData se ranije pravio ali NIKAD nije slat - LoRa
      // porukom se slao samo brojac (count). Sada se GPS pozicija stvarno
      // dodaje u poruku koja ide preko LoRa.
      sensorData += "," + String(localLatlong.latitude, GPS_ACCURACY) +
                    "," + String(localLatlong.longitude, GPS_ACCURACY);

      Serial.print("Lat-Long: ");
      Serial.print(localLatlong.latitude, GPS_ACCURACY);
      Serial.print(",");
      Serial.println(localLatlong.longitude, GPS_ACCURACY);
    }

    sendMessage(sensorData);

    Serial.print("Sending data ");
    Serial.print(sensorData);
    Serial.print(" from 0x ");
    Serial.print(localAddress, HEX);
    Serial.print(" to 0x ");
    Serial.println(destinationAddress, HEX);

    lastSendTime = millis();    
    interval = random(2000) + 1000;  
  }

  receiveMessage(LoRa.parsePacket());  
  delay(1000);
}


void enableGPS() {
  Wire.beginTransmission(AXP2101_ADDRESS);
  Wire.write(AXP2101_GPS_POWER); // Select GPS power control register
  Wire.write(0x01); // Write 0x01 to enable GPS power
  Wire.endTransmission();
}

void sendMessage(String outgoing) {
  LoRa.beginPacket();         
  LoRa.write(destinationAddress); 
  LoRa.write(localAddress);        
  LoRa.write(outgoing.length());   
  LoRa.print(outgoing);            
  LoRa.endPacket();                 
}

void receiveMessage(int packetSize) {
  if (packetSize == 0) return;

  int recipient = LoRa.read();
  byte sender = LoRa.read();
  byte incomingLength = LoRa.read();

  String incoming = "";

  while (LoRa.available()) {
    incoming += (char)LoRa.read();
  }

  if (incomingLength != incoming.length()) {
    Serial.println("Error: Message length does not match length");
    return;
  }

  if (recipient != localAddress) {
    Serial.println("Error: Recipient address does not match local address");
    return;
  }

  Serial.print("Received data " + incoming);
  Serial.print(" from 0x" + String(sender, HEX));
  Serial.println(" to 0x" + String(recipient, HEX));
}
