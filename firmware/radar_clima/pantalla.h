// Radar del clima — motor de dibujo (pantalla horizontal de 250 x 122)
// No depende de Arduino: se puede compilar y probar en la PC.
#pragma once
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#ifndef PROGMEM
  #define PROGMEM
#endif
#ifndef pgm_read_byte
  #define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif
#include "fuente.h"

namespace rc {

const int FW = 250, FH = 122;
const int ROWB = (FW + 7) / 8;            // 32 bytes por fila
uint8_t fb[ROWB * FH];                     // 1 = tinta negra

// ─── Primitivas ─────────────────────────────────────────
inline void clear() { memset(fb, 0, sizeof fb); }
inline void px(int x, int y, bool v = true) {
  if (x < 0 || y < 0 || x >= FW || y >= FH) return;
  uint8_t m = 0x80 >> (x & 7);
  uint8_t &b = fb[y * ROWB + (x >> 3)];
  if (v) b |= m; else b &= ~m;
}
void hline(int x0, int x1, int y) { for (int x = x0; x <= x1; x++) px(x, y); }
void vline(int x, int y0, int y1) { for (int y = y0; y <= y1; y++) px(x, y); }
void fillRect(int x0, int y0, int x1, int y1, bool v = true) { for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) px(x, y, v); }
void rect(int x0, int y0, int x1, int y1) { hline(x0, x1, y0); hline(x0, x1, y1); vline(x0, y0, y1); vline(x1, y0, y1); }
void circuloPunteado(int cx, int cy, int r, int paso) {
  int n = (int)(2 * 3.14159f * r / paso);
  for (int i = 0; i < n; i++) {
    float a = 2 * 3.14159f * i / n;
    px(cx + (int)lroundf(r * cosf(a)), cy + (int)lroundf(r * sinf(a)));
  }
}

// ─── Texto UTF-8 con la fuente hex ──────────────────────
const int ADV = 6;
uint16_t sigCP(const char *&p) {
  uint8_t c = *p++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0) { uint16_t r = ((c & 0x1F) << 6) | (*p & 0x3F); p++; return r; }
  if ((c & 0xF0) == 0xE0) { uint16_t r = ((c & 0x0F) << 12) | ((p[0] & 0x3F) << 6) | (p[1] & 0x3F); p += 2; return r; }
  return ' ';
}
int largo(const char *s) { int n = 0; while (*s) { sigCP(s); n++; } return n; }
int anchoTexto(const char *s, int esc) { int n = largo(s); return n ? n * ADV * esc - esc : 0; }
const Glifo *glifo(uint16_t cp) {
  for (int i = 0; i < FUENTE_N; i++) if (FUENTE[i].cp == cp) return &FUENTE[i];
  return glifo(' ');
}
void letra(uint16_t cp, int x0, int y0, int esc, bool v = true) {
  const Glifo *g = glifo(cp);
  for (int r = 0; r < 10; r++) {
    uint8_t fila = pgm_read_byte(&g->f[r]);
    for (int b = 0; b < 5; b++)
      if (fila & (0x80 >> b)) fillRect(x0 + b * esc, y0 + r * esc, x0 + b * esc + esc - 1, y0 + r * esc + esc - 1, v);
  }
}
void texto(const char *s, int x, int y, int esc = 1, bool v = true) {
  while (*s) { letra(sigCP(s), x, y, esc, v); x += ADV * esc; }
}
// Centra un texto dentro de [x0, x1]
void centrarEn(const char *s, int x0, int x1, int y, int esc = 1, bool v = true) {
  texto(s, x0 + (x1 - x0 + 1 - anchoTexto(s, esc)) / 2, y, esc, v);
}
// Escribe en varios renglones centrados dentro de [x0, x1]. Devuelve la y siguiente.
int parrafo(const char *t, int x0, int x1, int y, bool v = true) {
  char linea[64] = "", palabra[64];
  const char *p = t;
  int maxW = x1 - x0 + 1;
  while (*p) {
    int k = 0;
    while (*p == ' ') p++;
    while (*p && *p != ' ' && k < 63) palabra[k++] = *p++;
    palabra[k] = 0;
    if (!k) break;
    char prueba[130];
    snprintf(prueba, sizeof prueba, linea[0] ? "%s %s" : "%s%s", linea, palabra);
    if (anchoTexto(prueba, 1) <= maxW || !linea[0]) { strncpy(linea, prueba, 63); linea[63] = 0; }
    else { centrarEn(linea, x0, x1, y, 1, v); y += 11; strcpy(linea, palabra); }
  }
  if (linea[0]) { centrarEn(linea, x0, x1, y, 1, v); y += 11; }
  return y;
}

