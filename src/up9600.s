; Lynx64 UP9600 serial driver for the C64 user port.
;
; Adapted from the CCGMS terminal UP9600 driver (Copyright (c) 2016,2022,
; Craig Smith, alwyz, Michael Steil, BSD 3-clause) and Daniel Dallmann's
; original 1997 UP9600 RS-232 user-port driver.
;
; Supported timer rates (X / selected index):
;   0 = 300, 1 = 1200, 2 = 2400, 3 = 4800, 4 = 9600
;
; C API:
;   unsigned char __fastcall__ up9600_start(unsigned char baud_index);
;   void up9600_stop(void);
;   int  up9600_get(void);
;   void __fastcall__ up9600_put(unsigned char c);
;   void up9600_clear(void);

.setcpu "6502"

.export _up9600_start
.export _up9600_stop
.export _up9600_get
.export _up9600_put
.export _up9600_clear

; CIA#1
CIA1_TA_LO = $dc04
CIA1_TA_HI = $dc05
CIA1_TB_LO = $dc06
CIA1_TB_HI = $dc07
CIA1_SDR   = $dc0c
CIA1_ICR   = $dc0d
CIA1_CRA   = $dc0e
CIA1_CRB   = $dc0f

; CIA#2
CIA2_PA    = $dd00
CIA2_PB    = $dd01
CIA2_DDRB  = $dd03
CIA2_TB_LO = $dd06
CIA2_TB_HI = $dd07
CIA2_SDR   = $dd0c
CIA2_ICR   = $dd0d
CIA2_CRA   = $dd0e
CIA2_CRB   = $dd0f

; Interrupt / control bits
ICR_IR      = $80
ICR_FLG     = $10
ICR_SP      = $08
ICR_TB      = $02
ICR_TA      = $01

CR_START    = $01
CR_PBON     = $02
CR_LOAD     = $10
CR_SPOUT    = $40

RTS_MIN     = 30
RTS_MAX     = 100

.segment "BSS"
up_revtab:    .res 128
up_ribuf:     .res 256
up_rhead:     .res 1
up_rtail:     .res 1
up_outstat:   .res 1
up_sndtim:    .res 2
up_rcvtim:    .res 2
up_baud:      .res 1
up_put_c:     .res 1
up_save_x:    .res 1
up_save_y:    .res 1
up_old_irq:   .res 2
up_old_nmi:   .res 2
up_old_ta:    .res 2
up_old_tb:    .res 2
up_old_cra:   .res 1
up_old_crb:   .res 1
up_old_icr1:  .res 1
up_old_pa:    .res 1
up_old_pb:    .res 1
up_old_ddrb:  .res 1
up_old_c2tb:  .res 2
up_old_c2cra: .res 1
up_old_c2crb: .res 1
up_old_icr2:  .res 1

.segment "RODATA"
; Timer values indexed by $02A6: 0 = NTSC, 1 = PAL.
; 300-baud start value: NTSC 1022727/300 = 3409 ($0D51),
;                        PAL  985248/300 = 3284 ($0CD4).
up_timlo:  .byte $51, $d4
up_timhi:  .byte $0d, $0c
; 60 Hz KERNAL timer values: NTSC $4295, PAL $4025.
up_tb60lo: .byte $95, $25
up_tb60hi: .byte $42, $40

.segment "CODE"

