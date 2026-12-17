; cstart.s - the C64 Demo's C block (scenes.c, cc65) starts here: a jump
; table demo.asm calls at fixed offsets from CSCENES, and the C runtime's
; setup without the KERNAL (cc65's own crt0 is for a program started from
; BASIC; the demo has banked the ROMs out). For breadbin's C64 Demo.

        .export __STARTUP__ : absolute = 1      ; (instead of cc65's crt0)
        .import _stampede_init, _stampede_frame, _bridge_init, _bridge_frame, _flight_init, _flight_frame, _carousel_init, _carousel_frame, _space_unicorns_init, _space_unicorns_frame, _hurdles_init, _hurdles_frame
        .import __BSS_RUN__, __BSS_SIZE__
        .importzp c_sp, ptr1

        .segment "STARTUP"
        jmp setup               ; CSCENES + 0: once, before the interrupts start
        jmp _stampede_init      ; CSCENES + 3: the stampede part's init
        jmp _stampede_frame     ; CSCENES + 6: ... and a frame of it
        jmp _bridge_init        ; CSCENES + 9: the rainbow bridge's init
        jmp _bridge_frame       ; CSCENES + 12: ... and a frame of it
        jmp _flight_init        ; CSCENES + 15: the rainbow flight's init
        jmp _flight_frame       ; CSCENES + 18: ... and a frame of it
        jmp _carousel_init      ; CSCENES + 21: the unicorn carousel's init
        jmp _carousel_frame     ; CSCENES + 24: ... and a frame of it
        jmp _space_unicorns_init ; CSCENES + 27: unicorns in space's init
        jmp _space_unicorns_frame ; CSCENES + 30: ... and a frame of it
        jmp _hurdles_init       ; CSCENES + 33: the hurdle race's init
        jmp _hurdles_frame      ; CSCENES + 36: ... and a frame of it

; zero the C variables (BSS) and point the C stack at its own 128 bytes
setup:  lda #<__BSS_RUN__
        sta ptr1
        lda #>__BSS_RUN__
        sta ptr1 + 1
        lda #0
        tay
        ldx #>__BSS_SIZE__      ; the whole pages...
        beq @rest
@page:  sta (ptr1),y
        iny
        bne @page
        inc ptr1 + 1
        dex
        bne @page
@rest:  cpy #<__BSS_SIZE__      ; ...and the rest
        beq @done
        sta (ptr1),y
        iny
        bne @rest
@done:  lda #<cstack_end
        sta c_sp
        lda #>cstack_end
        sta c_sp + 1
        rts

        .segment "CSTACK"
        .res 128                ; cc65's software stack (arguments; locals are static: -Cl)
cstack_end:
