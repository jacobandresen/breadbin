/* bb_host.h - host (non-C64 / Linux) memory & helper declarations for bb.h.
 * Included automatically by bb.h when not compiling with cc65. */
#ifndef BB_HOST_H
#define BB_HOST_H

extern unsigned char bb_screen_buf[1000];
extern unsigned char bb_color_buf[1000];
extern unsigned char bb_spare[1024], bb_spare_2[1024];
#define BB_SPARE   bb_spare
#define BB_SPARE_2 bb_spare_2
#define BB_SPARE_BEGIN
#define BB_SPARE_END
#define BB_FAST_BEGIN
#define BB_FAST_END
#define BB_SCREEN bb_screen_buf
#define BB_COLOR  bb_color_buf

const unsigned char *bb_tile_picture(unsigned char t);
unsigned char bb_peek(unsigned int addr);
void bb_poke(unsigned int addr, unsigned char v);
unsigned int bb_peekw(unsigned int addr);
void bb_pokew(unsigned int addr, unsigned int v);

#endif
