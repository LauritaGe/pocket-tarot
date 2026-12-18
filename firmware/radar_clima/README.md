# Radar del clima — adorno de tinta electrónica para la heladera

El radar de lluvia de tu zona, la temperatura y las **alertas oficiales del SMN** en una placa **Heltec Vision Master E213** (la misma del Pocket Tarot), en horizontal y a batería.

## Qué muestra

- **Izquierda:** el mapa del radar centrado en tu ciudad (la cruz), con anillos a ~50 y ~100 km. La lluvia débil se ve como puntitos, la moderada como trama y la fuerte en negro.
- **Derecha, normal:** la temperatura grande, cómo está el cielo, si llueve cerca y la hora de la última actualización.
- **Derecha, con alerta:** el panel pasa a **negro** con *¡ALERTA!*, el tipo (granizo, tormentas, viento, lluvias, calor extremo…), el nivel del SMN (amarillo, naranja o rojo) y hasta qué hora rige.

## Cómo se comporta

- Se actualiza solo cada **15 minutos**, y cada **10** mientras hay una alerta vigente.
- **Botón 21:** actualiza al toque y **anima el radar de la última hora**, cuadro por cuadro, para ver para dónde van las nubes.
- **Cuando aparece una alerta nueva** para tu departamento, anima el radar, cambia al panel de alerta y te manda **un aviso al celu**.
- Entre actualizaciones duerme. Si se corta el Wi-Fi, queda la última imagen y reintenta a los 2 minutos.

## De dónde salen los datos

- **Alertas:** el feed oficial del Servicio Meteorológico Nacional (CAP, licencia CC BY 4.0). Para los avisos de corto plazo busca tu departamento por nombre. Para las alertas generales, que vienen como una zona dibujada en el mapa, calcula si tu ciudad cae adentro.
- **Radar:** Weather data by [RainViewer](https://www.rainviewer.com) (gratis para uso personal).
- **Temperatura:** [Open-Meteo](https://open-meteo.com) (gratis, sin registro).

> El adorno muestra los avisos del SMN tal como salen. No reemplaza las indicaciones oficiales: ante una alerta naranja o roja, seguí lo que diga el SMN.

## Qué necesitás

- Una placa Heltec Vision Master E213
- Una **batería LiPo de 3.7 V con conector de 1.25 mm**. Con una de 1000 mAh debería durar unas 3 semanas por carga (es una estimación). Se recarga enchufando la placa por USB-C.
- Tu Wi-Fi de 2.4 GHz (la placa no se conecta a redes de 5 GHz)
- Para la heladera: una carcasa impresa en 3D con imanes, o un imán plano pegado atrás

## Avisos al celu (ntfy)

1. Instalá la app gratis **ntfy** (Android o iPhone).
2. Inventá un nombre difícil de adivinar, por ejemplo `radar-laurita-8k2q`. Cualquiera que lo sepa puede leer esos avisos.
3. En la app tocá **+** y suscribite a ese nombre.
4. Ponelo en `config.h`, en `NTFY_TEMA`.

## Cargar el programa

Si ya cargaste el Pocket Tarot, los pasos 1 y 2 ya los tenés hechos.

1. **Placas Heltec:** en *File → Preferences*, en *Additional boards manager URLs*, pegá
   `https://github.com/Heltec-Aaron-Lee/WiFi_Kit_series/releases/latest/download/package_heltec_esp32_index.json`
   y después instalá **Heltec ESP32** desde *Tools → Board → Boards Manager*.
2. **Librerías:** en *Tools → Manage Libraries*, instalá estas tres:
   - **heltec-eink-modules** (Todd Herbert)
   - **PNGdec** (Larry Bank)
   - **ArduinoJson** (Benoit Blanchon)
3. Abrí `radar_clima/radar_clima.ino`.
4. En la pestaña **config.h**, completá tu Wi-Fi y el tema de ntfy. Para otra ciudad, cambiá también la latitud y la longitud (clic derecho en Google Maps), la provincia y el departamento.
5. El `.ino` ya viene para la **Vision Master E213** (V1.1 o anterior). Si tenés otra placa, cambiá la línea `EInkDisplay_...` por la que corresponda.
6. Elegí la placa **Vision Master E213** y el puerto, y tocá **Upload**.

La primera vez tarda un poco más, porque revisa todos los avisos publicados por el SMN.

## Si algo no anda

- **La pantalla nunca cambia (queda la imagen de fábrica):** probablemente tu placa tiene la pantalla nueva (Vision Master V1.1.1). En el `.ino` cambiá `EInkDisplay_VisionMasterE213` por `EInkDisplay_VisionMasterE213V1_1`.

- **Queda dado vuelta:** cambiá `#define GIRO 1` por `3` en el `.ino`.
- **Dice "RADAR NO DISPONIBLE":** RainViewer no tenía datos para tu zona en ese momento. En Argentina el radar a veces se corta. La temperatura y las alertas siguen funcionando.
- **No cambia nunca:** revisá el Wi-Fi en `config.h` y que la red sea de 2.4 GHz.
- **Para ver qué está pasando:** *Tools → Serial Monitor* con la placa conectada.
