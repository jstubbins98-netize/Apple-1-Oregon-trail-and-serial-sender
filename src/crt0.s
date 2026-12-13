; crt0.s - startup code for the Apple-1.
; Sets up the hardware stack and the cc65 C stack, clears BSS, runs main,
; then returns to the WozMon prompt.

        .export   _init, _exit
        .export   __STARTUP__ : absolute = 1
        .import   _main, zerobss
        .import   __CSTACK_TOP__

        .include  "zeropage.inc"

WOZMON  = $FF1F                 ; WozMon GETLINE (shows the "\" prompt)

        .segment  "STARTUP"

_init:  cld
        ldx     #$FF
        txs
        lda     #<__CSTACK_TOP__
        sta     sp
        lda     #>__CSTACK_TOP__
        sta     sp+1
        jsr     zerobss
        jsr     _main
_exit:  jmp     WOZMON
