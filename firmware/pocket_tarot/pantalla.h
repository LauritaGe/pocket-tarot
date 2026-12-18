// Pocket Tarot — motor de dibujo
// Arma cada pantalla en un framebuffer propio de 1 bit (122 x 250, vertical)
// y después se manda entero al e-ink con drawBitmap().
// No depende de Arduino: se puede compilar y probar en la PC.
#pragma once
#include <stdint.h>
#include <string.h>

#ifndef PROGMEM
  #define PROGMEM
#endif
#ifndef pgm_read_byte
  #define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif

#include "datos.h"

namespace pt {

const int FW = 122, FH = 250;           // pantalla en vertical
const int ROWB = (FW + 7) / 8;          // 16 bytes por fila
uint8_t fb[ROWB * FH];                   // 1 = tinta negra
int ultimaY = 0;                         // para las pruebas: hasta dónde llegó el texto

// ─── Primitivas ─────────────────────────────────────────
#ifndef NEGRITA
#define NEGRITA 1   // 1 = trazos más gruesos (se ve más oscuro), 0 = finitos como antes
#endif
inline void clear() { memset(fb, 0, sizeof fb); }
inline void px(int x, int y, bool v = true) {
  if (x < 0 || y < 0 || x >= FW || y >= FH) return;
  uint8_t m = 0x80 >> (x & 7);
  uint8_t &b = fb[y * ROWB + (x >> 3)];
  if (v) b |= m; else b &= ~m;
}
inline bool get(int x, int y) { return fb[y * ROWB + (x >> 3)] & (0x80 >> (x & 7)); }
void hline(int x0, int x1, int y, bool v = true) { for (int x = x0; x <= x1; x++) px(x, y, v); }
void vline(int x, int y0, int y1) { for (int y = y0; y <= y1; y++) px(x, y); }
void fillRect(int x0, int y0, int x1, int y1, bool v = true) { for (int y = y0; y <= y1; y++) hline(x0, x1, y, v); }
void rect(int x0, int y0, int x1, int y1, int t = 1) {
  for (int k = 0; k < t; k++) {
    hline(x0 + k, x1 - k, y0 + k); hline(x0 + k, x1 - k, y1 - k);
    vline(x0 + k, y0 + k, y1 - k); vline(x1 - k, y0 + k, y1 - k);
  }
}
// Dibuja un bitmap guardado en flash (los arrays hex de datos.h)
void blit(const uint8_t *bmp, int w, int h, int x0, int y0) {
  int rb = (w + 7) / 8;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++)
      if (pgm_read_byte(bmp + y * rb + (x >> 3)) & (0x80 >> (x & 7))) {
        px(x0 + x, y0 + y);
        if (NEGRITA && x + 1 < w) px(x0 + x + 1, y0 + y);   // engrosa el dibujo
      }
}
// Gira 180° una zona (para las cartas invertidas)
void rotar180(int x0, int y0, int x1, int y1) {
  int w = x1 - x0 + 1, h = y1 - y0 + 1;
  long n = (long)w * h;
  for (long i = 0; i < n / 2; i++) {
    long j = n - 1 - i;
    int ax = x0 + i % w, ay = y0 + i / w, bx = x0 + j % w, by = y0 + j / w;
    bool a = get(ax, ay), b = get(bx, by);
    px(ax, ay, b); px(bx, by, a);
  }
}

// ─── Texto (UTF-8, para tildes y Ñ) ─────────────────────
// Las letras chicas (esc 1) van en negrita; las grandes (esc 2) ya tienen trazo de 2 px
inline int paso(int esc) { return esc == 1 ? 6 + NEGRITA : 6 * esc; }
uint16_t sigCP(const char *&p) {
  uint8_t c = *p++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0) { uint16_t r = ((c & 0x1F) << 6) | (*p & 0x3F); p++; return r; }
  if ((c & 0xF0) == 0xE0) { uint16_t r = ((c & 0x0F) << 12) | ((p[0] & 0x3F) << 6) | (p[1] & 0x3F); p += 2; return r; }
  return ' ';
}
int largo(const char *s) { int n = 0; while (*s) { sigCP(s); n++; } return n; }
int anchoTexto(const char *s, int esc) { int n = largo(s); return n ? n * paso(esc) - esc : 0; }
const Glifo *glifo(uint16_t cp) {
  for (int i = 0; i < FUENTE_N; i++) if (FUENTE[i].cp == cp) return &FUENTE[i];
  return glifo(' ');
}
void letra(uint16_t cp, int x0, int y0, int esc) {
  const Glifo *g = glifo(cp);
  for (int r = 0; r < 10; r++) {
    uint8_t fila = pgm_read_byte(&g->f[r]);
    bool neg = NEGRITA && esc == 1;
    if (neg) fila |= fila >> 1;
    for (int b = 0; b < 5 + neg; b++)
      if (fila & (0x80 >> b)) fillRect(x0 + b * esc, y0 + r * esc, x0 + b * esc + esc - 1, y0 + r * esc + esc - 1);
  }
}
void texto(const char *s, int x, int y, int esc = 1) {
  while (*s) { letra(sigCP(s), x, y, esc); x += paso(esc); }
}
void centrar(const char *s, int y, int esc = 1) { texto(s, (FW - anchoTexto(s, esc)) / 2, y, esc); }

