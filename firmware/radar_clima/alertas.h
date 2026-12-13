// Lector de alertas del SMN (feed CAP oficial, licencia CC BY 4.0)
//
//  1. El feed RSS (https://ssl.smn.gob.ar/CAP/AR.php) lista los avisos.
//  2. Cada aviso tiene un XML (formato CAP) con el tipo, el nivel, el
//     vencimiento y la zona: una lista de departamentos o un polígono.
//  3. Acá se decide si la zona incluye tu ciudad.
//
// Todo funciona leyendo de a un carácter, sin guardar el archivo entero,
// porque el feed pesa unos 160 KB. No depende de Arduino: se prueba en la PC.
#pragma once
#include <stdint.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>

namespace al {

// ─── Utilidades ─────────────────────────────────────────
inline uint32_t hash(const char *s) {               // FNV-1a
  uint32_t h = 2166136261u;
  while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; }
  return h;
}
inline void mayus(char *s) { for (; *s; s++) *s = toupper((unsigned char)*s); }

// "2026-12-13T08:40:00-03:00" → segundos Unix (UTC). 0 si no se entiende.
inline int64_t diasCivil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int64_t)doe - 719468;
}
inline int64_t isoAUnix(const char *t) {
  int Y, M, D, h, m, s = 0; char sg = '+'; int oh = 0, om = 0;
  if (strlen(t) < 16) return 0;
  Y = atoi(t); M = atoi(t + 5); D = atoi(t + 8); h = atoi(t + 11); m = atoi(t + 14);
  if (strlen(t) >= 19) s = atoi(t + 17);
  const char *z = t + 19;
  if (*z == '+' || *z == '-') { sg = *z; oh = atoi(z + 1); om = atoi(z + 4); }
  int64_t e = diasCivil(Y, M, D) * 86400 + h * 3600 + m * 60 + s;
  int64_t off = oh * 3600 + om * 60;
  return sg == '-' ? e + off : e - off;
}

// ─── Lector de XML de a un carácter ─────────────────────
// Solo lo justo: etiquetas que abren y cierran, texto, CDATA. Ignora el
// prefijo de espacio de nombres ("cap:event" → "event").
struct LectorXML {
  enum { TEXTO, ETIQUETA, CDATA } estado = TEXTO;
  char tag[48]; int nt = 0;
  char actual[24] = "";        // etiqueta abierta más reciente
  int fin = 0;                 // para detectar "]]>"
  // Lo que cada lector hace con los eventos:
  virtual void abre(const char *nombre) {}
  virtual void cierra(const char *nombre) {}
  virtual void texto(const char *nombre, char c) {}
  virtual ~LectorXML() {}

  static const char *sinPrefijo(const char *n) { const char *p = strchr(n, ':'); return p ? p + 1 : n; }

  void car(char c) {
    switch (estado) {
      case TEXTO:
        if (c == '<') { estado = ETIQUETA; nt = 0; }
        else texto(actual, c);
        break;
      case ETIQUETA:
        if (nt == 8 && strncmp(tag, "![CDATA[", 8) == 0) { estado = CDATA; fin = 0; nt = 0; texto(actual, c); break; }
        if (c == '>') {
          tag[nt] = 0;
          if (tag[0] == '/') { char n[24]; nombreDe(tag + 1, n); cierra(n); actual[0] = 0; }
          else if (tag[0] != '?' && tag[0] != '!') {
            char n[24]; nombreDe(tag, n);
            strcpy(actual, n); abre(n);
            if (nt && tag[nt - 1] == '/') { cierra(n); actual[0] = 0; }
          }
          estado = TEXTO;
        } else if (nt < (int)sizeof tag - 1) tag[nt++] = c;
        break;
      case CDATA:
        if (c == ']') { fin++; if (fin > 2) { texto(actual, ']'); fin = 2; } }
        else if (c == '>' && fin == 2) { estado = TEXTO; fin = 0; }
        else { while (fin) { texto(actual, ']'); fin--; } texto(actual, c); }
        break;
    }
  }
  void cadena(const char *s) { while (*s) car(*s++); }
  static void nombreDe(const char *t, char *n) {
    int k = 0;
    while (*t && *t != ' ' && *t != '/' && *t != '\t' && *t != '\n' && k < 23) n[k++] = *t++;
    n[k] = 0;
    const char *sp = sinPrefijo(n);
    if (sp != n) memmove(n, sp, strlen(sp) + 1);
  }
};