// ─── Radar ──────────────────────────────────────────────
// Cada píxel del mapa guarda un nivel de lluvia: 0 nada, 1 débil, 2 moderada, 3 fuerte
const int RS = 120;                       // tamaño del mapa en pantalla (120 x 120)
uint8_t nivel[RS][RS];
bool hayRadar = false;

void radarLimpiar() { memset(nivel, 0, sizeof nivel); hayRadar = false; }

// Guarda / recupera un cuadro del radar en 3600 bytes (2 bits por píxel)
const int CUADRO_BYTES = RS * RS / 4;
void empaquetar(uint8_t *dst) {
  memset(dst, 0, CUADRO_BYTES);
  for (int i = 0; i < RS * RS; i++) dst[i >> 2] |= (nivel[i / RS][i % RS] & 3) << ((i & 3) * 2);
}
void desempaquetar(const uint8_t *src) {
  for (int i = 0; i < RS * RS; i++) nivel[i / RS][i % RS] = (src[i >> 2] >> ((i & 3) * 2)) & 3;
}

// Clasifica un color del radar (esquema "Universal Blue" de RainViewer)
inline uint8_t clasificar(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
  if (a < 40) return 0;                           // transparente: no llueve
  if (r > 150) return 3;                          // amarillos, naranjas, rojos: fuerte
  int lum = (r * 3 + g * 6 + b) / 10;
  if (lum > 150) return 1;                        // celestes claros: débil
  if (lum > 80) return 2;                         // azules: moderada
  return 3;                                       // azul oscuro: fuerte
}
// Suma un píxel de la imagen original (tam x tam) al mapa reducido, quedándose con el máximo
inline void radarPixel(int x, int y, int tam, uint8_t lvl) {
  if (!lvl) return;
  int X = x * RS / tam, Y = y * RS / tam;
  if (lvl > nivel[Y][X]) nivel[Y][X] = lvl;
}

// Tramas de 1 bit para cada intensidad
inline bool trama(uint8_t lvl, int x, int y) {
  switch (lvl) {
    case 1: return (x % 3 == 0) && (y % 3 == 0);          // puntitos sueltos
    case 2: return ((x + y) % 2 == 0);                    // damero 50%
    case 3: return true;                                  // negro
  }
  return false;
}

// ¿Dónde está la lluvia respecto de la ciudad (centro del mapa)?
// 0 = no hay lluvia en el radar · 1 = en la zona · 2 = cerca (< ~25 km) · 3 = encima
int lluviaCerca() {
  int c = RS / 2, mejor = 0;
  for (int y = 0; y < RS; y++)
    for (int x = 0; x < RS; x++) {
      if (!nivel[y][x]) continue;
      int d2 = (x - c) * (x - c) + (y - c) * (y - c);
      int v = d2 <= 9 ? 3 : d2 <= 144 ? 2 : 1;
      if (v > mejor) mejor = v;
    }
  return mejor;
}

// ─── Clima (códigos WMO de Open-Meteo) ──────────────────
const char *descripcion(int codigo, bool esDeDia) {
  switch (codigo) {
    case 0:  return esDeDia ? "DESPEJADO" : "NOCHE DESPEJADA";
    case 1: case 2: return "ALGO NUBLADO";
    case 3:  return "NUBLADO";
    case 45: case 48: return "NIEBLA";
    case 51: case 53: case 55: case 56: case 57: return "LLOVIZNA";
    case 61: return "LLUVIA DÉBIL";
    case 63: case 66: return "LLUVIA";
    case 65: case 67: return "LLUVIA FUERTE";
    case 71: case 73: case 75: case 77: return "NIEVE";
    case 80: case 81: case 82: return "CHAPARRONES";
    case 85: case 86: return "NEVADAS";
    case 95: return "TORMENTA";
    case 96: case 99: return "TORMENTA Y GRANIZO";
  }
  return "";
}

// ─── Pantalla completa ──────────────────────────────────
struct Datos {
  const char *ciudad;
  bool hayTemp;
  float temp;
  int codigo;
  bool esDeDia;
  char hora[6];          // "10:40"
  // alerta del SMN vigente para la ciudad
  bool alerta;
  char alTipo[20];       // "GRANIZO"
  char alNivel[12];      // "NARANJA"
  char alHasta[6];       // "18:00"
  // etiqueta del cuadro durante la animación ("-40 MIN", "AHORA"); vacía = ninguna
  char etiqueta[12];
};

