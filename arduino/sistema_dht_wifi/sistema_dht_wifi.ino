/*
 * Puente Serial → Supabase via WiFi para ESP-32S
 *
 * Recibe lecturas JSON del Arduino por Serial2 (GPIO 16) y las sube
 * a Supabase via HTTP POST cada vez que llega una línea completa.
 *
 * Credenciales en wifi_config.h (copiá wifi_config.h.example y completá).
 *
 * Librerías requeridas:
 *   El ESP32 core (WiFi.h, HTTPClient.h) viene incluido al instalar la placa.
 *
 * Conexión con Arduino:
 *   Arduino TX (pin 1) → divisor de voltaje (1kΩ + 2kΩ) → ESP32 GPIO 16
 *   Arduino GND        → ESP32 GND  (¡imprescindible!)
 *
 * Formato JSON esperado desde Arduino:
 *   {"temperatura":25.5,"humedad":60.0,"estado_humedad":"NORMAL"}
 */

#include <WiFi.h>
#include <HTTPClient.h>
#include <esp_wifi.h>
#include "wifi_config.h"

#define RX2_PIN 16   // recibe datos del Arduino
#define TX2_PIN 17   // no se usa, pero Serial2 lo necesita declarado


// ── Parseo JSON manual ────────────────────────────────────────────────────────

float extraerFloat(const String& json, const String& clave) {
    String buscar = "\"" + clave + "\":";
    int pos = json.indexOf(buscar);
    if (pos == -1) return NAN;
    pos += buscar.length();
    int fin = json.indexOf(',', pos);
    if (fin == -1) fin = json.indexOf('}', pos);
    return json.substring(pos, fin).toFloat();
}

String extraerString(const String& json, const String& clave) {
    String buscar = "\"" + clave + "\":\"";
    int pos = json.indexOf(buscar);
    if (pos == -1) return "";
    pos += buscar.length();
    int fin = json.indexOf('"', pos);
    return json.substring(pos, fin);
}


// ── WiFi ──────────────────────────────────────────────────────────────────────

const char* mensajeEstadoWifi(int status) {
    switch (status) {
        case WL_NO_SSID_AVAIL:   return "red no encontrada (¿SSID correcto? ¿2.4 GHz?)";
        case WL_CONNECT_FAILED:  return "contraseña incorrecta o red incompatible (WPA3?)";
        case WL_CONNECTION_LOST: return "conexión perdida";
        case WL_DISCONNECTED:    return "desconectado";
        default:                 return "desconocido";
    }
}

void escanearRedes() {
    Serial.println("Escaneando redes WiFi...");
    int n = WiFi.scanNetworks();
    if (n == 0) {
        Serial.println("  No se detectaron redes.");
        return;
    }

    bool ssidVisible = false;
    Serial.println("  Redes visibles:");
    for (int i = 0; i < n; i++) {
        Serial.printf("    %s (%d dBm)\n", WiFi.SSID(i).c_str(), WiFi.RSSI(i));
        if (WiFi.SSID(i) == WIFI_SSID) ssidVisible = true;
    }

    if (!ssidVisible) {
        Serial.println("  AVISO: el SSID configurado no aparece en el escaneo.");
        Serial.println("  Verificá el nombre exacto y que la red sea 2.4 GHz (ESP32 no soporta 5 GHz).");
    }
}