// ─── 1. Feed RSS: devuelve cada aviso (título + link) ────
struct LectorRSS : LectorXML {
  char titulo[160], link[200];
  int nTit = 0, nLink = 0;
  bool enItem = false;
  void (*alItem)(const char *titulo, const char *link, void *ctx) = nullptr;
  void *ctx = nullptr;
  void abre(const char *n) override {
    if (!strcmp(n, "item")) { enItem = true; nTit = nLink = 0; titulo[0] = link[0] = 0; }
  }
  void texto(const char *n, char c) override {
    if (!enItem) return;
    if (!strcmp(n, "title") && nTit < (int)sizeof titulo - 1) { titulo[nTit++] = c; titulo[nTit] = 0; }
    if (!strcmp(n, "link") && nLink < (int)sizeof link - 1 && !isspace((unsigned char)c)) { link[nLink++] = c; link[nLink] = 0; }
  }
  void cierra(const char *n) override {
    if (!strcmp(n, "item")) { enItem = false; if (link[0] && alItem) alItem(titulo, link, ctx); }
  }
};

// ─── 2. Aviso CAP: tipo, nivel, vencimiento y zona ──────
struct LectorCAP : LectorXML {
  // ciudad a controlar
  float lat = 0, lon = 0;
  const char *provincia = "", *depto = "";
  // resultados
  char evento[48] = "", severidad[16] = "", vence[32] = "", titular[140] = "", tipoMsg[12] = "";
  char zona[1200] = ""; int nZona = 0;
  bool dentroPoligono = false, huboPoligono = false;
  // estado del polígono que se va leyendo
  char num[24]; int nNum = 0; double pLat = 0, pLon = 0, prevLat = 0, prevLon = 0, iniLat = 0, iniLon = 0;
  int puntos = 0; bool adentro = false; bool esperandoLon = false;

  void agregar(char *dst, size_t tam, char c) { size_t l = strlen(dst); if (l < tam - 1) { dst[l] = c; dst[l + 1] = 0; } }

  void abre(const char *n) override {
    if (!strcmp(n, "polygon")) { huboPoligono = true; puntos = 0; adentro = false; nNum = 0; esperandoLon = false; }
  }
  void texto(const char *n, char c) override {
    if (!strcmp(n, "event")) agregar(evento, sizeof evento, c);
    else if (!strcmp(n, "severity")) agregar(severidad, sizeof severidad, c);
    else if (!strcmp(n, "expires")) agregar(vence, sizeof vence, c);
    else if (!strcmp(n, "headline")) agregar(titular, sizeof titular, c);
    else if (!strcmp(n, "msgType")) agregar(tipoMsg, sizeof tipoMsg, c);
    else if (!strcmp(n, "areaDesc")) { if (nZona < (int)sizeof zona - 1) { zona[nZona++] = c; zona[nZona] = 0; } }
    else if (!strcmp(n, "polygon")) poligonoCar(c);
  }
  void cierra(const char *n) override {
    if (!strcmp(n, "polygon")) {
      poligonoCar(' ');
      if (puntos > 2) arista(prevLat, prevLon, iniLat, iniLon);   // cierra el anillo
      if (adentro) dentroPoligono = true;
    }
  }
  // Polígono CAP: "lat,lon lat,lon ..." · prueba de punto dentro de polígono (rayo)
  void arista(double aLat, double aLon, double bLat, double bLon) {
    if ((aLat > lat) != (bLat > lat)) {
      double x = (bLon - aLon) * (lat - aLat) / (bLat - aLat) + aLon;
      if (lon < x) adentro = !adentro;
    }
  }
  void poligonoCar(char c) {
    if (c == ',' || isspace((unsigned char)c)) {
      if (!nNum) return;
      num[nNum] = 0; nNum = 0;
      double v = atof(num);
      if (!esperandoLon) { pLat = v; esperandoLon = true; }
      else {
        pLon = v; esperandoLon = false;
        if (puntos == 0) { iniLat = pLat; iniLon = pLon; }
        else arista(prevLat, prevLon, pLat, pLon);
        prevLat = pLat; prevLon = pLon; puntos++;
      }
    } else if (nNum < (int)sizeof num - 1) num[nNum++] = c;
  }

