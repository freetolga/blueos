#ifndef PLOT_H
#define PLOT_H

#include <stdint.h>

void plot_init(uint8_t *fb, unsigned w, unsigned h);
void plot_clear(uint16_t bg_color);
void plot_axes(double xmin, double xmax, double ymin, double ymax, uint16_t color);
void plot_line(int x0, int y0, int x1, int y1, uint16_t color);

/* JerryScript globaline plot() ve cls() fonksiyonlarini kaydeder */
void plot_register_js(void);

#endif /* PLOT_H */
