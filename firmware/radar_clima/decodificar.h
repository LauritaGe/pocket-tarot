// Convierte cada renglón de la imagen PNG del radar en niveles de lluvia
#pragma once
#include <PNGdec.h>
#include "pantalla.h"

PNG png;

int pngDibujar(PNGDRAW *p) {
  int tam = png.getWidth();
  const uint8_t *px = p->pPixels;
  const uint8_t *pal = p->pPalette;
  for (int x = 0; x < p->iWidth; x++) {
    uint8_t r, g, b, a = 255;
    switch (p->iPixelType) {
      case PNG_PIXEL_TRUECOLOR_ALPHA: r = px[x*4]; g = px[x*4+1]; b = px[x*4+2]; a = px[x*4+3]; break;
      case PNG_PIXEL_TRUECOLOR:       r = px[x*3]; g = px[x*3+1]; b = px[x*3+2]; break;
      case PNG_PIXEL_GRAY_ALPHA:      r = g = b = px[x*2]; a = px[x*2+1]; break;
      case PNG_PIXEL_GRAYSCALE:       r = g = b = px[x]; break;
      case PNG_PIXEL_INDEXED: {
        int bpp = p->iBpp, i;
        if (bpp == 8) i = px[x];
        else { int porByte = 8 / bpp; i = (px[x / porByte] >> ((porByte - 1 - x % porByte) * bpp)) & ((1 << bpp) - 1); }
        r = pal[i*3]; g = pal[i*3+1]; b = pal[i*3+2];
        if (p->iHasAlpha) a = pal[768 + i];
        break;
      }
      default: return 0;
    }
    rc::radarPixel(x, p->y, tam, rc::clasificar(r, g, b, a));
  }
  return 1;
}