;----------------------------------------------------------------------
; unsigned char __fastcall__ up9600_start(unsigned char baud_index)
; Probe the UP9600 interface, configure timers for the selected rate and
; install IRQ/NMI handlers.  Returns 1 on success, 0 if not detected.
;----------------------------------------------------------------------
_up9600_start:
    sta up_baud
    sei

    ; Save KERNAL vectors and timer state so stop can restore everything.
    lda $0314
    sta up_old_irq
    lda $0315
    sta up_old_irq+1
    lda $0318
    sta up_old_nmi
    lda $0319
    sta up_old_nmi+1
    lda CIA1_TA_LO
    sta up_old_ta
    lda CIA1_TA_HI
    sta up_old_ta+1
    lda CIA1_TB_LO
    sta up_old_tb
    lda CIA1_TB_HI
    sta up_old_tb+1
    lda CIA1_CRA
    sta up_old_cra
    lda CIA1_CRB
    sta up_old_crb
    lda CIA1_ICR
    and #$1f
    sta up_old_icr1
    lda CIA2_PA
    sta up_old_pa
    lda CIA2_PB
    sta up_old_pb
    lda CIA2_DDRB
    sta up_old_ddrb
    lda CIA2_TB_LO
    sta up_old_c2tb
    lda CIA2_TB_HI
    sta up_old_c2tb+1
    lda CIA2_CRA
    sta up_old_c2cra
    lda CIA2_CRB
    sta up_old_c2crb
    lda CIA2_ICR
    and #$1f
    sta up_old_icr2

    ; --- UP9600 interface probe (Dallmann/CCGMS pulse sequence) --------
    lda #$7f
    sta CIA2_ICR             ; disable all CIA#2 NMIs
    lda #0
    sta CIA2_CRA             ; stop CIA#2 timer A
    sta CIA2_CRB             ; stop CIA#2 timer B
    lda #$80
    sta CIA2_DDRB            ; PB7 used as output
    bit CIA2_ICR             ; clear pending flags
    ldx #8
@probe:
    stx CIA2_PB              ; PB7 low
    sta CIA2_PB              ; PB7 high (8 pulses clock SDR)
    dex
    bne @probe
    lda CIA2_ICR
    and #ICR_SP              ; SDR flag set when UP9600 wiring is present
    bne @probe_ok
    jmp @fail
@probe_ok:

    ; --- Generate bit-reversal table ------------------------------------
    ldx #0
@gentab:
    stx up_outstat
    ldy #8
@genloop:
    asl up_outstat
    ror a
    dey
    bne @genloop
    sta up_revtab,x
    inx
    bpl @gentab

    ; --- Calculate timer values for selected baud -----------------------
    ldx $02a6                ; 0 = NTSC, 1 = PAL
    lda up_timlo,x
    sta up_sndtim
    lda up_timhi,x
    sta up_sndtim+1
    ldx up_baud
    beq @noshift
    inx                      ; index 1 (1200) -> 2 shifts, ... 4 (9600) -> 5
@shift:
    lsr up_sndtim+1
    ror up_sndtim
    dex
    bne @shift
@noshift:
    lda up_sndtim+1
    lsr a
    sta up_rcvtim+1
    lda up_sndtim
    ror a
    sta up_rcvtim

    ; --- Install handlers -----------------------------------------------
    lda #<up9600_irq
    sta $0314
    lda #>up9600_irq
    sta $0315
    lda #<up9600_nmi
    sta $0318
    lda #>up9600_nmi
    sta $0319

    ; --- Move KERNAL 60 Hz timer IRQ to CIA#1 timer B -------------------
    ldx $02a6
    lda up_tb60lo,x
    sta CIA1_TB_LO
    lda up_tb60hi,x
    sta CIA1_TB_HI

    ; --- Timer A start values: TX half-bit and RX bit periods -----------
    lda up_rcvtim
    sta CIA1_TA_LO
    lda up_rcvtim+1
    sta CIA1_TA_HI
    lda up_sndtim
    sta CIA2_TB_LO
    lda up_sndtim+1
    sta CIA2_TB_HI

    ; --- Start CIA#1 timer A in serial output mode ----------------------
    lda #(CR_SPOUT | CR_LOAD | CR_START)
    sta CIA1_CRA

    lda #0
    sta up_rhead
    sta up_rtail

    lda #1
    sta up_outstat
    sta CIA1_ICR             ; clear timer A IRQ mask

    lda #(CR_LOAD | CR_START)
    sta CIA1_CRB             ; start timer B (60 Hz keyboard/jiffy IRQ)

    lda #$92                 ; stop CIA#2 timer B, PB7 high
    sta CIA2_CRB

    ; CIA#2: enable FLAG (start bit) and SDR (byte received) NMIs
    lda #(ICR_IR | ICR_FLG | ICR_SP)
    bit CIA2_ICR
    sta CIA2_ICR

    ; CIA#1: enable timer B (60 Hz) and SDR IRQs
    lda #$8a
    sta CIA1_ICR

    lda #$ff
    sta CIA2_PB              ; PB0-PB7 default high (also asserts DTR)
    sta CIA1_SDR             ; SP1 idle high

    lda #2                   ; RTS is the only PB output
    sta CIA2_DDRB

    lda #1
    cli
    rts

