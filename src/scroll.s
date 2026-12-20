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
; ahead of source, so copy backward.
_screen_scroll_down:
    ldx #$1F
down4:
    lda $0728,x
    sta $0750,x
    lda $DB28,x
    sta $DB50,x
    dex
    bpl down4

    ldx #$FF
down3:
    lda $0628,x
    sta $0650,x
    lda $DA28,x
    sta $DA50,x
    dex
    bpl down3

    ldx #$FF
down2:
    lda $0528,x
    sta $0550,x
    lda $D928,x
    sta $D950,x
    dex
    bpl down2

    ldx #$FF
down1:
    lda $0428,x
    sta $0450,x
    lda $D828,x
    sta $D850,x
    dex
    bpl down1
    rts
