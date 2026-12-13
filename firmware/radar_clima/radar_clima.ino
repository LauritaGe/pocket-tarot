// ─────────────────────────────────────────────────────────────
//  RADAR DEL CLIMA — adorno de tinta electrónica
//  Placa: Heltec Wireless Paper (ESP32-S3 + e-ink 2.13", 250 x 122)
//
//  Cada 10 minutos se conecta al Wi-Fi, baja el radar de lluvia
//  (RainViewer) y la temperatura (Open-Meteo), dibuja todo y
//  vuelve a dormir. Apretando el botón PRG se actualiza al toque.
//
//  Librerías (Tools → Manage Libraries):
//    · heltec-eink-modules  (Todd Herbert)
//    · PNGdec               (Larry Bank)
//    · ArduinoJson          (Benoit Blanchon)
// ─────────────────────────────────────────────────────────────

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <heltec-eink-modules.h>
#include "esp_sleep.h"
#include "driver/rtc_io.h"
#include "config.h"
#include "pantalla.h"
#include "decodificar.h"

// ▸ Dejá sin // SOLO la línea de tu versión de placa (está impresa atrás)
EInkDisplay_WirelessPaperV1_1 display;
// EInkDisplay_WirelessPaperV1_1_1 display;
// EInkDisplay_WirelessPaperV1_2 display;
// EInkDisplay_WirelessPaperV1 display;

#define BOTON  0     // botón PRG
#define GIRO   1     // horizontal; si queda dado vuelta, probá con 3
#define ZOOM   7     // 7 = unos 260 km de lado (es el máximo del radar)

WiFiClientSecure cliente;

// ─── Red ──────────────────────────────────────────────────
bool conectarWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_NOMBRE, WIFI_CLAVE);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) delay(200);
  return WiFi.status() == WL_CONNECTED;
}

// Baja una URL a memoria. Devuelve los bytes leídos (0 si falla).
size_t bajar(const String &url, uint8_t *buf, size_t max) {
  HTTPClient http;
  http.setTimeout(15000);
  if (!http.begin(cliente, url)) return 0;
  http.addHeader("User-Agent", "radar-clima-eink/1.0");
  int code = http.GET();
  size_t n = 0;
  if (code == 200) {
    WiFiClient *s = http.getStreamPtr();
    int total = http.getSize();            // -1 si viene por partes
    unsigned long t0 = millis();
    while (http.connected() && n < max && (total < 0 || (int)n < total) && millis() - t0 < 15000) {
      size_t disp = s->available();
      if (disp) n += s->readBytes(buf + n, min(disp, max - n));
      else delay(5);
    }
  }
  http.end();
  return n;
}

// ─── Temperatura (Open-Meteo, sin clave) ──────────────────
bool bajarClima(rc::Datos &d) {
  static uint8_t buf[2048];
  String url = String("https://api.open-meteo.com/v1/forecast?latitude=") + String(LATITUD, 4) +
               "&longitude=" + String(LONGITUD, 4) +
               "&current=temperature_2m,weather_code,is_day&timezone=auto";
  size_t n = bajar(url, buf, sizeof buf - 1);
  if (!n) return false;
  buf[n] = 0;
  JsonDocument doc;
  if (deserializeJson(doc, (const char *)buf)) return false;
  JsonObject cur = doc["current"];
  if (cur.isNull()) return false;
  d.temp = cur["temperature_2m"] | 0.0f;
  d.codigo = cur["weather_code"] | -1;
  d.esDeDia = (cur["is_day"] | 1) == 1;
  const char *t = cur["time"] | "";        // "2026-12-13T10:45"
  if (strlen(t) >= 16) { memcpy(d.hora, t + 11, 5); d.hora[5] = 0; }
  return true;
}

// ─── Radar (RainViewer) ───────────────────────────────────
bool bajarRadar() {
  static uint8_t json[8192];
  size_t n = bajar("https://api.rainviewer.com/public/weather-maps.json", json, sizeof json - 1);
  if (!n) return false;
  json[n] = 0;
  JsonDocument doc;
  if (deserializeJson(doc, (const char *)json)) return false;
  const char *host = doc["host"] | "";
  JsonArray pasado = doc["radar"]["past"];
  if (!host[0] || pasado.size() == 0) return false;
  const char *path = pasado[pasado.size() - 1]["path"] | "";

  // Imagen de 256 x 256 centrada en la ciudad · esquema de color 2 · suavizado
  String url = String(host) + path + "/256/" + ZOOM + "/" + String(LATITUD, 4) + "/" +
               String(LONGITUD, 4) + "/2/1_0.png";
  static uint8_t img[80000];
  size_t tam = bajar(url, img, sizeof img);
  if (!tam) return false;
  if (png.openRAM(img, tam, pngDibujar) != PNG_SUCCESS) return false;
  bool ok = png.decode(NULL, 0) == PNG_SUCCESS;
  png.close();
  return ok;
}

// ─── Ciclo ────────────────────────────────────────────────
void mostrar() {
  display.clearMemory();
  display.drawBitmap(0, 0, rc::fb, rc::FW, rc::FH, BLACK, WHITE);
  display.update();
}

void dormir(int minutos) {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  Platform::prepareToSleep();
  rtc_gpio_pullup_en((gpio_num_t)BOTON);
  esp_sleep_enable_ext0_wakeup((gpio_num_t)BOTON, 0);               // botón: actualizar ya
  esp_sleep_enable_timer_wakeup((uint64_t)minutos * 60ULL * 1000000ULL);
  esp_deep_sleep_start();
}

void setup() {
  pinMode(BOTON, INPUT_PULLUP);
  display.setRotation(GIRO);
  cliente.setInsecure();   // no valida certificados: alcanza para datos públicos del clima

  if (!conectarWiFi()) {
    // Sin Wi-Fi: la pantalla conserva la última imagen. Reintenta en 2 minutos.
    dormir(2);
  }

  rc::Datos d = {CIUDAD, false, 0, -1, true, "--:--"};
  d.hayTemp = bajarClima(d);
  rc::radarLimpiar();
  rc::hayRadar = bajarRadar();

  if (!d.hayTemp && !rc::hayRadar) dormir(2);   // nada nuevo: no toca la pantalla

  rc::pantalla(d);
  mostrar();
  dormir(MINUTOS);
}

void loop() {}
