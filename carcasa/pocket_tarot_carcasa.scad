// ─────────────────────────────────────────────────────────────
//  POCKET TAROT — carcasa para Heltec Vision Master E213 (con su acrílico)
//  Dos piezas que encastran a presión: FRENTE (con la ventana) y TAPA.
//  Todas las medidas en milímetros. Cambiá los números de abajo y
//  exportá cada pieza (F6 y después File → Export → STL).
// ─────────────────────────────────────────────────────────────

parte = "ambas";          // "frente", "tapa" o "ambas"

// ===== Placa (medida con la tapa de acrílico puesta) =====
placa_largo = 66.75;       // lado largo
placa_ancho = 30.41;       // lado corto
placa_alto  = 10.0;        // de la cara de la pantalla a lo más alto de atrás

// ===== Ventana de la pantalla =====
ventana_largo = 50.0;
ventana_ancho = 24.5;
ventana_corrimiento = 2.0; // la pantalla está corrida hacia el lado del USB

// ===== USB-C (lado corto) =====
usb_ancho = 13.0;          // agujero para el enchufe del cable
usb_alto  = 8.0;
usb_altura = 7.0;          // desde la cara de la pantalla hasta el centro del USB
usb_corrimiento = 0.0;     // corrimiento a lo ancho (0 = centrado)

// ===== Botones (canto largo) — distancia desde el borde del lado USB =====
boton21_x = 17.0;          // el de barajar
rst_x     = 11.4;
boot_x    = 5.7;
botones_altura = 4.3;      // desde la cara de la pantalla hasta el centro de los botones
boton_toque = 0.0;         // 0 = el taquito llega justo al canto de la placa. Si al apretar
                           // la pestaña el botón no responde, probá con 0.3 o 0.5
agujeritos = 0;            // RST y BOOT: 0 = ocultos (se usan solo para cargar programas,
                           // abriendo la tapa). Poné 2.2 para tener agujeritos de clip
boton_largo = 7.0;         // botón de barajar: pastilla que sobresale del costado
boton_ancho = 4.2;
boton_sobresale = 1.6;

// ===== Batería (detrás de la placa) =====
bateria_espacio = 6.0;     // 503035 = 5 mm de alto + 1 de aire. 0 = sin batería

// ===== Carcasa =====
pared   = 1.6;
frente  = 1.4;             // espesor del marco de adelante
fondo   = 1.6;             // espesor de la tapa
holgura = 0.3;             // aire entre la placa y la carcasa
ajuste  = 0.15;            // aire del encastre de la tapa (más chico = más duro)
radio   = 3.0;             // esquinas redondeadas
reborde = 2.4;             // cuánto entra la tapa adentro del frente
sello_radio = 11.0;        // tamaño del sello de la estrella en la tapa
sello_prof  = 0.8;         // profundidad del grabado

$fn = 48;

// ─── Medidas que salen solas ─────────────────────────────────
int_largo = placa_largo + 2 * holgura;
int_ancho = placa_ancho + 2 * holgura;
prof      = placa_alto + bateria_espacio;          // hueco interior
ext_largo = int_largo + 2 * pared;
ext_ancho = int_ancho + 2 * pared;
alto_frente = frente + prof;

// El eje X va a lo largo (el USB queda en X máximo), Y a lo ancho
// (los botones quedan en Y = 0) y Z hacia atrás desde la pantalla.

module rect_redondo(l, a, h, r) {
  rr = max(0.01, min(r, min(l, a) / 2 - 0.01));
  hull() for (x = [rr, l - rr], y = [rr, a - rr]) translate([x, y, 0]) cylinder(r = rr, h = h);
}

// Posición x (desde el borde de afuera) de algo medido desde el lado USB de la placa
function desde_usb(d) = pared + holgura + placa_largo - d;
function z_placa(d)   = frente + d;   // altura medida desde la cara de la pantalla

module pastilla(l, a) {   // rectángulo con puntas redondas, centrado
  hull() for (x = [-(l - a) / 2, (l - a) / 2]) translate([x, 0]) circle(d = a);
}

module estrella(r1, r2, n = 8) {
  polygon([for (i = [0 : 2 * n - 1]) let(r = i % 2 == 0 ? r1 : r2, a = 90 + i * 180 / n) [r * cos(a), r * sin(a)]]);
}

