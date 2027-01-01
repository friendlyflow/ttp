# range.s: progs/x86_64/range.ff for GNU as: operands at the edges of each kind of field. Its bytes must equal
# what ttpc --target x86_64 makes of range.ff after the ELF header.
  .text
    .globl _start
_start:
  .byte 0x48, 0x83, 0xc1, 128
  .byte 0x48, 0x83, 0xc1, 129
  .byte 0x48, 0x83, 0xc1, 0
  .byte 0x48, 0x83, 0xc1, 126
  .byte 0x48, 0x83, 0xc1, 127
  addq $-2147483648, %rcx
  addq $-2147483647, %rcx
  .byte 0x48, 0x81, 0xc1
  .long 0
  addq $2147483646, %rcx
  addq $2147483647, %rcx
  {rex} addl $-2147483648, %ecx
  {rex} addl $-2147483647, %ecx
  .byte 0x40, 0x81, 0xc1
  .long 0
  .byte 0x40, 0x81, 0xc1
  .long 4294967294
  .byte 0x40, 0x81, 0xc1
  .long 4294967295
  pushq $-2147483648
  pushq $-2147483647
  .byte 0x68
  .long 0
  pushq $2147483646
  pushq $2147483647
  .byte -128
  .byte -127
  .byte 0
  .byte 254
  .byte 255
  .short -32768
  .short -32767
  .short 0
  .short 65534
  .short 65535
