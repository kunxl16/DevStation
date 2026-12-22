#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

const char* ssid = "YOUR_WIFI_NAME";
const char* password = "YOUR_WIFI_PASSWORD";
String baseURL = "http://YOUR_LAPTOP_IP:5000";
LiquidCrystal_I2C lcd(0x27, 16, 2);
String previousLine1, previousLine2;
int currentScreen = 0;
const int TOTAL_SCREENS = 8;
unsigned long previousTime = 0;
const unsigned long interval = 5000;
const unsigned long focusDuration = 60UL * 1000;
const unsigned long breakDuration = 30UL * 1000;
unsigned long sessionStart = 0;
bool isFocusSession = true;
int completedSessions = 0;
const float CPU_THRESHOLD = 90.0;
const float RAM_THRESHOLD = 85.0;
float latestCPU = 0, latestRAM = 0;
bool statsAvailable = false;
unsigned long lastAlertCheck = 0;
const unsigned long alertInterval = 5000;
unsigned long lastReconnectAttempt = 0;
const unsigned long reconnectInterval = 10000;
bool wasConnected = false;
bool timerVisible = false;
bool spotifyVisible = false;
String songTitle, songArtist;
unsigned long spotifyStart = 0, lastScroll = 0;
unsigned long lastTimerRefresh = 0;