// ─── FRENTE ──────────────────────────────────────────────────
module frente() {
  tab_l = 12;      // pestaña flexible del botón 21
  tab_h = 5.2;
  ranura = 0.8;
  bx = desde_usb(boton21_x);
  bz = z_placa(botones_altura);
  difference() {
    rect_redondo(ext_largo, ext_ancho, alto_frente, radio);
    // hueco de la placa
    translate([pared, pared, frente]) rect_redondo(int_largo, int_ancho, prof + 1, max(0.5, radio - pared));
    // ventana de la pantalla, con bisel
    translate([ext_largo / 2 + ventana_corrimiento - ventana_largo / 2, ext_ancho / 2 - ventana_ancho / 2, -0.01])
      hull() {
        translate([0, 0, frente - 0.6]) rect_redondo(ventana_largo, ventana_ancho, 0.62, 1);
        translate([-0.8, -0.8, 0]) rect_redondo(ventana_largo + 1.6, ventana_ancho + 1.6, 0.01, 1.5);
      }
    // USB-C
    translate([ext_largo - pared - 1, ext_ancho / 2 + usb_corrimiento - usb_ancho / 2, z_placa(usb_altura) - usb_alto / 2])
      cube([pared + 2, usb_ancho, usb_alto]);
    // RST y BOOT: agujeritos
    if (agujeritos > 0)
      for (d = [rst_x, boot_x]) translate([desde_usb(d), -1, bz]) rotate([-90, 0, 0]) cylinder(d = agujeritos, h = pared + 2);
    // ranura en U alrededor de la pestaña del botón 21: la bisagra queda lejos
    // del USB y la punta libre justo sobre el botón, para que flexione bien
    translate([bx - tab_l + 3, -1, bz - tab_h / 2]) difference() {
      translate([0, 0, -ranura]) cube([tab_l + ranura, pared + 2, tab_h + 2 * ranura]);
      translate([-1, -0.5, 0]) cube([tab_l + 1, pared + 3, tab_h]);
    }
    // muesca para abrir la tapa con la uña
    translate([ext_largo / 2 - 5, -1, alto_frente - 1.2]) cube([10, pared + 2, 1.3]);
  }
  // botón de barajar: pastilla redondeada que sobresale, con el borde suavizado
  // (va sobre la parte que se mueve de la pestaña, sin tapar la ranura)
  translate([bx - 2, 0.01, bz]) rotate([90, 0, 0])
    hull() {
      linear_extrude(boton_sobresale - 0.5) pastilla(boton_largo, boton_ancho);
      linear_extrude(boton_sobresale) pastilla(boton_largo - 1.0, boton_ancho - 1.0);
    }
  translate([bx, pared - 0.01, bz]) rotate([-90, 0, 0]) cylinder(d = 2.6, h = max(0.2, holgura + boton_toque - 0.1));
}

// ─── TAPA ────────────────────────────────────────────────────
module tapa() {
  difference() {
    union() {
      rect_redondo(ext_largo, ext_ancho, fondo, radio);
      // reborde que entra en el frente (a presión)
      translate([pared + ajuste, pared + ajuste, fondo - 0.01])
        difference() {
          rect_redondo(int_largo - 2 * ajuste, int_ancho - 2 * ajuste, reborde, max(0.5, radio - pared));
          translate([1.2, 1.2, -0.1]) rect_redondo(int_largo - 2 * ajuste - 2.4, int_ancho - 2 * ajuste - 2.4, reborde + 1, 0.8);
        }
    }
    // sello grabado por fuera: la estrella de ocho puntas del dorso de las cartas,
    // dentro de un anillo. Trazos de al menos 0.9 mm para que salga bien impresa.
    translate([ext_largo / 2, ext_ancho / 2, -0.01]) linear_extrude(sello_prof) {
      difference() { circle(r = sello_radio); circle(r = sello_radio - 1.0); }
      difference() { estrella(sello_radio - 2.4, (sello_radio - 2.4) * 0.42); circle(r = 1.3); }
    }
  }
}

if (parte == "frente") frente();
else if (parte == "tapa") tapa();
else {
  frente();
  translate([0, ext_ancho + 8, 0]) tapa();
}
