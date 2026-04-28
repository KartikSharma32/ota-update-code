#include <WiFi.h>
#include <HTTPClient.h>
#include <Update.h>
// WiFi credentials
const char* ssid = "Shunya Ekai"; // put your wifi name
const char* password = "SES@01622"; // put your wifi password
const char* firmwareUrl = "https://github.com/KartikSharma32/esp_ota_update_github/releases/download/esp_32/light_led.ino.bin";
const char* versionUrl = "https://raw.githubusercontent.com/KartikSharma32/esp_ota_update_github/refs/heads/main/version.txt";
const char* currentFirmwareVersion = "1.0.1";
const unsigned long updateCheckInterval = 5 * 60 * 1000;  // 5 minutes in milliseconds
unsigned long lastUpdateCheck = 0;

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\nStarting ESP32 OTA Update");
  connectToWiFi();
  Serial.println("Device is ready.");
  Serial.println("Current Firmware Version: " + String(currentFirmwareVersion));
  checkForFirmwareUpdate();
}
void loop() {
  Serial.println("Current Firmware Version: " + String(currentFirmwareVersion));
  delay(3000);  // delay to prevent flooding serial
}
void connectToWiFi() {
  Serial.print("Connecting to WiFi");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected");
  Serial.println("IP address: " + WiFi.localIP().toString());
}
void checkForFirmwareUpdate() {
  Serial.println("Checking for firmware update...");
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi not connected");
    return;
  }
  // Step 1: Fetch the latest version from GitHub
  String latestVersion = fetchLatestVersion();
  if (latestVersion == "") {
    Serial.println("Failed to fetch latest version");
    return;
  }
  Serial.println("Current Firmware Version: " + String(currentFirmwareVersion));
  Serial.println("Latest Firmware Version: " + latestVersion);
  // Step 2: Compare versions
  if (latestVersion != currentFirmwareVersion) {
    Serial.println("New firmware available. Starting OTA update...");
    downloadAndApplyFirmware();
  } else {
    Serial.println("Device is up to date.");
  }
}
String fetchLatestVersion() {
  HTTPClient http;
  http.begin(versionUrl);
  int httpCode = http.GET();
  if (httpCode == HTTP_CODE_OK) {
    String latestVersion = http.getString();
    latestVersion.trim();  // Remove any extra whitespace
    http.end();
    return latestVersion;
  } else {
    Serial.printf("Failed to fetch version. HTTP code: %d\n", httpCode);
    http.end();
    return "";
  }
}
void downloadAndApplyFirmware() {
  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.begin(firmwareUrl);
  int httpCode = http.GET();
  Serial.printf("HTTP GET code: %d\n", httpCode);
  if (httpCode == HTTP_CODE_OK) {
    int contentLength = http.getSize();
    Serial.printf("Firmware size: %d bytes\n", contentLength);
    if (contentLength > 0) {
      WiFiClient* stream = http.getStreamPtr();
      if (startOTAUpdate(stream, contentLength)) {
        Serial.println("OTA update successful, restarting...");
        delay(2000);
        ESP.restart();
      } else {
        Serial.println("OTA update failed");
      }
    } else {
      Serial.println("Invalid firmware size");
    }
  } else {
    Serial.printf("Failed to fetch firmware. HTTP code: %d\n", httpCode);
  }
  http.end();
}

bool startOTAUpdate(WiFiClient* client, int contentLength) { //Take incoming firmware stream and write it into ESP32 flash memory
  Serial.println("Initializing update...");                         
  if (!Update.begin(contentLength)) {                                                  //Checks available OTA partition Reserves space Prepares flash for writing
    Serial.printf("Update begin failed: %s\n", Update.errorString());
    return false;
  }
  Serial.println("Writing firmware...");
  size_t written = 0;              //racks how many bytes written to flash
  int progress = 0;                 //Converts bytes → percentage
  int lastProgress = 0;
  // Timeout variables
  const unsigned long timeoutDuration = 120*1000;  // 10 seconds timeout
  unsigned long lastDataTime = millis();
  while (written < contentLength) {                 //Runs until full firmware is written
    if (client->available()) {                      //Checks if data has arrived from server
      uint8_t buffer[128];
      size_t len = client->read(buffer, sizeof(buffer));
      if (len > 0) {
        Update.write(buffer, len);                 //Writes to OTA partition Handles flash sectors Ensures alignment
        written += len;
        // Calculate and print progress
        progress = (written * 100) / contentLength;
        if (progress != lastProgress) {
          Serial.printf("Writing Progress: %d%%\n", progress);
          lastProgress = progress;
        }
      }
    }
    // Check for timeout
    if (millis() - lastDataTime > timeoutDuration) {
      Serial.println("Timeout: No data received for too long. Aborting update...");
      Update.abort();                                                                  //If no data received: Abort update
      return false;
    }
    yield();
  }
  Serial.println("\nWriting complete");
  if (written != contentLength) {
    Serial.printf("Error: Write incomplete. Expected %d but got %d bytes\n", contentLength, written);
    Update.abort();
    return false;
  }
  if (!Update.end()) {
    Serial.printf("Error: Update end failed: %s\n", Update.errorString());
    return false;
  }
  Serial.println("Update successfully completed");
  return true;
}