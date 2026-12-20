; Fast Turbo Tape loader for the Lynx64 cassette image.
;
; This small bootstrap is loaded by the C64 KERNAL from the first
; standard-format block on the tape.  It then reads the main program as a
; Turbo Tape stream (pilot byte $02, countdown $09..$01, block ID, start/end
; address header, then payload + XOR checksum) and enters the program at $080D.

.setcpu "6502"

PTR_LO  = $c1
PTR_HI  = $c2
END_LO  = $c3
END_HI  = $c4
BYTEBUF = $bd
CHK     = $10

.segment "LOADER"

start:
        sei

        ; Turn on the datasette motor and keep the normal RAM/ROM layout.
        lda     #$1d
        sta     $01

        ; Blank the display while reading so VIC-II badlines cannot add
        ; jitter to the software pulse timing.
        lda     #$0b
        sta     $d011

        ; CIA#2 timer A threshold: 272 cycles (midway between a 0 and a 1
        ; pulse: 216 cycles for 0, 328 cycles for 1).
        lda     #$01
        sta     $dd05
        lda     #$10
        sta     $dd04

        lda     #$00
        sta     CHK

        ; Header block: find pilot/countdown, then read start/end addresses.
        jsr     sync
        stx     PTR_LO          ; pointer low byte = 0
        jsr     get_byte
        tay                     ; start low -> Y index
        jsr     get_byte
        sta     PTR_HI          ; start high
        jsr     get_byte
        sta     END_LO          ; end low
        jsr     get_byte
        sta     END_HI          ; end high

        lda     #$00
        sta     CHK

        ; Data block.
        jsr     sync

load_loop:
        jsr     get_byte
        sta     (PTR_LO),y
        eor     CHK
        sta     CHK
        iny
        bne     check
        inc     PTR_HI
check:
        cpy     END_LO
        lda     PTR_HI
        sbc     END_HI
        bcc     load_loop

        jsr     get_byte
        cmp     CHK
        beq     load_ok

load_error:
        inc     $d020
        jmp     load_error

load_ok:
        ; Stop timer A and clear pending CIA/tap flags before entering code.
        lda     #$00
        sta     $dd0e
        lda     $dd0d
        lda     $dc0d

        lda     #$1b
        sta     $d011
        lda     #$37
        sta     $01
        cli
        jmp     $080d

; Read one byte, most significant bit first.
get_byte:
        lda     #$01
        sta     BYTEBUF
gb_loop:
        jsr     get_bit
        rol     BYTEBUF
        bcc     gb_loop
        lda     BYTEBUF
        rts

; Wait for the next cassette pulse, start the timer, and report whether
; the previous pulse was longer than the threshold (carry = 1 for bit 1).
get_bit:
        lda     #$10
gb_wait:
        bit     $dc0d
        beq     gb_wait
        lda     $dd0d
        pha
        lda     #$19
        sta     $dd0e
        pla
        lsr
        rts

; Synchronize on repeated $02 pilot bytes followed by $09..$01 countdown.
sync:
        jsr     get_bit
        rol     BYTEBUF
        lda     BYTEBUF
        cmp     #$02
        bne     sync
        ldx     #$09
sync2:
        jsr     get_byte
        cmp     #$02
        beq     sync2
sync3:
        cpx     BYTEBUF
        bne     sync
        jsr     get_byte
        dex
        bne     sync3
        rts
