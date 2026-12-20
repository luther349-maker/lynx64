; Fast text-screen scrolling for the 21-row Lynx64 content area.
; The header, link status, message and key-help rows stay fixed.
; Copies both screen RAM ($0400) and color RAM ($D800) in 256-byte
; chunks using absolute indexed addressing.
.setcpu "6502"

.export _screen_scroll_up
.export _screen_scroll_down

.segment "CODE"

; Scroll content rows 1..21 up by one row (20 rows x 40 bytes = 800 bytes).
; Source is one row ahead of destination, so copy forward.
_screen_scroll_up:
    ldx #$00
up1:
    lda $0450,x
    sta $0428,x
    lda $D850,x
    sta $D828,x
    inx
    bne up1

    ldx #$00
up2:
    lda $0550,x
    sta $0528,x
    lda $D950,x
    sta $D928,x
    inx
    bne up2

    ldx #$00
up3:
    lda $0650,x
    sta $0628,x
    lda $DA50,x
    sta $DA28,x
    inx
    bne up3

    ldx #$1F
up4:
    lda $0750,x
    sta $0728,x
    lda $DB50,x
    sta $DB28,x
    dex
    bpl up4
    rts

; Scroll content rows 1..21 down by one row. Destination is one row
; ahead of source, so copy backward (highest addresses first).
;
; The 800 bytes are copied in chunks of 255, 255, 255 and 35 bytes. A
; 255-byte chunk runs X = $FF..$01 and ends on `dex / bne`, which costs
; no more code than the 256-byte `dex / bpl` form it replaces. (`bpl`
; from $FF exits after one pass, which garbled the display whenever the
; page was scrolled up.) Each chunk's base address is its first byte - 1
; so that index $01 is that first byte.
;
;   chunk   source offsets   base (screen / colour)
;     3        545..799      $0648 / $DA48
;     2        290..544      $0549 / $D949
;     1         35..289      $044A / $D84A
;     0          0..34      $0428 / $D828   (X = 34..0, ends on bpl)
_screen_scroll_down:
    ldx #$FF
down3:
    lda $0648,x
    sta $0670,x
    lda $DA48,x
    sta $DA70,x
    dex
    bne down3

    ldx #$FF
down2:
    lda $0549,x
    sta $0571,x
    lda $D949,x
    sta $D971,x
    dex
    bne down2

    ldx #$FF
down1:
    lda $044A,x
    sta $0472,x
    lda $D84A,x
    sta $D872,x
    dex
    bne down1

    ldx #$22
down0:
    lda $0428,x
    sta $0450,x
    lda $D828,x
    sta $D850,x
    dex
    bpl down0
    rts
