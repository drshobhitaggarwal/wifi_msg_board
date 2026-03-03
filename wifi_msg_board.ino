#include "Arduino.h"
#include "HT_SSD1306Wire.h" 
#include <WiFi.h> 
#include <WebServer.h> 
#include <EEPROM.h> 
#include <ESPmDNS.h>

// --- Hardware & Server ---
static SSD1306Wire display(0x3c, 500000, SDA_OLED, SCL_OLED, GEOMETRY_128_64, RST_OLED);
WebServer server(80);

// --- Configuration ---
#define EEPROM_SIZE 128  
const char* ssid = "ssid";            //MODIFY         
const char* password = "password";    //MODIFY
const char* admin_user = "admin";     //MODIFY
const char* admin_pass = "pass";      //MODIFY

// --- Variables ---
String currentMessage = "Welcome Dr. Shobhit";
String thoughtOfDay = "Keep Innovating and stay curious!";

unsigned long lastScrollTime = 0;
const int SCROLL_DELAY = 30; 

// Separate positions for independent scrolling
int mainPos = 0;
int thoughtPos = 0;

bool wifiConnected = false;

// --- EEPROM Helpers ---
void saveStringToEEPROM(int startAddr, String data) {
  int len = data.length();
  if (len > 63) len = 63; 
  for (int i = 0; i < len; i++) EEPROM.write(startAddr + i, data[i]);
  EEPROM.write(startAddr + len, '\0');
  EEPROM.commit();
}

String readStringFromEEPROM(int startAddr) {
  String res = "";
  for (int i = 0; i < 64; i++) {
    char c = EEPROM.read(startAddr + i);
    if (c == '\0' || (uint8_t)c == 0xFF) break;
    res += c;
  }
  return res;
}

// --- Auth & Web Handlers ---
bool is_authenticated() {
  if (server.hasHeader("Cookie") && server.header("Cookie").indexOf("ESPSESSIONID=1") != -1) return true;
  return false;
}

void handleLogin() {
  String html = "<html><head><meta name='viewport' content='width=device-width, initial-scale=1'></head>"
                "<body style='background:#121212;color:white;text-align:center;padding-top:50px;font-family:sans-serif;'>"
                "<h2>Board Login</h2><form action='/login' method='POST'>"
                "<input type='text' name='user' placeholder='User'><br><br>"
                "<input type='password' name='pass' placeholder='Pass'><br><br>"
                "<button type='submit' style='background:#4CAF50;color:white;padding:10px;'>Login</button>"
                "</form></body></html>";
  server.send(200, "text/html", html);
}

void handleRoot() {
  if (!is_authenticated()) { server.sendHeader("Location", "/login"); server.send(301); return; }
  String html = "<html><head><meta name='viewport' content='width=device-width, initial-scale=1'></head>"
                "<body style='background:#121212;color:white;text-align:center;font-family:sans-serif;'>"
                "<h1>Admin Dashboard</h1>"
                "<form action='/update' method='POST'>"
                "<p>Main Message (Scrolling):</p><input type='text' name='msg' value='"+currentMessage+"' style='width:80%;padding:10px;'><br>"
                "<p>Thought of the Day (Scrolling):</p><input type='text' name='thought' value='"+thoughtOfDay+"' style='width:80%;padding:10px;'><br><br>"
                "<input type='submit' value='Update Board' style='padding:10px;background:#4CAF50;color:white;border:none;'>"
                "</form></body></html>";
  server.send(200, "text/html", html);
}

void handleUpdate() {
  if (is_authenticated()) {
    if (server.hasArg("msg")) {
      currentMessage = server.arg("msg");
      saveStringToEEPROM(0, currentMessage);
      mainPos = 0;
    }
    if (server.hasArg("thought")) {
      thoughtOfDay = server.arg("thought");
      saveStringToEEPROM(64, thoughtOfDay);
      thoughtPos = 0;
    }
  }
  server.sendHeader("Location", "/");
  server.send(301);
}

void setup() {
  pinMode(Vext, OUTPUT);
  digitalWrite(Vext, LOW); 
  delay(100);
  
  EEPROM.begin(EEPROM_SIZE);
  display.init();
  display.flipScreenVertically();
  
  String m = readStringFromEEPROM(0);
  String t = readStringFromEEPROM(64);
  if (m != "") currentMessage = m;
  if (t != "") thoughtOfDay = t;

  WiFi.begin(ssid, password);
  int c = 0;
  while (WiFi.status() != WL_CONNECTED && c < 20) { delay(500); c++; }

  if (WiFi.status() == WL_CONNECTED) {
    wifiConnected = true;
    MDNS.begin("messageboard");
    const char * h[] = {"Cookie"};
    server.collectHeaders(h, 1);
    server.on("/", handleRoot);
    server.on("/login", HTTP_GET, handleLogin);
    server.on("/login", HTTP_POST, [](){
      if (server.arg("user") == admin_user && server.arg("pass") == admin_pass) {
        server.sendHeader("Set-Cookie", "ESPSESSIONID=1");
        server.sendHeader("Location", "/");
        server.send(301);
      } else { server.sendHeader("Location", "/login"); server.send(301); }
    });
    server.on("/update", HTTP_POST, handleUpdate);
    server.begin();
  }
}

void loop() {
  if (wifiConnected) server.handleClient();

  if (millis() - lastScrollTime > SCROLL_DELAY) {
    lastScrollTime = millis();
    display.clear();
    
    // --- Header ---
    display.setFont(ArialMT_Plain_10);
    display.drawString(0, 0, "Dr. Shobhit Aggarwal");
    display.drawHorizontalLine(0, 11, 128);
    
    // --- Middle: Main Message Scrolling Logic ---
    display.setFont(ArialMT_Plain_24);
    int mainWidth = display.getStringWidth(currentMessage);
    if (mainWidth > 128) {
      display.drawString(128 - mainPos, 18, currentMessage);
      mainPos += 2; // Speed of large text
      if (mainPos > mainWidth + 128) mainPos = 0;
    } else {
      display.drawString((128 - mainWidth) / 2, 18, currentMessage);
    }

    // --- Footer: Thought of the Day Scrolling Logic ---
    display.drawHorizontalLine(0, 50, 128);
    display.setFont(ArialMT_Plain_10);
    int thoughtWidth = display.getStringWidth(thoughtOfDay);
    
    if (thoughtWidth > 128) {
      display.drawString(128 - thoughtPos, 53, thoughtOfDay);
      thoughtPos += 1; // Slower speed for small text is easier to read
      if (thoughtPos > thoughtWidth + 128) thoughtPos = 0;
    } else {
      display.drawString((128 - thoughtWidth) / 2, 53, thoughtOfDay);
    }
    
    display.display();
  }
}
