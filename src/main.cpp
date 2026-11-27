#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <TinyGPSPlus.h>
#include <HardwareSerial.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ==================================================
// 1. WIFI SETTINGS
// ==================================================

const char* WIFI_SSID = "Nudge-Gen";
const char* WIFI_PASSWORD = "@1Nudge2025";

// ==================================================
// 2. GEOLINKER SETTINGS
// ==================================================

const char* API_KEY = "cd_ish_271126_24A_t5";

const char* DEVICE_ID = "ESP32S3_GPS_Tracker";

const char* GEO_URL =
    "https://circuitdigest.cloud/api/v1/geolinker";

// ==================================================
// 3. GPS MODULE - GY-GPS6MV2
// ==================================================

#define GPS_RX 18
#define GPS_TX 17

HardwareSerial GPS(1);

TinyGPSPlus gps;

// ==================================================
// 4. OLED DISPLAY - SPI
// ==================================================

#define OLED_MOSI 11
#define OLED_CLK  12
#define OLED_CS   10
#define OLED_DC   8
#define OLED_RES  9

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

Adafruit_SSD1306 display(
    SCREEN_WIDTH,
    SCREEN_HEIGHT,
    &SPI,
    OLED_DC,
    OLED_RES,
    OLED_CS
);

// ==================================================
// 5. LED CONNECTIONS
// ==================================================

#define GPS_LED  6
#define WIFI_LED 7

// ==================================================
// 6. TIMING
// ==================================================

unsigned long lastUpload = 0;
unsigned long lastDisplay = 0;

const unsigned long UPLOAD_INTERVAL = 15000;
const unsigned long DISPLAY_INTERVAL = 1000;

// ==================================================
// 7. FUNCTION DECLARATIONS
// ==================================================

void connectWiFi();
void updateOLED();
void sendLocation();

// ==================================================
// 8. SETUP
// ==================================================

void setup() {

    Serial.begin(115200);

    // Start GPS serial communication
    GPS.begin(
        9600,
        SERIAL_8N1,
        GPS_RX,
        GPS_TX
    );

    // Start SPI communication for OLED
    SPI.begin(
        OLED_CLK,
        -1,
        OLED_MOSI,
        OLED_CS
    );

    // Configure LEDs
    pinMode(GPS_LED, OUTPUT);
    pinMode(WIFI_LED, OUTPUT);

    digitalWrite(GPS_LED, LOW);
    digitalWrite(WIFI_LED, LOW);

    // Initialize OLED
    if (!display.begin(SSD1306_SWITCHCAPVCC)) {

        Serial.println("OLED initialization failed!");

        while (true) {
            delay(1000);
        }
    }

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(0, 0);

    display.println("ESP32-S3 GPS");
    display.println("Tracker");
    display.println();
    display.println("Starting...");

    display.display();

    delay(1500);

    // Connect to Wi-Fi
    connectWiFi();
}

// ==================================================
// 9. WIFI CONNECTION
// ==================================================

void connectWiFi() {

    WiFi.mode(WIFI_STA);

    WiFi.begin(
        WIFI_SSID,
        WIFI_PASSWORD
    );

    Serial.println("Connecting to Wi-Fi...");

    display.clearDisplay();
    display.setCursor(0, 0);
    display.println("Connecting WiFi...");
    display.display();

    unsigned long startTime = millis();

    while (
        WiFi.status() != WL_CONNECTED &&
        millis() - startTime < 20000
    ) {

        delay(500);

        Serial.print(".");
    }

    if (WiFi.status() == WL_CONNECTED) {

        Serial.println();
        Serial.println("Wi-Fi connected!");

        Serial.print("IP Address: ");
        Serial.println(WiFi.localIP());

        digitalWrite(WIFI_LED, HIGH);

    } else {

        Serial.println();
        Serial.println("Wi-Fi connection failed.");

        digitalWrite(WIFI_LED, LOW);
    }
}

// ==================================================
// 10. MAIN LOOP
// ==================================================

