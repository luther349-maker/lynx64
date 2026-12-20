; Keyboard input for Lynx64.
; The UP9600 driver in up9600.s keeps the KERNAL 60 Hz keyboard scan
; running from its IRQ handler, so GETIN reads the normal keyboard buffer.
.setcpu "6502"

.export _kbd_get
.export _kbd_reset

.segment "CODE"

; unsigned char kbd_get(void)
_kbd_get:
    jmp $ffe4                ; KERNAL GETIN (returns 0 when no key)

; void kbd_reset(void)
; Keep the keyboard from glitching the display / replaying stale input:
;  - drop keys typed ahead (KERNAL queue count NDX = $C6)
;  - lock the KERNAL's SHIFT+C= charset toggle ($0291 bit 7), which would
;    otherwise flip $D018 and turn the whole page into graphics characters
; SEI keeps the 60 Hz keyboard scan from appending mid-clear; the main
; program always runs with IRQs enabled, so CLI is the right way out.
_kbd_reset:
    sei
    lda #$00
    sta $c6
    lda #$80
    sta $0291
    cli
    rts