void displayLCD(String line1, String line2) {
    line1 = line1.substring(0, 16);
    line2 = line2.substring(0, 16);
    while (line1.length() < 16) line1 += ' ';
    while (line2.length() < 16) line2 += ' ';
    if (line1 != previousLine1) {
        lcd.setCursor(0, 0);
        lcd.print(line1);
        previousLine1 = line1;
    }
    if (line2 != previousLine2) {
        lcd.setCursor(0, 1);
        lcd.print(line2);
        previousLine2 = line2;
    }
}
void displayMessage(String line1, String line2) {
    Serial.println(line1);
    Serial.println(line2);
    displayLCD(line1, line2);
}
void setup() {
    Serial.begin(115200);
    Wire.begin(21, 22);
    lcd.init();
    lcd.backlight();
    displayMessage("DevStation v1.1", "Starting...");
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(ssid, password);
    Serial.println("Connecting to WiFi...");
    lastReconnectAttempt = millis();
    sessionStart = millis();
    previousTime = millis();
}
void maintainWiFi() {
    if (WiFi.status() == WL_CONNECTED) {
        if (!wasConnected) {
            wasConnected = true;
            timerVisible = false;
            spotifyVisible = false;
            displayMessage("WiFi Connected!", WiFi.localIP().toString());
            previousTime = millis();
            currentScreen = 0;
        }
        return;
    }
    statsAvailable = false;
    if (wasConnected) {
        wasConnected = false;
        timerVisible = false;
        spotifyVisible = false;
        displayMessage("WiFi Offline", "Reconnecting...");
        previousTime = millis();
    }
    unsigned long now = millis();
    if (now - lastReconnectAttempt >= reconnectInterval) {
        lastReconnectAttempt = now;
        Serial.println("Attempting WiFi reconnection...");
        WiFi.reconnect();
    }
}
bool fetchData(String endpoint, JsonDocument &doc) {
    if (WiFi.status() != WL_CONNECTED) return false;
    HTTPClient http;
    if (!http.begin(baseURL + endpoint)) {
        Serial.println("HTTP initialization failed");
        return false;
    }
    http.setConnectTimeout(2000);
    http.setTimeout(7000);
    int responseCode = http.GET();
    bool success = false;
    if (responseCode == 200) {
        DeserializationError error = deserializeJson(doc, http.getString());
        success = !error && doc.is<JsonObject>();
        if (!success) Serial.println("Invalid JSON: " + endpoint);
    } else {
        Serial.printf("API: %s HTTP Error: %d\n", endpoint.c_str(), responseCode);
    }
    http.end();
    return success;
}
void showPCStats() {
    if (!statsAvailable) {
        displayMessage("PC Stats", "Unavailable");
        return;
    }
    displayMessage("CPU: " + String(latestCPU, 2) + "%",
                   "RAM: " + String(latestRAM, 2) + "%");
}
void showServices() {
    JsonDocument doc;
    if (!fetchData("/api/services", doc)) {
        displayMessage("Services", "Unavailable");
        return;
    }
    if (!doc["react"].is<const char*>() || !doc["express"].is<const char*>()) {
        displayMessage("Services", "Invalid data");
        return;
    }
    displayMessage("React: " + doc["react"].as<String>(),
                   "Express: " + doc["express"].as<String>());
}
void showDatabase() {
    JsonDocument doc;
    if (!fetchData("/api/services", doc)) {
        displayMessage("Backend", "Unavailable");
        return;
    }
    if (!doc["mysql"].is<const char*>()) {
        displayMessage("MySQL", "Invalid data");
        return;
    }
    displayMessage("MySQL: " + doc["mysql"].as<String>(), "Backend: ONLINE");
}
void showNetwork() {
    JsonDocument doc;
    if (!fetchData("/api/network", doc)) {
        displayMessage("Network API", "Unavailable");
        return;
    }
    if (!doc["status"].is<const char*>()) {
        displayMessage("Network", "Invalid data");
        return;
    }
    String status = doc["status"].as<String>();
    if (status == "ONLINE") {
        String latency = doc["latency"].is<int>()
            ? "Latency: " + String(doc["latency"].as<int>()) + "ms"
            : String("Latency unknown");
        displayMessage("Internet: ONLINE", latency);
    } else {
        displayMessage("Net: " + status, "Check connection");
    }
}
void showGitHub() {
    JsonDocument doc;
    if (!fetchData("/api/github", doc)) {
        displayMessage("GitHub", "Unavailable");
        return;
    }
    if (!doc["repositories"].is<int>() || !doc["followers"].is<int>()) {
        displayMessage("GitHub", "Invalid data");
        return;
    }
    displayMessage("Repos: " + String(doc["repositories"].as<int>()),
                   "Followers: " + String(doc["followers"].as<int>()));
}
void updateTimer() {
    unsigned long now = millis();
    unsigned long duration = isFocusSession ? focusDuration : breakDuration;
    while (now - sessionStart >= duration) {
        if (isFocusSession) completedSessions++;
        sessionStart += duration;
        isFocusSession = !isFocusSession;
        Serial.println("Session changed!");
        duration = isFocusSession ? focusDuration : breakDuration;
    }
}
void showTimer(bool logOutput) {
    updateTimer();
    unsigned long duration = isFocusSession ? focusDuration : breakDuration;
    unsigned long elapsed = millis() - sessionStart;
    unsigned long remaining = elapsed >= duration ? 0 : duration - elapsed;
    unsigned long totalSeconds = (remaining + 999) / 1000;
    char timeText[24];
    snprintf(timeText, sizeof(timeText), "Time left: %02lu:%02lu",
             totalSeconds / 60, totalSeconds % 60);
    String title = isFocusSession ? "FOCUS SESSION" : "BREAK SESSION";
    displayLCD(title, timeText);
    if (logOutput) {
        Serial.println(title);
        Serial.println(timeText);
        Serial.printf("Completed Sessions: %d\n", completedSessions);
    }
}
void checkSystemAlerts() {
    unsigned long now = millis();
    if (now - lastAlertCheck < alertInterval) return;
    lastAlertCheck = now;
    JsonDocument doc;
    if (!fetchData("/api/stats", doc) ||
        !doc["cpuUsage"].is<float>() || !doc["ramUsage"].is<float>()) {
        statsAvailable = false;
        return;
    }
    float cpu = doc["cpuUsage"], ram = doc["ramUsage"];
    if (!(cpu >= 0 && cpu <= 100 && ram >= 0 && ram <= 100)) {
        statsAvailable = false;
        Serial.println("Invalid utilization values");
        return;
    }
    latestCPU = cpu;
    latestRAM = ram;
    statsAvailable = true;
}
bool showAlert() {
    if (!statsAvailable) return false;
    if (latestCPU >= CPU_THRESHOLD) {
        displayMessage("!! HIGH CPU !!", "CPU: " + String(latestCPU, 2) + "%");
        return true;
    }
    if (latestRAM >= RAM_THRESHOLD) {
        displayMessage("!! HIGH RAM !!", "RAM: " + String(latestRAM, 2) + "%");
        return true;
    }
    return false;
}
void showOwner() {
    displayMessage("Kunal", "IT Engineer");
}
String scrollRow(String value, unsigned long step) {
    if (value.length() <= 16) return value;
    String cycle = value + "   ";
    unsigned int offset = step % cycle.length();
    return (cycle + cycle).substring(offset, offset + 16);
}
void renderSpotify() {
    unsigned long step = (millis() - spotifyStart) / 350;
    displayLCD(scrollRow(songTitle, step), scrollRow(songArtist, step));
}
void showSpotify() {
    JsonDocument doc;
    if (!fetchData("/api/spotify", doc)) {
        displayMessage("Spotify", "Unavailable");
        return;
    }
    String status = doc["status"] | "UNKNOWN";
    if (status != "PLAYING" && status != "PAUSED") {
        displayMessage("Spotify", "No active music");
        return;
    }
    songTitle = doc["title"] | "Unknown song";
    songArtist = doc["artist"] | "Unknown artist";
    if (status == "PAUSED") songArtist = "Paused: " + songArtist;
    spotifyStart = millis();
    lastScroll = spotifyStart;
    spotifyVisible = true;
    Serial.println(songTitle);
    Serial.println(songArtist);
    renderSpotify();
}
void loop() {
    maintainWiFi();
    updateTimer();
    checkSystemAlerts();
    unsigned long now = millis();
    if (now - previousTime >= (spotifyVisible ? 12000UL : interval)) {
        Serial.println("--------------------");
        timerVisible = false;
        spotifyVisible = false;
        if (showAlert()) {
            // Keep next screen unchanged during alert.
        } else if (WiFi.status() != WL_CONNECTED && currentScreen != 5) {
            displayMessage("WiFi Offline", "Reconnecting...");
            currentScreen = 5;
        } else {
            switch (currentScreen) {
                case 0: showPCStats(); break;
                case 1: showServices(); break;
                case 2: showDatabase(); break;
                case 3: showNetwork(); break;
                case 4: showGitHub(); break;
                case 5: showTimer(true); timerVisible = true; break;
                case 6: showOwner(); break;
                case 7: showSpotify(); break;
            }
            currentScreen = (currentScreen + 1) % TOTAL_SCREENS;
        }
        previousTime = millis();
        lastTimerRefresh = previousTime;
    } else if (timerVisible && now - lastTimerRefresh >= 1000) {
        lastTimerRefresh = now;
        showTimer(false);
    }
    if (spotifyVisible && millis() - lastScroll >= 350) {
        lastScroll = millis();
        renderSpotify();
    }
    delay(1);
}