@fail:
    lda #0
    sta CIA2_CRA
    sta CIA2_CRB
    lda up_old_c2crb
    sta CIA2_CRB
    lda up_old_c2cra
    sta CIA2_CRA
    lda up_old_pa
    sta CIA2_PA
    lda up_old_pb
    sta CIA2_PB
    lda up_old_ddrb
    sta CIA2_DDRB
    lda #$7f
    sta CIA2_ICR             ; disable all CIA#2 NMIs
    lda CIA2_ICR             ; clear pending flags
    lda up_old_icr2
    and #$1f
    sta CIA2_ICR             ; restore original CIA#2 mask
    cli
    lda #0
    rts

;----------------------------------------------------------------------
; void up9600_stop(void)
; Disable the interface and restore KERNAL IRQ/NMI/timer state.
;----------------------------------------------------------------------
_up9600_stop:
    sei

    lda #$7f
    sta CIA2_ICR             ; disable all CIA#2 NMIs
    lda #$7f
    sta CIA1_ICR             ; disable all CIA#1 IRQs

    ; Stop and restore CIA#1 timers/latches/control registers.
    lda #0
    sta CIA1_CRA
    sta CIA1_CRB
    lda up_old_ta
    sta CIA1_TA_LO
    lda up_old_ta+1
    sta CIA1_TA_HI
    lda up_old_tb
    sta CIA1_TB_LO
    lda up_old_tb+1
    sta CIA1_TB_HI
    lda up_old_cra
    sta CIA1_CRA
    lda up_old_crb
    sta CIA1_CRB

    ; Stop and restore CIA#2 timers/control registers and port B.
    lda #0
    sta CIA2_CRA
    sta CIA2_CRB
    lda up_old_c2tb
    sta CIA2_TB_LO
    lda up_old_c2tb+1
    sta CIA2_TB_HI
    lda up_old_c2cra
    sta CIA2_CRA
    lda up_old_c2crb
    sta CIA2_CRB
    lda up_old_pa
    sta CIA2_PA
    lda up_old_pb
    sta CIA2_PB
    lda up_old_ddrb
    sta CIA2_DDRB

    lda CIA2_ICR             ; clear any pending CIA#2 flags
    lda CIA1_ICR             ; clear any pending CIA#1 flags

    ; Restore KERNAL vectors.
    lda up_old_irq
    sta $0314
    lda up_old_irq+1
    sta $0315
    lda up_old_nmi
    sta $0318
    lda up_old_nmi+1
    sta $0319

    lda up_old_icr2          ; original CIA#2 interrupt mask
    and #$1f
    sta CIA2_ICR
    lda up_old_icr1          ; original CIA#1 interrupt mask
    and #$1f
    sta CIA1_ICR

    cli
    rts

;----------------------------------------------------------------------
; int up9600_get(void)
; Returns received byte 0..255, or -1 when the ring buffer is empty.
;----------------------------------------------------------------------
_up9600_get:
    ; Reading CIA2 PB keeps VICE's UP9600 PB7/DSR probe counter from
    ; mistaking timer B's PB7 pulses for probe clocks (real hardware is
    ; unaffected by a port read).
    bit CIA2_PB
    ldx up_rhead
    cpx up_rtail
    beq @empty
    lda up_ribuf,x
    inx
    stx up_rhead

    pha                      ; save byte
    lda up_rtail
    sec
    sbc up_rhead             ; occupancy = tail - head
    cmp #RTS_MIN
    bcs @norts               ; still backed up; keep RTS disabled
    lda CIA2_PB
    and #2
    bne @norts               ; RTS already enabled
    lda #$ff                 ; low-water mark: re-enable RTS
    sta CIA2_PB
@norts:
    pla
    ldx #0
    rts

@empty:
    lda #$ff
    ldx #$ff
    rts

;----------------------------------------------------------------------
; void __fastcall__ up9600_put(unsigned char c)
; Put one byte (A = c) to the serial interface, blocking until sent.
;----------------------------------------------------------------------
_up9600_put:
    sta up_put_c
    stx up_save_x
    sty up_save_y

    ; Wait for any previous transmission to finish (bounded timeout).
    ldx #0
    ldy #0
@wait:
    lda up_outstat
    beq @ready
    dey
    bne @wait
    dex
    bne @wait