  // ¿El aviso nombra el departamento dentro de la provincia?
  // Acepta "Santa Fe: Rosario, San Lorenzo" y "Rosario (Santa Fe)".
  bool zonaNombra() {
    static char Z[1200]; strcpy(Z, zona); mayus(Z);
    char P[40], D[40]; strncpy(P, provincia, 39); P[39] = 0; mayus(P); strncpy(D, depto, 39); D[39] = 0; mayus(D);
    static const char *provincias[] = {"BUENOS AIRES", "CATAMARCA", "CHACO", "CHUBUT", "CORDOBA", "CÓRDOBA", "CORRIENTES",
      "ENTRE RIOS", "ENTRE RÍOS", "FORMOSA", "JUJUY", "LA PAMPA", "LA RIOJA", "MENDOZA", "MISIONES", "NEUQUEN", "NEUQUÉN",
      "RIO NEGRO", "RÍO NEGRO", "SALTA", "SAN JUAN", "SAN LUIS", "SANTA CRUZ", "SANTA FE", "SANTIAGO DEL ESTERO",
      "TIERRA DEL FUEGO", "TUCUMAN", "TUCUMÁN", "CABA"};
    size_t ld = strlen(D);
    for (const char *p = strstr(Z, D); p; p = strstr(p + 1, D)) {
      // palabra entera y no "ROSARIO DE LA FRONTERA" / "ROSARIO VERA PEÑALOZA"
      if (p > Z && isalpha((unsigned char)p[-1])) continue;
      const char *q = p + ld;
      if (isalpha((unsigned char)*q)) continue;
      if (!strncmp(q, " DE ", 4) || !strncmp(q, " VERA", 5)) continue;
      while (*q == ' ') q++;
      if (*q == '(') {                                   // "Rosario (Santa Fe)"
        const char *c = strchr(q, ')');
        if (c && strstr(q, P) && strstr(q, P) < c) return true;
        if (c) continue;
      }
      // provincia nombrada más cerca antes del departamento
      const char *mejor = nullptr; const char *cual = nullptr;
      for (const char *prov : provincias) {
        for (const char *r = strstr(Z, prov); r && r < p; r = strstr(r + 1, prov))
          if (!mejor || r > mejor || (r == mejor && strlen(prov) > strlen(cual))) { mejor = r; cual = prov; }
      }
      if (mejor && !strcmp(cual, P)) return true;
    }
    return false;
  }

  bool afectaCiudad() {
    char z[8]; strncpy(z, zona, 7); z[7] = 0;
    bool zonaConTexto = false;
    for (const char *s = zona; *s; s++) if (isalpha((unsigned char)*s)) { zonaConTexto = true; break; }
    if (zonaConTexto) return zonaNombra();
    return dentroPoligono;
  }

  // Nivel del SMN: lo dice el titular ("AVISO NARANJA ...") o la severidad CAP
  const char *nivel() {
    char T[140]; strcpy(T, titular); mayus(T);
    if (strstr(T, "ROJ")) return "ROJO";
    if (strstr(T, "NARANJA")) return "NARANJA";
    if (strstr(T, "AMARILL")) return "AMARILLO";
    if (!strcmp(severidad, "Extreme")) return "ROJO";
    if (!strcmp(severidad, "Severe")) return "NARANJA";
    return "AMARILLO";
  }
  // Tipo corto para la pantalla
  void tipo(char *out, size_t tam) {
    char T[200]; snprintf(T, sizeof T, "%s %s", evento, titular); mayus(T);
    const char *t =
      strstr(T, "GRANIZ") ? "GRANIZO" :
      strstr(T, "TORMENT") ? "TORMENTAS" :
      strstr(T, "VIENTO") || strstr(T, "RAFAG") || strstr(T, "RÁFAG") ? "VIENTO" :
      strstr(T, "LLUVI") ? "LLUVIAS" :
      strstr(T, "NEV") || strstr(T, "NIEVE") ? "NEVADAS" :
      strstr(T, "CALOR") || strstr(T, "TEMPERATURA") ? "CALOR EXTREMO" :
      strstr(T, "NIEBLA") ? "NIEBLA" : nullptr;
    if (t) { strncpy(out, t, tam - 1); out[tam - 1] = 0; }
    else { strncpy(out, evento, tam - 1); out[tam - 1] = 0; mayus(out); }
  }
};

} // namespace al
