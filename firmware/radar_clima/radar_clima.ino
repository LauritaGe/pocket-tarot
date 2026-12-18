// ─────────────────────────────────────────────────────────────
//  RADAR DEL CLIMA — adorno de tinta electrónica para la heladera
//  Placa: Heltec Vision Master E213 (ESP32-S3 + e-ink 2.13", 250 x 122)
//
//  · Radar de lluvia de la zona (RainViewer) y temperatura (Open-Meteo)
//  · Alertas oficiales del SMN para tu departamento: la pantalla pasa a
//    ALERTA en negro y te llega un aviso al celu (app ntfy)
//  · Botón 21: actualiza y anima el radar de la última hora
//  · Entre actualizaciones duerme, para que la batería dure semanas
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
#include <time.h>
#include <heltec-eink-modules.h>
#include "esp_sleep.h"
#include "driver/rtc_io.h"
#include "config.h"
#include "pantalla.h"
#include "decodificar.h"
#include "alertas.h"

// ▸ Placa: Heltec Vision Master E213 (V1.1 o anterior)
EInkDisplay_VisionMasterE213 display;
// Si la pantalla no cambia nunca, probá con una de estas en lugar de la de arriba:
// EInkDisplay_VisionMasterE213V1_1 display;    // Vision Master E213 V1.1.1 (pantalla E0213A367)
// EInkDisplay_WirelessPaperV1_1 display;       // Wireless Paper V1.1
// EInkDisplay_WirelessPaperV1_1_1 display;     // Wireless Paper V1.1.1

#define BOTON  21    // botón "21" de la Vision Master (en la Wireless Paper: 0)
#define GIRO   1     // horizontal; si queda dado vuelta, probá con 3
#define ZOOM   7     // 7 = unos 260 km de lado (es el máximo del radar)

WiFiClientSecure cliente;

// ─── Memoria que sobrevive al sueño profundo ──────────────
struct Activa { uint32_t id; int64_t vence; char tipo[20]; char nivel[12]; char hasta[6]; };
RTC_DATA_ATTR Activa activas[4];
RTC_DATA_ATTR uint8_t nActivas = 0;
RTC_DATA_ATTR uint32_t vistos[256];          // avisos del SMN ya revisados
RTC_DATA_ATTR uint16_t nVistos = 0, posVistos = 0;
RTC_DATA_ATTR bool primeraVez = true;

bool visto(uint32_t h) { for (int i = 0; i < nVistos; i++) if (vistos[i] == h) return true; return false; }
void marcarVisto(uint32_t h) {
  vistos[posVistos] = h; posVistos = (posVistos + 1) % 256;
  if (nVistos < 256) nVistos++;
}

// ─── Red ──────────────────────────────────────────────────
bool conectarWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_NOMBRE, WIFI_CLAVE);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) delay(200);
  return WiFi.status() == WL_CONNECTED;
}

bool sincronizarHora() {
  configTime(0, 0, "pool.ntp.org", "time.google.com");
  unsigned long t0 = millis();
  while (time(nullptr) < 1700000000 && millis() - t0 < 8000) delay(100);
  return time(nullptr) >= 1700000000;
}

// Baja una URL entera a memoria. Devuelve los bytes leídos (0 si falla).
size_t bajar(const String &url, uint8_t *buf, size_t max) {
  HTTPClient http;
  http.useHTTP10(true);                    // sin "chunked": el contenido llega tal cual
  http.setTimeout(15000);
  if (!http.begin(cliente, url)) return 0;
  http.addHeader("User-Agent", "radar-clima-eink/2.0");
  size_t n = 0;
  if (http.GET() == 200) {
    WiFiClient *s = http.getStreamPtr();
    unsigned long t0 = millis();
    while ((http.connected() || s->available()) && n < max && millis() - t0 < 20000) {
      size_t disp = s->available();
      if (disp) n += s->readBytes(buf + n, min(disp, max - n));
      else delay(5);
    }
  }
  http.end();
  return n;
}

