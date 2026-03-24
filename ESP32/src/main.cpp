#include <Arduino.h>
#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <SPIFFS.h>
#include <ArduinoJson.h>
#define ARDUINOJSON_USE_DEPRECATED_STATIC_JSON_DOCUMENT 1

AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

// --- CONFIG WIFI ---
const char* ssid = "TU_WIFI";
const char* password = "TU_PASSWORD";

// IP fija
IPAddress local_IP(192, 168, 1, 50);
IPAddress gateway(192, 168, 1, 1);
IPAddress subnet(255, 255, 255, 0);

// --- Enviar datos por WebSocket ---
void sendWSData() {
  StaticJsonDocument<512> doc;

  doc["ssid"] = WiFi.SSID();
  doc["ip"] = WiFi.localIP().toString();
  doc["rssi"] = WiFi.RSSI();
  doc["mac"] = WiFi.macAddress();

  doc["ram_free"] = ESP.getFreeHeap();
  doc["ram_used"] = ESP.getHeapSize() - ESP.getFreeHeap();
  doc["flash_free"] = ESP.getFreeSketchSpace();
  doc["temp"] = temperatureRead();
  doc["uptime"] = millis() / 1000;

  String json;
  serializeJson(doc, json);
  ws.textAll(json);
}

void setup() {
  Serial.begin(115200);

  if (!SPIFFS.begin(true)) {
    Serial.println("Error montando SPIFFS");
    return;
  }

  WiFi.config(local_IP, gateway, subnet);
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  Serial.print("Conectando");
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }
  Serial.println("\nConectado!");
  Serial.println(WiFi.localIP());

  // --- WebSocket estable ---
  ws.onEvent([](AsyncWebSocket *server, AsyncWebSocketClient *client,
                AwsEventType type, void *arg, uint8_t *data, size_t len) {

    if (type == WS_EVT_CONNECT) {
      Serial.println("Cliente conectado");
    }

    if (type == WS_EVT_DISCONNECT) {
      Serial.println("Cliente desconectado");
    }

    if (type == WS_EVT_DATA) {
      String msg = "";
      for (size_t i = 0; i < len; i++) msg += (char)data[i];

     
      if (msg == "ping") {
        client->text("pong");
        return;
      }
    }
  });

  server.addHandler(&ws);

  // Archivos estáticos
  server.serveStatic("/", SPIFFS, "/")
    .setDefaultFile("index.html")
    .setCacheControl("max-age=86400");

  // API reboot
  server.on("/reboot", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send(200, "text/plain", "Reiniciando ESP32...");
    delay(500);
    ESP.restart();
  });

  server.begin();
}

void loop() {
  ws.cleanupClients();   // elimina clientes muertos

  

  // Enviar datos cada 1s
  static unsigned long lastWS = 0;
  if (millis() - lastWS > 1000) {
    lastWS = millis();
    if (ws.count() > 0) {
      sendWSData();
    }
  }
}
