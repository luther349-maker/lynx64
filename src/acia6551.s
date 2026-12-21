; Lynx64 MOS 6551 ACIA modem driver (Ultimate 64 / C64 Ultimate build).
;
; Uses the Ultimate 64's built-in emulated MOS 6551 ACIA at $DE00 with
; the Modem Settings ACIA mapping set to DE00/IRQ.  The ACIA is programmed
; for fixed 9600 baud, 8N1, internal clock.
;
; The ACIA RX interrupt fills a 256-byte receive ring buffer and uses the
; ACIA command register to pause RX (RTS) at the high-water mark and
; resume it below the low-water mark, so page rendering cannot drop
; received bytes.  The KERNAL 60 Hz IRQ handler is chained for jiffies,
; keyboard scanning and normal system interrupts.
;
; C API:
;   unsigned char acia_start(void);
;   void acia_stop(void);
;   int  acia_get(void);
;   void __fastcall__ acia_put(unsigned char c);
;   void acia_clear(void);

.setcpu "6502"

.export _acia_start
.export _acia_stop
.export _acia_get
.export _acia_put
.export _acia_clear

; ACIA registers at DE00/IRQ mapping.
ACIA_BASE   = $de00
ACIA_DATA   = ACIA_BASE + 0
ACIA_STATUS = ACIA_BASE + 1
ACIA_CMD    = ACIA_BASE + 2
ACIA_CTRL   = ACIA_BASE + 3

; Command register values (no parity):
;   $09 = DTR on, RX IRQ enabled, TX enabled (no TX IRQ), RTS on
;   $01 = DTR on, RX IRQ enabled, TX/RTS off (RX flow-control pause)
;   $02 = DTR off, RX IRQ disabled, TX off
ACIA_CMD_RUN   = $09
ACIA_CMD_PAUSE = $01
ACIA_CMD_RESET = $02

; Control register: 8 bits, 1 stop bit, no parity, internal clock,
; 9600 baud (standard 6551 rate select $E).
ACIA_CTRL_9600_8N1 = $1e

; Status register bits.
ACIA_SR_RX_FULL  = $08
ACIA_SR_TX_EMPTY = $10

; Ring-buffer flow-control thresholds (bytes buffered).
ACIA_RTS_MAX = 192
ACIA_RTS_MIN = 64

.segment "BSS"
acia_old_irq:  .res 2
acia_rhead:    .res 1
acia_rtail:    .res 1
acia_paused:   .res 1
acia_put_c:    .res 1
acia_stat_tmp: .res 1
acia_ribuf:    .res 256

.segment "CODE"

;----------------------------------------------------------------------
; Store A in the receive ring, drop it if full, and assert RX pause at
; the high-water mark.  Clobbers A/X; preserves Y.
;----------------------------------------------------------------------
acia_store_a:
    pha
    ldx acia_rtail
    inx                      ; would tail + 1 collide with head?
    cpx acia_rhead
    beq @full
    dex
    pla
    sta acia_ribuf,x
    inx
    stx acia_rtail

    txa
    sec
    sbc acia_rhead           ; occupancy = tail - head
    cmp #ACIA_RTS_MAX
    bcc @done
    lda acia_paused
    bne @done
    lda #ACIA_CMD_PAUSE
    sta ACIA_CMD             ; drop RTS; pauses U64/VICE RX pacing
    lda #1
    sta acia_paused
@done:
    rts
@full:
    pla
    rts

;----------------------------------------------------------------------
; unsigned char acia_start(void)
; Program the ACIA for fixed 9600 8N1 and start interrupt-driven RX.
; Returns 1.
;----------------------------------------------------------------------
_acia_start:
    sei

    ; Save the KERNAL IRQ vector, install our handler, and patch the
    ; handler's tail jump to chain to the saved vector.
    lda $0314
    sta acia_old_irq
    lda $0315
    sta acia_old_irq+1
    lda $0314
    sta acia_chain+1
    lda $0315
    sta acia_chain+2
    lda #<acia_irq
    sta $0314
    lda #>acia_irq
    sta $0315

    ; Clear ring and flow-control state.
    lda #0
    sta acia_rhead
    sta acia_rtail
    sta acia_paused

    ; Programmed reset: aborts TX and closes any previous serial handle.
    lda #0
    sta ACIA_STATUS

    ; Program 9600 baud, 8 bits, 1 stop bit, no parity, internal clock.
    lda #ACIA_CTRL_9600_8N1
    sta ACIA_CTRL

    ; Clear status/IRQ/error and stale RX data after reset.
    lda ACIA_STATUS
    lda ACIA_DATA

    ; Enable DTR, TX, RX and the RX interrupt.
    lda #ACIA_CMD_RUN
    sta ACIA_CMD
    ; Acknowledge any interrupt raised by the command transition.
    lda ACIA_STATUS

    cli
    lda #1
    rts

