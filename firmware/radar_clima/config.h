// ─── Configuración del adorno ──────────────────────────────

// Tu Wi-Fi (tiene que ser de 2.4 GHz)
#define WIFI_NOMBRE     "nombre-de-tu-wifi"
#define WIFI_CLAVE      "clave-de-tu-wifi"

// Ubicación: el centro del mapa y el lugar que se controla en las alertas
#define CIUDAD          "ROSARIO"
#define LATITUD         -32.9468
#define LONGITUD        -60.6393
#define PROVINCIA       "Santa Fe"   // como la nombra el SMN en sus avisos
#define DEPARTAMENTO    "Rosario"

// Avisos al celu con la app gratis "ntfy" (ntfy.sh).
// Inventá un nombre difícil de adivinar, ponelo acá y suscribite al
// mismo nombre en la app. Dejalo vacío ("") para no mandar avisos.
#define NTFY_TEMA       ""

// Cada cuántos minutos se actualiza
#define MINUTOS         15   // normal
#define MINUTOS_ALERTA  10   // mientras hay una alerta vigente

// Animación del radar: cuántos cuadros (cada uno son 10 minutos)
#define CUADROS         6