void loop() {

    // Read GPS data continuously
    while (GPS.available()) {

        gps.encode(GPS.read());
    }

    // GPS LED indicates a valid location fix
    digitalWrite(
        GPS_LED,
        gps.location.isValid() ? HIGH : LOW
    );

    // Wi-Fi LED indicates internet connection
    digitalWrite(
        WIFI_LED,
        WiFi.status() == WL_CONNECTED ? HIGH : LOW
    );

    // Update OLED every second
    if (millis() - lastDisplay >= DISPLAY_INTERVAL) {

        lastDisplay = millis();

        updateOLED();
    }

    // Reconnect to Wi-Fi if disconnected
    if (WiFi.status() != WL_CONNECTED) {

        connectWiFi();
    }

    // Upload GPS location every 15 seconds
    if (millis() - lastUpload >= UPLOAD_INTERVAL) {

        lastUpload = millis();

        if (
            gps.location.isValid() &&
            gps.date.isValid() &&
            gps.time.isValid()
        ) {

            if (WiFi.status() == WL_CONNECTED) {

                sendLocation();

            } else {

                Serial.println("No Wi-Fi connection.");
            }

        } else {

            Serial.println("Waiting for GPS fix...");
        }
    }
}

// ==================================================
// 11. OLED DISPLAY
// ==================================================

void updateOLED() {

    display.clearDisplay();

    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);

    display.setCursor(0, 0);

    display.println("GPS TRACKER");
    display.println("----------------");

    // GPS status
    display.print("GPS: ");
    Serial.print("GPS chars: ");
Serial.print(gps.charsProcessed());
Serial.print("  checksum OK: ");
Serial.print(gps.passedChecksum());
Serial.print("  satellites: ");
Serial.println(gps.satellites.value());

    if (gps.location.isValid()) {

        display.println("FIXED");

    } else {

        display.println("SEARCHING");
    }

    // Wi-Fi status
    display.print("WiFi: ");

    if (WiFi.status() == WL_CONNECTED) {

        display.println("CONNECTED");

    } else {

        display.println("DISCONNECTED");
    }

    display.println("----------------");

    // GPS coordinates
    if (gps.location.isValid()) {

        display.print("Lat: ");
        display.println(gps.location.lat(), 6);

        display.print("Lon: ");
        display.println(gps.location.lng(), 6);

        display.print("Sats: ");
        display.println(gps.satellites.value());

    } else {

        display.println("Waiting for GPS...");
    }

    display.display();
}

// ==================================================
// 12. SEND LOCATION TO GEOLINKER
// ==================================================

void sendLocation() {

    WiFiClientSecure client;

    // Simplifies initial HTTPS testing.
    // Use certificate verification for deployment.
    client.setInsecure();

    HTTPClient http;

    if (!http.begin(client, GEO_URL)) {

        Serial.println("HTTP connection failed.");

        return;
    }

    // Request headers
    http.addHeader(
        "Content-Type",
        "application/json"
    );

    http.addHeader(
        "Authorization",
        String("Bearer ") + API_KEY
    );

    // GPS date and time in UTC
    char timestamp[25];

    snprintf(
        timestamp,
        sizeof(timestamp),
        "%04d-%02d-%02dT%02d:%02d:%02dZ",
        gps.date.year(),
        gps.date.month(),
        gps.date.day(),
        gps.time.hour(),
        gps.time.minute(),
        gps.time.second()
    );

    // Build JSON payload
    String body = "{";

    body += "\"device_id\":\"";
    body += DEVICE_ID;
    body += "\",";

    body += "\"timestamp\":[\"";
    body += timestamp;
    body += "\"],";

    body += "\"lat\":[";
    body += String(gps.location.lat(), 6);
    body += "],";

    body += "\"long\":[";
    body += String(gps.location.lng(), 6);
    body += "],";

    body += "\"speed\":[";
    body += String(gps.speed.kmph(), 2);
    body += "],";

    body += "\"altitude\":[";
    body += String(gps.altitude.meters(), 2);
    body += "],";

    body += "\"satellites\":[";
    body += String(gps.satellites.value());
    body += "],";

    body += "\"payload\":[{\"hdop\":";
    body += String(gps.hdop.hdop(), 2);
    body += "}]";

    body += "}";

    // Display data in Serial Monitor
    Serial.println();
    Serial.println("Sending GPS location...");

    Serial.print("Latitude: ");
    Serial.println(gps.location.lat(), 6);

    Serial.print("Longitude: ");
    Serial.println(gps.location.lng(), 6);

    Serial.println("Sending request...");

    // Send HTTP POST request
    int httpCode = http.POST(body);

    Serial.print("HTTP Response: ");
    Serial.println(httpCode);

    if (httpCode >= 200 && httpCode < 300) {

        Serial.println("Location uploaded successfully!");

    } else {

        Serial.println("Location upload failed.");

        if (httpCode > 0) {

            Serial.println(http.getString());
        }
    }

    http.end();
}