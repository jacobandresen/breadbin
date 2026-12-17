; stub.asm - the C64 Demo's loader: one program (a BASIC line at $0801, this
; stub, then the payload) that puts every block of the demo and the tune
; where it belongs, anywhere in the 64 KB, and starts the demo.
;
; The payload is the blocks back to back, in order of destination. The
; stub copies a small copier into the zero page (nothing is ever loaded
; there) and runs it with all 64 KB as RAM ($01 = $34):
;   1. the payload moves to the very top of memory, last page first (it only
;      ever moves up, so copying downwards from the end is a safe memmove);
;   2. each block is copied down to its destination, lowest first. A block's
;      destination never reaches the source of the blocks after it: those all
;      lie above it and fit between its end and $10000, the payload's end
;      (link.js proves the layout by simulating these same steps).
;
; Symbols from link.js:  PAGES  the payload's length in pages (rounded up)
;                         SRC0   where the first block starts once moved up
;                         ENTRY  the demo's start
; and blocks.asm: the table of blocks, 4 bytes each (destination, length).

src = $fc               ; copier pointers, at the top of the zero page
dst = $fe
cnt = $fa

        * = $0801
        !word basic_end, 10     ; 10 SYS2061
        !byte $9e
        !text "2061"
        !byte 0
basic_end
        !word 0

start   sei
        ldx #0                  ; the copier and its table into the zero page
-       lda copier_load,x
        sta copier,x
        inx
        cpx #copier_end - copier
        bne -
        jmp copier

copier_load
        !pseudopc $02 {
copier  lda #$34                ; RAM everywhere, I/O too
        sta $01
        ; 1. the payload to the top of memory, the last page first
        lda #0
        sta src
        sta dst
        lda #>(payload + (PAGES - 1) * 256)
        sta src + 1
        lda #$ff
        sta dst + 1
        ldx #PAGES
mvpage  ldy #0
-       lda (src),y
        sta (dst),y
        iny
        bne -
        dec src + 1
        dec dst + 1
        dex
        bne mvpage
        ; 2. each block down to its place, lowest first
        lda #<SRC0
        sta src
        lda #>SRC0
        sta src + 1
        ldx #0
        ldy #0
block   lda table,x
        sta dst
        lda table + 1,x
        sta dst + 1
        lda table + 2,x
        sta cnt
        lda table + 3,x
        sta cnt + 1
copy    lda cnt
        ora cnt + 1
        beq next
        lda (src),y
        sta (dst),y
        inc src
        bne +
        inc src + 1
+       inc dst
        bne +
        inc dst + 1
+       lda cnt
        bne +
        dec cnt + 1
+       dec cnt
        jmp copy
next    inx
        inx
        inx
        inx
        cpx #table_end - table
        bne block
        lda #$35                ; I/O back, the ROMs stay out
        sta $01
        jmp ENTRY
table
        !source "blocks.asm"
table_end
copier_end
        }
        !if copier_end > cnt { !error "the copier's table is too long for the zero page" }

        !align 255, 0
payload                         ; link.js appends the payload here