void conectarWifi() {
    WiFi.persistent(false);         // no escribe credenciales a flash (evita corrupción)
    WiFi.disconnect(true);
    delay(100);
    WiFi.mode(WIFI_STA);
    esp_wifi_set_ps(WIFI_PS_NONE);  // desactiva power saving (evita crashes con redes mesh)
    WiFi.setAutoReconnect(false);   // manejamos reconexión manualmente

    Serial.print("SSID configurado: \"");
    Serial.print(WIFI_SSID);
    Serial.println("\"");

    escanearRedes();

    Serial.print("Conectando a ");
    Serial.println(WIFI_SSID);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    int intentos = 0;
    while (WiFi.status() != WL_CONNECTED && intentos < 40) {
        delay(500);
        Serial.print(".");
        intentos++;
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.println();
        Serial.print("WiFi conectado | IP: ");
        Serial.println(WiFi.localIP());
    } else {
        int status = WiFi.status();
        Serial.println();
        Serial.print("ERROR: no se pudo conectar al WiFi (código ");
        Serial.print(status);
        Serial.print(": ");
        Serial.print(mensajeEstadoWifi(status));
        Serial.println(").");
        Serial.println("Si cambiaste la red, editá wifi_config.h y vuelve a cargar el sketch al ESP32.");
    }
}


// ── Supabase ──────────────────────────────────────────────────────────────────

bool enviarLectura(float temperatura, float humedad, const String& estadoHumedad) {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("WiFi caído, reconectando...");
        conectarWifi();
        if (WiFi.status() != WL_CONNECTED) return false;
    }

    HTTPClient http;
    String url = String(SUPABASE_URL) + "/rest/v1/lecturas";
    http.begin(url);
    http.addHeader("Content-Type",  "application/json");
    http.addHeader("apikey",        SUPABASE_API_KEY);
    http.addHeader("Authorization", "Bearer " + String(SUPABASE_API_KEY));
    http.addHeader("Prefer",        "return=minimal");

    String body = "{";
    body += "\"usuario_id\":\""     + String(USUARIO_ID)       + "\",";
    body += "\"temperatura\":"      + String(temperatura, 1)   + ",";
    body += "\"humedad\":"          + String(humedad, 1)        + ",";
    body += "\"estado_humedad\":\"" + estadoHumedad             + "\"";
    body += "}";

    Serial.print("POST -> ");
    Serial.println(body);

    int httpCode = http.POST(body);
    bool ok      = (httpCode == 200 || httpCode == 201);

    if (ok) {
        Serial.println("Supabase OK (" + String(httpCode) + ")");
    } else {
        Serial.print("Error HTTP: ");
        Serial.println(httpCode);
        Serial.println(http.getString());
    }

    http.end();
    return ok;
}


// ── Setup / Loop ──────────────────────────────────────────────────────────────

void setup() {
    Serial.begin(115200);                        // monitor serie (debug)
    Serial2.begin(9600, SERIAL_8N1, RX2_PIN, TX2_PIN);  // recibe del Arduino
    Serial2.setTimeout(2000);                    // evita bloqueos si llega basura

    conectarWifi();
    delay(500);  // estabilización post-conexión
    Serial2.flush();  // descarta basura acumulada en el buffer
    Serial.println("ESP32 listo, esperando datos del Arduino...");
}

#define MAX_LINE 120
static char rxBuf[MAX_LINE + 1];

void loop() {
    if (!Serial2.available()) return;
    int len = Serial2.readBytesUntil('\n', rxBuf, MAX_LINE);
    rxBuf[len] = '\0';
    if (len > 0 && rxBuf[len - 1] == '\r') rxBuf[--len] = '\0';
    
    // --- AGREGA ESTAS DOS LÍNEAS PARA DEPURAR ---
    if (len > 0) {
        Serial.print("Crudo: ");
        Serial.println(rxBuf);
    }
    // --------------------------------------------

    if (len == 0 || len > MAX_LINE || rxBuf[0] != '{') return;

    String linea(rxBuf);

    Serial.print("Recibido: ");
    Serial.println(rxBuf);

    float temperatura    = extraerFloat(linea, "temperatura");
    float humedad        = extraerFloat(linea, "humedad");
    String estadoHumedad = extraerString(linea, "estado_humedad");

    if (isnan(temperatura) || isnan(humedad) || estadoHumedad.length() == 0) {
        Serial.println("JSON inválido, ignorando.");
        return;
    }

    enviarLectura(temperatura, humedad, estadoHumedad);
}
