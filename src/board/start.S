.syntax unified
.arm
.text
.global _start
.type _start,%function
_start:
 mov fp,#0
 mov lr,#0
 pop {r1}
 mov r2,sp
 push {r2}
 push {r0}
 ldr r3,=return_now
 push {r3}
 ldr r0,=main
 bl __libc_start_main
 bl abort
return_now:
 bx lr
.section .note.GNU-stack,"",%progbits