void pantalla(const Datos &d) {
  clear();
  // Mapa del radar (izquierda)
  const int MX = 1, MY = 1;
  rect(0, 0, RS + 1, RS + 1);
  for (int y = 0; y < RS; y++)
    for (int x = 0; x < RS; x++)
      if (trama(nivel[y][x], x, y)) px(MX + x, MY + y);
  int c = RS / 2;
  circuloPunteado(MX + c, MY + c, 23, 3);           // ~50 km
  circuloPunteado(MX + c, MY + c, 46, 3);           // ~100 km
  // la ciudad: cruz con un hueco blanco alrededor para que se vea sobre la lluvia
  fillRect(MX + c - 4, MY + c - 4, MX + c + 4, MY + c + 4, false);
  hline(MX + c - 3, MX + c + 3, MY + c); vline(MX + c, MY + c - 3, MY + c + 3);
  fillRect(MX + c - 4, MY + 2, MX + c + 4, MY + 12, false);
  letra('N', MX + c - 2, MY + 0, 1);
  if (!hayRadar) {
    fillRect(MX + 18, MY + 72, MX + RS - 19, MY + 86, false);
    centrarEn("SIN RADAR", MX, MX + RS - 1, MY + 74);
  }

  if (d.etiqueta[0]) {                              // cuadro de la animación
    int w = anchoTexto(d.etiqueta, 1) + 6;
    fillRect(MX + 2, MY + RS - 15, MX + 2 + w, MY + RS - 3, false);
    rect(MX + 2, MY + RS - 15, MX + 2 + w, MY + RS - 3);
    texto(d.etiqueta, MX + 5, MY + RS - 14);
  }

  // Datos (derecha)
  const int X0 = RS + 4, X1 = FW - 2;
  char temp[12];
  if (d.hayTemp) snprintf(temp, sizeof temp, "%d°", (int)lroundf(d.temp)); else strcpy(temp, "--");

  if (d.alerta) {
    // ── Panel de ALERTA: letras blancas sobre negro ──
    fillRect(X0 - 1, 0, FW - 1, FH - 1, true);
    centrarEn("¡ALERTA!", X0, X1, 2, 2, false);
    int y = 26;
    if (anchoTexto(d.alTipo, 2) <= X1 - X0) { centrarEn(d.alTipo, X0, X1, y, 2, false); y += 22; }
    else y = parrafo(d.alTipo, X0, X1, y + 4, false) + 4;
    char lin[32];
    snprintf(lin, sizeof lin, "NIVEL %s", d.alNivel); centrarEn(lin, X0, X1, y, 1, false); y += 12;
    if (d.alHasta[0]) { snprintf(lin, sizeof lin, "HASTA LAS %s", d.alHasta); centrarEn(lin, X0, X1, y, 1, false); }
    for (int x = X0 + 14; x <= X1 - 14; x++) px(x, 84, false);
    snprintf(lin, sizeof lin, "AHORA %s", temp); centrarEn(lin, X0, X1, 90, 1, false);
    char act[24]; snprintf(act, sizeof act, "ACT. %s · SMN", d.hora);
    centrarEn(act, X0, X1, 109, 1, false);
    return;
  }

  // nombre de la ciudad, recortado si no entra
  char ciudad[48]; const char *q = d.ciudad; int k = 0, n = 0, maxL = (X1 - X0 + 2) / ADV;
  while (*q && n < maxL && k < 44) { const char *ini = q; sigCP(q); while (ini < q) ciudad[k++] = *ini++; n++; }
  ciudad[k] = 0;
  centrarEn(ciudad, X0, X1, 2);
  centrarEn(temp, X0, X1, 2, 4);                    // grande (x4)
  int y = parrafo(d.hayTemp ? descripcion(d.codigo, d.esDeDia) : "SIN DATOS", X0, X1, 54);
  hline(X0 + 14, X1 - 14, y + 2);
  const char *estado[] = {"SIN LLUVIA EN EL RADAR", "LLUVIA EN LA ZONA", "LLUVIA CERCA", "LLUEVE ACÁ"};
  parrafo(hayRadar ? estado[lluviaCerca()] : "RADAR NO DISPONIBLE", X0, X1, y + 7);
  char act[24];
  snprintf(act, sizeof act, "ACT. %s", d.hora);
  centrarEn(act, X0, X1, 109);
}

} // namespace rc