// Corta un texto en renglones que entren en maxW. Devuelve cuántos renglones.
const int MAXL = 14, MAXC = 96;
char renglones[MAXL][MAXC];
int cortar(const char *t, int maxW, int esc) {
  int n = 0; char linea[MAXC] = ""; char palabra[MAXC];
  const char *p = t;
  while (*p && n < MAXL) {
    int k = 0;
    while (*p == ' ') p++;
    while (*p && *p != ' ' && k < MAXC - 1) palabra[k++] = *p++;
    palabra[k] = 0;
    if (!k) break;
    char prueba[MAXC * 2];
    if (linea[0]) { strcpy(prueba, linea); strcat(prueba, " "); strcat(prueba, palabra); }
    else strcpy(prueba, palabra);
    if (anchoTexto(prueba, esc) <= maxW || !linea[0]) { strncpy(linea, prueba, MAXC - 1); linea[MAXC - 1] = 0; }
    else { strcpy(renglones[n++], linea); strcpy(linea, palabra); }
  }
  if (linea[0] && n < MAXL) strcpy(renglones[n++], linea);
  return n;
}
// Texto centrado: grande (x2) si entra, si no chico. Devuelve la y siguiente.
int bloque(const char *t, int y, int pref = 2, int maxW = FW - 4) {
  int esc = pref, n = cortar(t, maxW, esc);
  if (esc == 2) for (int i = 0; i < n; i++) if (anchoTexto(renglones[i], 2) > maxW) { esc = 1; break; }
  if (esc == 1) n = cortar(t, maxW, 1);
  for (int i = 0; i < n; i++) { centrar(renglones[i], y, esc); y += esc == 2 ? 20 : 11; }
  ultimaY = y;
  return y;
}

// ─── Pantallas ──────────────────────────────────────────
const int CX0 = 2, CY0 = 2, CX1 = FW - 3, CY1 = 141;   // marco de la carta

void marco(int dx = 0) {
  rect(CX0 + dx, CY0, CX1 + dx, CY1, 2);
  rect(CX0 + 3 + dx, CY0 + 3, CX1 - 3 + dx, CY1 - 3, 1);
}
void dorso(int dx = 0) {
  fillRect(CX0 + dx, CY0, CX1 + dx, CY1, false);
  marco(dx);
  blit(DORSO, DORSO_W, DORSO_H, (FW - DORSO_W) / 2 + dx, 7);
}

void pantallaLogo() {
  clear(); dorso();
  int y = bloque("POCKET TAROT", 152, 2);
  hline(20, FW - 21, y + 4);
  bloque("22 ARCANOS MAYORES", y + 12, 1);
}

void pantallaInicio() {
  clear(); dorso();
  centrar("HOLA", 152, 2);
  hline(20, FW - 21, 176);
  centrar("LA CARTA", 186);
  centrar("TE ESPERA", 199);
  centrar("PRESIONÁ EL BOTÓN", 218);
  ultimaY = 229;
}

void pantallaBarajando(int dx, int paso) {
  clear();
  dorso(-dx / 2);
  dorso(dx);
  centrar("BARAJANDO", 160, 2);
  const char *pts[] = {".", "..", "..."};
  centrar(pts[paso % 3], 190, 2);
}

void pantallaCarta(int i, bool invertida) {
  const Carta &c = CARTAS[i];
  clear();
  marco();
  blit(ARTE[i], ART_W, ART_H, (FW - ART_W) / 2, 8);
  if (invertida) rotar180(CX0, CY0, CX1, CY1);
  centrar(c.num, 147);
  int y = bloque(c.nombre, 160, 2);
  hline(20, FW - 21, y + 4); y += 10;
  centrar(invertida ? "▼ INVERTIDA" : "▲ DERECHA", y); y += 14;
  bloque(invertida ? c.claveInv : c.claveDer, y, 2);
}

void pantallaRelato(int i, bool invertida) {
  const Carta &c = CARTAS[i];
  const Relato &r = RELATOS[i];
  clear();
  char titulo[64];
  strcpy(titulo, c.num); strcat(titulo, " · "); strcat(titulo, c.nombre);
  int y = bloque(titulo, 4, 1);
  hline(20, FW - 21, y + 1); y += 7;
  y = bloque(r.texto, y, 1);
  y += 5;
  centrar(invertida ? "▼ INVERTIDA" : "▲ DERECHA", y); y += 13;
  y = bloque(invertida ? r.consejoInv : r.consejoDer, y, 1);
  int fin = y;
  hline(40, FW - 41, 234);
  centrar("OTRA CARTA ·", 238);
  ultimaY = fin;
}

} // namespace pt