;----------------------------------------------------------------------
; void acia_stop(void)
; Programmed reset, restore the KERNAL IRQ vector and stop the ACIA.
;----------------------------------------------------------------------
_acia_stop:
    sei
    lda #0
    sta ACIA_STATUS          ; programmed reset (DTR low / TX off)
    lda #ACIA_CMD_RESET
    sta ACIA_CMD
    lda ACIA_STATUS          ; clear pending ACIA IRQ
    lda ACIA_DATA            ; clear RX-full/error flags

    lda acia_old_irq
    sta $0314
    lda acia_old_irq+1
    sta $0315
    cli
    rts

;----------------------------------------------------------------------
; int acia_get(void)
; Return the next received byte, or -1 while the ring is empty.  Also
; resumes RX when the ring falls below the low-water mark.
;----------------------------------------------------------------------
_acia_get:
    ldx acia_rhead
    cpx acia_rtail
    beq @empty
    lda acia_ribuf,x
    inx
    stx acia_rhead

    pha                      ; save received byte
    lda acia_rtail
    sec
    sbc acia_rhead           ; occupancy = tail - head
    cmp #ACIA_RTS_MIN
    bcs @nore
    lda acia_paused
    beq @nore
    lda #ACIA_CMD_RUN
    sta ACIA_CMD             ; restore RTS / RX pacing
    lda #0
    sta acia_paused
@nore:
    pla
    ldx #0
    rts
@empty:
    lda #$ff
    ldx #$ff
    rts

;----------------------------------------------------------------------
; void __fastcall__ acia_put(unsigned char c)
; Wait for TX empty and send one byte, servicing RX while polling.
;----------------------------------------------------------------------
_acia_put:
    sta acia_put_c

    ; Re-enable TX/RTS if flow control paused the ACIA.
    lda acia_paused
    beq @poll
    lda #ACIA_CMD_RUN
    sta ACIA_CMD
    lda #0
    sta acia_paused

@poll:
    ; Keep the ACIA status/data read atomic with respect to our RX IRQ
    ; so a received byte cannot be stored twice (or lost) in the window
    ; before the main loop drains it.
    php
    sei
    lda ACIA_STATUS
    sta acia_stat_tmp
    and #ACIA_SR_RX_FULL
    beq @check_tx
    lda ACIA_DATA
    jsr acia_store_a
@check_tx:
    lda acia_stat_tmp
    and #ACIA_SR_TX_EMPTY
    beq @wait
    lda acia_put_c
    sta ACIA_DATA
    plp
    rts
@wait:
    plp
    jmp @poll

;----------------------------------------------------------------------
; void acia_clear(void)
; Discard received bytes and clear a paused RX state.
;----------------------------------------------------------------------
_acia_clear:
    php
    sei
    ldx acia_rtail
    stx acia_rhead
    lda acia_paused
    beq @done
    lda #ACIA_CMD_RUN
    sta ACIA_CMD
    lda #0
    sta acia_paused
@done:
    plp
    rts

;----------------------------------------------------------------------
; IRQ handler.  KERNAL $FF48 has already pushed A/X/Y before jumping via
; $0314; chain to the saved handler for the 60 Hz timer and keyboard.
;----------------------------------------------------------------------
acia_irq:
    lda ACIA_STATUS          ; read/ack ACIA IRQ
    and #ACIA_SR_RX_FULL
    beq acia_chain
    lda ACIA_DATA
    jsr acia_store_a
acia_chain:
    jmp $ea31                ; patched to the saved KERNAL IRQ handler
