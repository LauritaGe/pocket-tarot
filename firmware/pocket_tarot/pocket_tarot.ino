// ─────────────────────────────────────────────────────────────
//  POCKET TAROT — los 22 Arcanos Mayores en tinta electrónica
//  Placa: Heltec Vision Master E213 (ESP32-S3 + e-ink 2.13", 122 x 250)
//
//  Toque corto en el botón: carta → relato → otra carta
//  Mantener apretado:       vuelve al inicio
//
//  Entre toque y toque la placa duerme (sueño profundo) y casi
//  no gasta batería. El e-ink sigue mostrando la carta igual.
// ─────────────────────────────────────────────────────────────

#include <heltec-eink-modules.h>
#include "esp_sleep.h"
#include "driver/rtc_io.h"
#include "pantalla.h"

// ▸ Placa: Heltec Vision Master E213 (V1.1 o anterior)
EInkDisplay_VisionMasterE213 display;
// Si la pantalla no cambia nunca, probá con una de estas en lugar de la de arriba:
// EInkDisplay_VisionMasterE213V1_1 display;    // Vision Master E213 V1.1.1 (pantalla E0213A367)
// EInkDisplay_WirelessPaperV1_1 display;       // Wireless Paper V1.1
// EInkDisplay_WirelessPaperV1_1_1 display;     // Wireless Paper V1.1.1

#define BOTON        21     // botón "21" de la Vision Master (en la Wireless Paper: 0)
#define MANTENER_MS  700    // mantener ~1 s: vuelve a HOLA
#define REINICIO_MS  3000   // mantener ~3 s: vuelve a POCKET TAROT (inicio total)
#define GIRO         0      // si la pantalla queda dada vuelta, probá con 2

// Lo que tiene que recordar mientras duerme
RTC_DATA_ATTR uint8_t estado = 0;      // 0 inicio · 1 carta · 2 relato
RTC_DATA_ATTR uint8_t carta = 0;
RTC_DATA_ATTR bool invertida = false;

// Manda el framebuffer completo a la pantalla
#define LIMPIAR_CADA 8      // cada cuántos cambios suaves hace un refresco completo (con parpadeo)
                            // para borrar los restos. Más alto = parpadea menos; 0 = siempre completo

RTC_DATA_ATTR uint8_t anterior[sizeof pt::fb];   // lo que quedó en pantalla al dormir
RTC_DATA_ATTR bool    hayAnterior = false;
RTC_DATA_ATTR uint8_t cambios = 0;
bool listoRapido = false;                        // ¿la pantalla ya sabe qué tiene dibujado?

void enviar(const uint8_t *img) {
  display.clearMemory();
  display.drawBitmap(0, 0, img, pt::FW, pt::FH, BLACK, WHITE);
  display.update();
}

// Refresco completo: imagen bien limpia, pero parpadea
void mostrar() {
  if (listoRapido) { display.fastmodeOff(); listoRapido = false; }
  enviar(pt::fb);
  memcpy(anterior, pt::fb, sizeof anterior); hayAnterior = true;
  cambios = 0;
}

// Refresco suave: cambia sin parpadear (cada LIMPIAR_CADA cambios hace uno completo)
void suave() {
  if (!hayAnterior || LIMPIAR_CADA == 0 || cambios >= LIMPIAR_CADA) { mostrar(); return; }
  if (!listoRapido) {
    // Al despertar la pantalla no recuerda qué tenía: le volvemos a pasar
    // la imagen que ya se ve (no cambia nada a la vista) para que el
    // refresco rápido sepa desde dónde parte.
    display.fastmodeOn();
    enviar(anterior);
    listoRapido = true;
  }
  enviar(pt::fb);
  memcpy(anterior, pt::fb, sizeof anterior);
  cambios++;
}

// Animación de barajado con refresco rápido
void barajar() {
  const int8_t pasos[] = {-22, 16, -10, 5};
  pt::pantallaBarajando(0, 0);
  suave();
  if (!listoRapido) { display.fastmodeOn(); listoRapido = true; }
  for (int k = 0; k < 4; k++) {
    pt::pantallaBarajando(pasos[k], k);
    enviar(pt::fb);                 // cuadros de la animación: siempre rápidos
    memcpy(anterior, pt::fb, sizeof anterior);
  }
}

void sacarCarta() {
  barajar();
  carta = esp_random() % 22;
  invertida = esp_random() & 1;
  pt::pantallaCarta(carta, invertida);
  suave();
  estado = 1;
}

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

void dormir() {
  while (digitalRead(BOTON) == LOW) delay(10);   // esperar a que sueltes el botón
  delay(60);
  prepararSueno();                     // apaga la pantalla y la radio
  rtc_gpio_pullup_en((gpio_num_t)BOTON);
  esp_sleep_enable_ext0_wakeup((gpio_num_t)BOTON, 0);  // despierta al apretar
  esp_deep_sleep_start();
}

void setup() {
  pinMode(BOTON, INPUT_PULLUP);
  display.setRotation(GIRO);

  // Primer encendido (o al conectar la batería): saluda
  if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_EXT0) {
    pt::pantallaLogo();   mostrar();
    delay(1500);
    pt::pantallaInicio(); mostrar();
    estado = 0;
    dormir();
  }

  // Despertó por el botón: ¿toque corto o mantenido?
  unsigned long t0 = millis();
  while (digitalRead(BOTON) == LOW && millis() - t0 < MANTENER_MS) delay(10);
  bool mantenido = digitalRead(BOTON) == LOW;

  if (mantenido) {
    pt::pantallaInicio(); mostrar();
    estado = 0;
    // ¿Lo seguís manteniendo? A los 3 s: inicio total con el logo
    while (digitalRead(BOTON) == LOW && millis() - t0 < REINICIO_MS) delay(10);
    if (digitalRead(BOTON) == LOW) {
      pt::pantallaLogo();   mostrar();
      delay(1500);
      pt::pantallaInicio(); mostrar();
    }
  } else if (estado == 1) {
    pt::pantallaRelato(carta, invertida); suave();
    estado = 2;
  } else {
    sacarCarta();
  }
  dormir();
}

void loop() {}   // nunca llega acá: siempre vuelve a dormir