// Lee una URL de a un carácter y se la pasa a un lector de XML
bool leerXML(const char *url, al::LectorXML &lector) {
  HTTPClient http;
  http.useHTTP10(true);
  http.setTimeout(15000);
  if (!http.begin(cliente, url)) return false;
  http.addHeader("User-Agent", "radar-clima-eink/2.0");
  bool ok = false;
  if (http.GET() == 200) {
    WiFiClient *s = http.getStreamPtr();
    uint8_t buf[512];
    unsigned long t0 = millis();
    while ((http.connected() || s->available()) && millis() - t0 < 30000) {
      size_t disp = s->available();
      if (!disp) { delay(5); continue; }
      size_t n = s->readBytes(buf, min(disp, sizeof buf));
      for (size_t i = 0; i < n; i++) lector.car((char)buf[i]);
    }
    ok = true;
  }
  http.end();
  return ok;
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
uint8_t cuadros[CUADROS][rc::CUADRO_BYTES];
uint32_t horaCuadro[CUADROS];
int nCuadros = 0;

// Baja los últimos `cuantos` cuadros del radar (el último es el más nuevo)
bool bajarRadar(int cuantos) {
  static uint8_t json[8192];
  size_t n = bajar("https://api.rainviewer.com/public/weather-maps.json", json, sizeof json - 1);
  if (!n) return false;
  json[n] = 0;
  JsonDocument doc;
  if (deserializeJson(doc, (const char *)json)) return false;
  const char *host = doc["host"] | "";
  JsonArray pasado = doc["radar"]["past"];
  int total = pasado.size();
  if (!host[0] || total == 0) return false;
  if (cuantos > total) cuantos = total;
  if (cuantos > CUADROS) cuantos = CUADROS;

  static uint8_t img[80000];
  nCuadros = 0;
  for (int k = total - cuantos; k < total; k++) {
    const char *path = pasado[k]["path"] | "";
    // Imagen de 256 x 256 centrada en la ciudad · esquema de color 2 · suavizado
    String url = String(host) + path + "/256/" + ZOOM + "/" + String(LATITUD, 4) + "/" +
                 String(LONGITUD, 4) + "/2/1_0.png";
    size_t tam = bajar(url, img, sizeof img);
    if (!tam) continue;
    rc::radarLimpiar();
    if (png.openRAM(img, tam, pngDibujar) != PNG_SUCCESS) continue;
    bool ok = png.decode(NULL, 0) == PNG_SUCCESS;
    png.close();
    if (!ok) continue;
    rc::empaquetar(cuadros[nCuadros]);
    horaCuadro[nCuadros] = pasado[k]["time"] | 0;
    nCuadros++;
  }
  return nCuadros > 0;
}

// ─── Alertas del SMN ──────────────────────────────────────
#define MAX_NUEVOS 30
static char pendientes[MAX_NUEVOS][200];
static int nPendientes = 0;

void alItemRSS(const char *titulo, const char *link, void *) {
  if (nPendientes >= MAX_NUEVOS) return;
  if (visto(al::hash(link))) return;
  strncpy(pendientes[nPendientes], link, 199); pendientes[nPendientes][199] = 0;
  nPendientes++;
}

void avisarCelu(const Activa &a, const char *titular) {
  if (!strlen(NTFY_TEMA)) return;
  HTTPClient http;
  if (!http.begin(cliente, String("https://ntfy.sh/") + NTFY_TEMA)) return;
  http.addHeader("Title", String("Alerta ") + a.nivel + ": " + a.tipo + " en " + CIUDAD);
  http.addHeader("Priority", strcmp(a.nivel, "AMARILLO") ? "urgent" : "high");
  http.addHeader("Tags", "warning,cloud_with_lightning_and_rain");
  http.addHeader("Click", "https://www.smn.gob.ar/alertas");
  String cuerpo = String(titular);
  if (a.hasta[0]) cuerpo += String(". Hasta las ") + a.hasta;
  cuerpo += ". Fuente: SMN.";
  http.POST(cuerpo);
  http.end();
}

// Revisa avisos nuevos. Devuelve true si apareció una alerta nueva para la ciudad.
bool revisarAlertas(time_t ahora) {
  // 1) quitar las vencidas
  int j = 0;
  for (int i = 0; i < nActivas; i++) if (activas[i].vence > ahora) activas[j++] = activas[i];
  nActivas = j;

  // 2) leer el feed y anotar los avisos que todavía no revisamos
  static al::LectorRSS rss;
  rss = al::LectorRSS();
  rss.alItem = alItemRSS;
  nPendientes = 0;
  if (!leerXML("https://ssl.smn.gob.ar/CAP/AR.php", rss)) return false;

  // 3) revisar cada aviso nuevo
  bool nueva = false;
  for (int p = 0; p < nPendientes; p++) {
    static al::LectorCAP cap;
    cap = al::LectorCAP();
    cap.lat = LATITUD; cap.lon = LONGITUD;
    cap.provincia = PROVINCIA; cap.depto = DEPARTAMENTO;
    if (!leerXML(pendientes[p], cap)) continue;      // si falla, se reintenta la próxima vez
    marcarVisto(al::hash(pendientes[p]));
    if (!strcmp(cap.tipoMsg, "Cancel")) continue;
    if (!cap.afectaCiudad()) continue;

    int64_t vence = cap.vence[0] ? al::isoAUnix(cap.vence) : (int64_t)ahora + 3 * 3600;
    if (vence <= ahora) continue;

    Activa a = {};
    a.id = al::hash(pendientes[p]);
    a.vence = vence;
    cap.tipo(a.tipo, sizeof a.tipo);
    strncpy(a.nivel, cap.nivel(), sizeof a.nivel - 1);
    if (strlen(cap.vence) >= 16) { memcpy(a.hasta, cap.vence + 11, 5); a.hasta[5] = 0; }

    // ¿ya teníamos una igual? (el SMN actualiza los avisos): se renueva sin volver a avisar
    bool repetida = false;
    for (int i = 0; i < nActivas; i++)
      if (!strcmp(activas[i].tipo, a.tipo) && !strcmp(activas[i].nivel, a.nivel)) {
        activas[i] = a; repetida = true; break;
      }
    if (repetida) continue;
    if (nActivas < 4) activas[nActivas++] = a;
    else activas[3] = a;
    avisarCelu(a, cap.titular[0] ? cap.titular : cap.evento);
    nueva = true;
  }
  return nueva;
}

// La alerta más importante vigente (rojo > naranja > amarillo; la que vence más tarde)
int peso(const char *n) { return !strcmp(n, "ROJO") ? 3 : !strcmp(n, "NARANJA") ? 2 : 1; }
int peorAlerta() {
  int mejor = -1;
  for (int i = 0; i < nActivas; i++)
    if (mejor < 0 || peso(activas[i].nivel) > peso(activas[mejor].nivel) ||
        (peso(activas[i].nivel) == peso(activas[mejor].nivel) && activas[i].vence > activas[mejor].vence))
      mejor = i;
  return mejor;
}

// ─── Pantalla ─────────────────────────────────────────────
void mostrar() {
  display.clearMemory();
  display.drawBitmap(0, 0, rc::fb, rc::FW, rc::FH, BLACK, WHITE);
  display.update();
}

// Muestra la última hora del radar, cuadro por cuadro, con refresco rápido
void animar(rc::Datos &d) {
  display.fastmodeOn();
  for (int k = 0; k < nCuadros; k++) {
    rc::desempaquetar(cuadros[k]);
    int min = (int)(horaCuadro[nCuadros - 1] - horaCuadro[k]) / 60;
    if (min == 0) strcpy(d.etiqueta, "AHORA");
    else snprintf(d.etiqueta, sizeof d.etiqueta, "-%d MIN", min);
    rc::pantalla(d);
    mostrar();
  }
  display.fastmodeOff();
  d.etiqueta[0] = 0;
}

// ─── Dormir ───────────────────────────────────────────────
// Deja la placa lista para dormir gastando lo mínimo:
// pone a dormir la radio LoRa (que no usamos) y corta la energía de la pantalla.
// (Adaptado de Platform::prepareToSleep de heltec-eink-modules, que en la
//  Vision Master no existe.)
void prepararSueno() {
  digitalWrite(PIN_LORA_NSS, HIGH);
  digitalWrite(PIN_LORA_SCK, LOW);
  digitalWrite(PIN_LORA_MOSI, LOW);
  pinMode(PIN_LORA_NSS, OUTPUT);
  pinMode(PIN_LORA_SCK, OUTPUT);
  pinMode(PIN_LORA_MOSI, OUTPUT);
  digitalWrite(PIN_LORA_NSS, LOW);
  shiftOut(PIN_LORA_MOSI, PIN_LORA_SCK, MSBFIRST, 0x84);   // SX1262: dormir
  shiftOut(PIN_LORA_MOSI, PIN_LORA_SCK, MSBFIRST, 0x04);
  digitalWrite(PIN_LORA_NSS, HIGH);

  Platform::VExtOff();                                      // apaga la pantalla

  pinMode(PIN_LORA_NRST, ANALOG);
  pinMode(PIN_LORA_BUSY, ANALOG);
  pinMode(PIN_LORA_SCK, ANALOG);
  pinMode(PIN_LORA_MISO, ANALOG);
  pinMode(PIN_LORA_MOSI, ANALOG);
  pinMode(PIN_LORA_NSS, OUTPUT);
  digitalWrite(PIN_LORA_NSS, HIGH);
  gpio_hold_en((gpio_num_t)PIN_LORA_NSS);
}

void dormir(int minutos) {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  prepararSueno();
  rtc_gpio_pullup_en((gpio_num_t)BOTON);
  esp_sleep_enable_ext0_wakeup((gpio_num_t)BOTON, 0);               // botón: actualizar ya
  esp_sleep_enable_timer_wakeup((uint64_t)minutos * 60ULL * 1000000ULL);
  esp_deep_sleep_start();
}

void setup() {
  pinMode(BOTON, INPUT_PULLUP);
  display.setRotation(GIRO);
  cliente.setInsecure();   // no valida certificados: alcanza para datos públicos del clima
  bool porBoton = esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0;

  if (!conectarWiFi()) dormir(2);   // sin Wi-Fi: queda la última imagen y reintenta
  bool hayHora = sincronizarHora();
  time_t ahora = time(nullptr);

  rc::Datos d = {};
  d.ciudad = CIUDAD; d.codigo = -1; d.esDeDia = true; strcpy(d.hora, "--:--");
  d.hayTemp = bajarClima(d);
  if (!d.hayTemp && hayHora) {                       // hora local (UTC-3) si no vino del clima
    time_t local = ahora - 3 * 3600; struct tm t; gmtime_r(&local, &t);
    snprintf(d.hora, sizeof d.hora, "%02d:%02d", t.tm_hour, t.tm_min);
  }

  bool nueva = hayHora ? revisarAlertas(ahora) : false;
  int a = peorAlerta();
  if (a >= 0) {
    d.alerta = true;
    strcpy(d.alTipo, activas[a].tipo); strcpy(d.alNivel, activas[a].nivel); strcpy(d.alHasta, activas[a].hasta);
  }

  bool conAnimacion = porBoton || nueva;
  rc::hayRadar = bajarRadar(conAnimacion ? CUADROS : 1);

  if (!d.hayTemp && !rc::hayRadar && !d.alerta && !primeraVez) dormir(2);  // nada nuevo

  if (conAnimacion && nCuadros > 1) animar(d);
  if (rc::hayRadar) rc::desempaquetar(cuadros[nCuadros - 1]);
  else rc::radarLimpiar();
  rc::pantalla(d);
  mostrar();                                          // refresco completo: imagen limpia

  primeraVez = false;
  dormir(d.alerta ? MINUTOS_ALERTA : MINUTOS);
}

void loop() {}
