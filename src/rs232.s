; Keyboard input for Lynx64.
; The UP9600 driver in up9600.s keeps the KERNAL 60 Hz keyboard scan
; running from its IRQ handler, so GETIN reads the normal keyboard buffer.
.setcpu "6502"

.export _kbd_get

.segment "CODE"

; unsigned char kbd_get(void)
_kbd_get:
    jmp $ffe4                ; KERNAL GETIN (returns 0 when no key)
