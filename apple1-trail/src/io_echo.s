; io_echo.s - call the WozMon ECHO routine.
; __fastcall__ passes the character in A, which is what ECHO expects.

        .export _echo

ECHO    = $FFEF

_echo:  jmp ECHO
