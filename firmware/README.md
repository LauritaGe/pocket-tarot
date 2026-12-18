# Pocket Tarot — versión física

El oráculo de bolsillo en una placa **Heltec Vision Master E213** (V1.1): un ESP32-S3 con pantalla de tinta electrónica de 2.13" (122 × 250 px) que viene soldada de fábrica. No hace falta soldar nada.

- **Toque corto** en el botón: carta → relato → otra carta
- **Mantener 1 segundo**: vuelve a HOLA
- **Mantener 3 segundos**: vuelve a POCKET TAROT (inicio total)
- Entre toque y toque la placa duerme y casi no gasta batería. La tinta sigue mostrando la carta igual.

Las 22 cartas, el dorso y la tipografía son bitmaps en hexadecimal (`datos.h`), los mismos dibujos de la app web.

## Qué necesitás

| Qué | Para qué |
| --- | --- |
| Heltec Vision Master E213 | La placa con la pantalla y los botones |
| Cable USB-C **de datos** | Cargar el programa (uno solo de carga no sirve) |
| Batería LiPo 3.7 V con conector de 1.25 mm (opcional) | Para usarlo sin cable. Antes de enchufarla, confirmá que el rojo coincida con el + de la placa |

## Cargar el programa (una sola vez)

1. **Instalá Arduino IDE 2** desde arduino.cc/en/software.
2. **Agregá las placas Heltec:** en *File → Preferences*, en *Additional boards manager URLs*, pegá:
   ```
   https://github.com/Heltec-Aaron-Lee/WiFi_Kit_series/releases/latest/download/package_heltec_esp32_index.json
   ```
   Después, en *Tools → Board → Boards Manager*, buscá **Heltec ESP32** e instalalo.
3. **Instalá la librería de la pantalla:** en *Tools → Manage Libraries*, buscá **heltec-eink-modules** (de Todd Herbert) e instalala.
   Si no aparece, bajá el ZIP desde github.com/todd-herbert/heltec-eink-modules y agregalo con *Sketch → Include Library → Add .ZIP Library*.
4. **Abrí** `pocket_tarot/pocket_tarot.ino`. Los otros dos archivos se abren solos en pestañas.
5. **Placa:** el `.ino` ya viene para la **Vision Master E213** (V1.1 o anterior). Si tenés otra (V1.0 o una Wireless Paper), cambiá la línea `EInkDisplay_...` por la que corresponda, que están listadas abajo de esa.
6. **Conectá la placa**, elegí en *Tools → Board* la **Vision Master E213** y el puerto en *Tools → Port*.
7. Tocá **Upload** (la flecha →).
   Si falla al subir: mantené apretado **BOOT**, tocá **RST**, soltá BOOT y volvé a intentar.

Al terminar aparece *POCKET TAROT*, después *HOLA*, y queda esperando el botón **21**.

## Si algo no anda

- **La pantalla nunca cambia (queda la imagen de fábrica):** probablemente tu placa tiene la pantalla nueva (Vision Master V1.1.1). En el `.ino` cambiá `EInkDisplay_VisionMasterE213` por `EInkDisplay_VisionMasterE213V1_1`.

- **La pantalla queda dada vuelta:** en el `.ino` cambiá `#define GIRO 0` por `2`.
- **No hace nada al apretar:** apretá **RST** una vez para reiniciar.
- **Quedan restos de la imagen anterior:** es normal en la tinta electrónica durante el barajado. La carta final sale con refresco completo y queda limpia.

## Archivos

- `pocket_tarot.ino` — el programa: botón, sueño profundo y flujo de pantallas
- `pantalla.h` — el motor de dibujo (marco, cartas, texto con tildes, girar invertidas)
- `datos.h` — dibujos en hex, tipografía y los textos de las 22 cartas
