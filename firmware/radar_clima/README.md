# Radar del clima — adorno de tinta electrónica

Un adorno para la mesa o el estante: el radar de lluvia de tu zona y la temperatura, en la misma placa **Heltec Wireless Paper** del Pocket Tarot, pero en horizontal.

- **Izquierda:** el mapa del radar centrado en tu ciudad (la cruz), con anillos a ~50 y ~100 km. La lluvia débil se ve como puntitos, la moderada como trama y la fuerte en negro.
- **Derecha:** la temperatura, cómo está el cielo, si llueve cerca y la hora de la última actualización.
- Se actualiza solo **cada 10 minutos**. Apretando el botón **PRG** se actualiza al toque.
- Entre actualizaciones duerme. Si se corta el Wi-Fi, la pantalla queda con el último dato y reintenta a los 2 minutos.

**Datos:** radar de [RainViewer](https://www.rainviewer.com) (gratis para uso personal) y temperatura de [Open-Meteo](https://open-meteo.com) (gratis, sin registro).

## Qué necesitás

- Una placa Heltec Wireless Paper (la misma que la del Pocket Tarot)
- Cable USB-C de datos y, para dejarlo fijo, un cargador de celu
- Tu Wi-Fi de 2.4 GHz (la placa no se conecta a redes de 5 GHz)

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
4. En la pestaña **config.h**, completá el nombre y la clave de tu Wi-Fi. Si querés otra ciudad, cambiá también el nombre, la latitud y la longitud (las sacás de Google Maps: clic derecho sobre el lugar).
5. En el `.ino`, dejá sin `//` solo la línea de tu versión de placa (V1.1, V1.1.1 o V1.2, impresa atrás).
6. Elegí la placa **Wireless Paper** y el puerto, y tocá **Upload**.

Si la pantalla queda dada vuelta, cambiá `#define GIRO 1` por `3`.

## Si algo no anda

- **Dice "SIN RADAR":** RainViewer no tenía datos para tu zona en ese momento. En Argentina el radar a veces se corta. La temperatura se sigue mostrando igual.
- **No cambia nunca:** revisá el nombre y la clave del Wi-Fi en `config.h`, y que la red sea de 2.4 GHz.
- **Para ver qué está pasando:** abrí *Tools → Serial Monitor* con la placa conectada.
