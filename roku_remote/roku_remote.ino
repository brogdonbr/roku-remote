// Kids' Roku remote — Wemos D1 mini (ESP8266), USB powered.
// Wiring (drawing: roku-remote-perfboard-back-v2.png):
//   rows    R1..R4 = D1 D2 D5 D6  (INPUT_PULLUP)
//   columns C1..C4 = D7 D0 D3 D8  (one at a time pulled LOW, others floating)
//   room switch middle -> A0, ends -> 3V3 (BASEMENT) / G (FAMILY ROOM)
//   D4 = onboard blue LED (active LOW): short flash = sent, fast blinks = couldn't reach the Roku
// Each press = HTTP POST http://<roku>:8060/keypress/<Key>  (Roku External Control Protocol)

#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include "secrets.h"

// ---- settings ---------------------------------------------------------
const char* ROKU_FAMILY   = ROKU_FAMILY_IP;    // address is in secrets.h
const char* ROKU_BASEMENT = ROKU_BASEMENT_IP;  // address is in secrets.h
const bool  SWAP_ROOMS    = false;            // flip if the switch labels come out backwards
const bool  DRY_RUN       = true;             // true = only print to Serial, never send to a TV
// ----------------------------------------------------------------------

const uint8_t ROWS[4] = {D1, D2, D5, D6};
const uint8_t COLS[4] = {D7, D0, D3, D8};
const uint8_t LED = D4;

// keymap[row][col]; "" = spare spot. "*PLEX" = launch the Plex app.
const char* KEYMAP[4][4] = {
  {"Back",    "Home",  "Up",         "Select"},
  {"Left",    "Right", "Down",       "Play"},
  {"Rev",     "Fwd",   "VolumeDown", "VolumeUp"},
  {"*PLEX",   "",      "",           ""},
};
// Keys that repeat while held (D-pad + volume). Rev/Fwd: each press = faster scan, like the real remote.
bool repeats(const char* k) {
  return !strcmp(k, "Up") || !strcmp(k, "Down") || !strcmp(k, "Left") ||
         !strcmp(k, "Right") || !strcmp(k, "VolumeUp") || !strcmp(k, "VolumeDown");
}

const unsigned long DEBOUNCE_MS = 30, REPEAT_DELAY_MS = 500, REPEAT_EVERY_MS = 200;

int lastKey = -1, stableKey = -1;
unsigned long changedAt = 0, nextRepeat = 0;

void ledOn(bool on) { digitalWrite(LED, on ? LOW : HIGH); }

void blinkFail() {
  for (int i = 0; i < 6; i++) { ledOn(i % 2 == 0); delay(70); }
  ledOn(false);
}

const char* currentRoku() {
  bool basement = analogRead(A0) > 512;   // 3V3 end = BASEMENT
  if (SWAP_ROOMS) basement = !basement;
  return basement ? ROKU_BASEMENT : ROKU_FAMILY;
}

// Returns row*4+col of the pressed button, or -1. (Only one button at a time — no diodes.)
int scanMatrix() {
  for (int c = 0; c < 4; c++) {
    pinMode(COLS[c], OUTPUT);
    digitalWrite(COLS[c], LOW);
    delayMicroseconds(30);
    int hit = -1;
    for (int r = 0; r < 4; r++) if (digitalRead(ROWS[r]) == LOW) { hit = r * 4 + c; break; }
    pinMode(COLS[c], INPUT);   // float again (D3/D8 are boot pins; never leave them driven)
    if (hit >= 0 && KEYMAP[hit / 4][hit % 4][0]) return hit;
  }
  return -1;
}

void send(const char* key) {
  const char* ip = currentRoku();
  String path = (key[0] == '*') ? String("/launch/13535") : String("/keypress/") + key;
  String url = String("http://") + ip + ":8060" + path;
  Serial.printf("%s -> %s\n", key, url.c_str());
  ledOn(true);
  if (DRY_RUN) { delay(40); ledOn(false); return; }

  if (WiFi.status() != WL_CONNECTED) { Serial.println("  no Wi-Fi"); blinkFail(); return; }
  WiFiClient client;
  HTTPClient http;
  http.setTimeout(1200);
  int code = -1;
  if (http.begin(client, url)) { code = http.POST(""); http.end(); }
  ledOn(false);
  Serial.printf("  HTTP %d\n", code);
  if (code != 200) blinkFail();
}

void setup() {
  Serial.begin(115200);
  pinMode(LED, OUTPUT); ledOn(false);
  for (auto r : ROWS) pinMode(r, INPUT_PULLUP);
  for (auto c : COLS) pinMode(c, INPUT);

  WiFi.mode(WIFI_STA);
  WiFi.hostname("kids-roku-remote");
  WiFi.setAutoReconnect(true);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);   // USB powered, so stay snappy
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.printf("\nKids' Roku remote. Connecting to %s", WIFI_SSID);
  // Slow blink while connecting (gives up waiting after 20 s; keeps retrying in the background)
  for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) { ledOn(i % 2); delay(500); Serial.print('.'); }
  ledOn(false);
  Serial.printf("\nWi-Fi: %s  IP %s  MAC %s\n",
                WiFi.status() == WL_CONNECTED ? "OK" : "not yet",
                WiFi.localIP().toString().c_str(), WiFi.macAddress().c_str());
  Serial.printf("Room switch -> %s%s\n", currentRoku(), DRY_RUN ? "  (DRY RUN)" : "");
}

const char* wifiWhy(int st) {
  switch (st) {
    case WL_CONNECTED: return "connected";
    case WL_NO_SSID_AVAIL: return "can't see the network";
    case WL_WRONG_PASSWORD: return "wrong password";
    case WL_CONNECT_FAILED: return "connect failed";
    case WL_DISCONNECTED: return "disconnected / trying";
    case WL_IDLE_STATUS: return "idle";
    default: return "other";
  }
}

void loop() {
  static int lastWifi = -99;
  int st = WiFi.status();
  if (st != lastWifi) {
    lastWifi = st;
    Serial.printf("Wi-Fi: %s", wifiWhy(st));
    if (st == WL_CONNECTED) Serial.printf("  IP %s  RSSI %d", WiFi.localIP().toString().c_str(), WiFi.RSSI());
    Serial.println();
  }
  unsigned long now = millis();
  int k = scanMatrix();
  if (k != lastKey) { lastKey = k; changedAt = now; }

  if (now - changedAt >= DEBOUNCE_MS && k != stableKey) {   // a settled change
    stableKey = k;
    if (k >= 0) {
      const char* key = KEYMAP[k / 4][k % 4];
      send(key);
      nextRepeat = millis() + REPEAT_DELAY_MS;
    }
  } else if (stableKey >= 0 && k == stableKey && now >= nextRepeat) {   // holding
    const char* key = KEYMAP[k / 4][k % 4];
    if (repeats(key)) { send(key); nextRepeat = millis() + REPEAT_EVERY_MS; }
  }
  delay(5);
}