@ready:
    ; Reverse bit order part 1: bit 7 into carry, lower 7 bits as index.
    lda up_put_c
    cmp #$80
    and #$7f
    tax

    ; Set TXD to 1 (stop bit) while preparing.
    lda #$04
    ora CIA2_PA
    sta CIA2_PA

    ; Wait for DTR/CTS flow-control lines (preserves carry).
@flow:
    lda CIA2_PB
    and #$44
    eor #$04
    beq @flow

    ; Reverse bit order part 2 (carry = original bit 7).
    lda up_revtab,x
    adc #0

    ; Send start bit + data bits 7..1 in the first SDR byte.
    lsr a
    sta CIA1_SDR
    lda #2
    sta up_outstat
    ; Send data bit 0 in MSB followed by seven stop bits.
    ror a
    ora #$7f
    sta CIA1_SDR

    clc
    ldx up_save_x
    ldy up_save_y
    rts

;----------------------------------------------------------------------
; void up9600_clear(void)
; Discard all bytes currently in the receive ring buffer.
;----------------------------------------------------------------------
_up9600_clear:
    php
    sei
    ldx up_rtail
    stx up_rhead
    lda #$ff
    sta CIA2_PB
    plp
    rts

;----------------------------------------------------------------------
; IRQ handler (replaces KERNAL $EA31 while UP9600 is active).
; KERNAL $FF48 has already pushed A/X/Y before jumping via $0314.
;----------------------------------------------------------------------
up9600_irq:
    lda CIA1_ICR             ; read/ack IRQ flags
    tay
    and #ICR_SP              ; SDR interrupt?
    beq @no_sdr
    ldx up_outstat
    beq @no_sdr
    dex
    stx up_outstat
@no_sdr:
    tya
    and #ICR_TB              ; timer B underflow (60 Hz)?
    beq @notim
    jsr $ffea                ; UDTIM (jiffy clock)
    jsr $ea87                ; SCNKEY (keyboard scan)
@notim:
    jmp $ea81                ; restore Y/X/A and RTI

;----------------------------------------------------------------------
; NMI handler.  Hardware NMI enters $FE43 (SEI) then JMP ($0318).
; The 6502 does not save A/X/Y and KERNAL's entry only does SEI, so
; save A and X here before touching CIA registers.  Y is never modified.
;----------------------------------------------------------------------
up9600_nmi:
    pha
    txa
    pha
    lda CIA2_ICR             ; read/ack flags; bit 7 = any enabled IRQ
    bpl up9600_nmi_done      ; not ours (e.g. RESTORE key): ignore
    and #ICR_SP              ; SDR (byte received) or FLAG (start bit)?
    bne up9600_nmi_bytrdy

up9600_nmi_startbit:
    bit CIA2_PB              ; reset VICE's UP9600 probe pulse counter
    lda #(CR_LOAD | CR_PBON | CR_START)   ; $13
    sta CIA2_CRB             ; start timer B clocking received bits
    sta CIA2_ICR             ; clear FLAG/TB/TA masks, keep SDR enabled
    jmp up9600_nmi_done

up9600_nmi_bytrdy:
    ; Deassert RTS as early as possible: VICE polls RTS in its UP9600
    ; model only every bit period, and writing RTS low while it has
    ; already started the next byte drops that byte.  A direct constant
    ; write avoids racing the mainline's RTS update.
    lda up_rtail
    sec
    sbc up_rhead             ; occupancy before storing this byte
    cmp #(RTS_MAX - 1)       ; resulting occupancy >= RTS_MAX?
    bcc @rts_ok
    lda #$fd                 ; PB1 low = RTS disabled
    sta CIA2_PB
@rts_ok:
    bit CIA2_PB              ; reset VICE's PB7/DSR probe pulse counter
    lda #$92                 ; force-load, PB7 high, stop timer B
    sta CIA2_CRB             ; stop timer B, PB7 high
    lda #$90                 ; IR|FLG: re-enable start-bit NMI
    sta CIA2_ICR
    lda CIA2_SDR             ; receive byte (bit order reversed)
    cmp #$80                 ; bit 7 -> carry
    and #$7f
    tax
    lda up_revtab,x
    adc #0

    ldx up_rtail             ; store in receive ring buffer
    sta up_ribuf,x
    inx
    stx up_rtail

up9600_nmi_done:
    pla
    tax
    pla
    rti
