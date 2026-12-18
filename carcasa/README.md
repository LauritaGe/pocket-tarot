# POCKET TAROT — CARCASA PARA IMPRIMIR EN 3D
Placa: Heltec Vision Master E213 (con su tapa de acrílico puesta)

ARCHIVOS
- pocket_tarot_frente.stl  → marco con la ventana de la pantalla y el botón de barajar
- pocket_tarot_tapa.stl    → tapa de atrás, encastra a presión
- pocket_tarot_carcasa.scad → diseño editable (OpenSCAD, gratis): todas las medidas
                               están arriba de todo como números

IMPRESIÓN (sugerido)
- Material: PLA
- Capa: 0.2 mm · Relleno: 20 % · Paredes: 3
- Frente: con la cara de la ventana apoyada en la cama. No necesita soportes.
- Tapa: con la estrella apoyada en la cama. No necesita soportes.

ANTES DE IMPRIMIR, CONVIENE MEDIR LA PLACA CON CALIBRE (con el acrílico):
  placa_largo  (diseño: 66.75 mm)
  placa_ancho  (diseño: 30.41 mm)
  placa_alto   (diseño: 10.0 mm, de la pantalla a lo más alto de atrás)
Si alguna difiere, cambiarla en el .scad y volver a exportar los STL.

AJUSTES ÚTILES EN EL .scad
- holgura (0.3): si la placa entra muy justa, subir a 0.4
- ajuste (0.15): si la tapa queda floja, bajar a 0.1; si no entra, subir a 0.25
- bateria_espacio (6): espacio para una batería 503035 atrás. 0 = sin batería
  (la carcasa queda unos 6 mm más finita)
- boton_toque (0): si al apretar la pestaña el botón 21 no responde, subir a 0.3

DETALLES
- Un solo botón a la vista: la pastilla del costado (barajar). Es parte de una
  pestaña flexible que, al apretarla, toca el botón 21 de la placa.
- RST y BOOT quedan tapados: solo se usan para cargar programas, abriendo la tapa.
  Si se quieren agujeritos para un clip, en el .scad poner agujeritos = 2.2
- Medidas finales: 70.6 × 34.8 × 19 mm (con batería) · 70.6 × 34.8 × 13 mm (sin batería)
