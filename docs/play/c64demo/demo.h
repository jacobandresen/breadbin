/* demo.h - what the C scenes (scenes.c) share with demo.asm: its zero page
 * variables and its screen, given by build.js as -D defines. For breadbin's
 * C64 Demo. */
#ifndef DEMO_H
#define DEMO_H

#define POKE(a, v) (*(volatile unsigned char *)(a) = (v))
#define PEEK(a) (*(volatile unsigned char *)(a))
#define VIC ((volatile unsigned char *)0xd000)
#define COLOUR ((volatile unsigned char *)0xd800)

/* demo.asm's zero page (ZP + n there) */
#define frame PEEK(ZP + 0)      /* frames since the start (low byte) */
#define flash PEEK(ZP + 11)     /* the beat: 5 on the bar's first, 3 on the others, fading */
#define beats PEEK(ZP + 18)     /* beats since the start */

#define screen ((volatile unsigned char *)SCREEN)
#define sprite_ptr ((volatile unsigned char *)(SCREEN + 0x3f8))
#define coltab ((unsigned char *)COLTAB)   /* the raster colour per line of the middle (96) */

/* the sprite shapes (sprites.js), as sprite pointers */
#define SPR_BODY (SPR_BASE + 0)  /* + the step (0, 1) */
#define SPR_MANE (SPR_BASE + 2)
#define SPR_BODY_L (SPR_BASE + 7)  /* facing left: + the step */
#define SPR_MANE_L (SPR_BASE + 9)

/* demo.asm's starfield (deep space's), called from C */
#define stars_init() (((void (*)(void))STARS_INIT)())
#define stars_frame() (((void (*)(void))STARS_FRAME)())

/* demo.asm's sine: 256 steps round, 1..255 */
#define sine ((const unsigned char *)SINE)

#endif
