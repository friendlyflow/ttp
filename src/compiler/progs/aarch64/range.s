# range.s: progs/aarch64/range.ff for GNU as: operands at the edges of each kind of field. Its bytes must equal
# what ttpc --target aarch64 makes of range.ff after the ELF header.
  .text
    .globl _start
_start:
  add x0, x1, #0
  add x0, x1, #1
  add x0, x1, #4094
  add x0, x1, #4095
  ldr x0, [x1, #0]
  ldr x0, [x1, #8]
  ldr x0, [x1, #32752]
  ldr x0, [x1, #32760]
  ldrb w0, [x1, #0]
  ldrb w0, [x1, #1]
  ldrb w0, [x1, #4094]
  ldrb w0, [x1, #4095]
  ldur x0, [x1, #-256]
  ldur x0, [x1, #-255]
  ldur x0, [x1, #0]
  ldur x0, [x1, #254]
  ldur x0, [x1, #255]
  movz x0, #0
  movz x0, #1
  movz x0, #65534
  movz x0, #65535
  stp x0, x2, [x1, #-512]
  stp x0, x2, [x1, #-504]
  stp x0, x2, [x1, #0]
  stp x0, x2, [x1, #496]
  stp x0, x2, [x1, #504]
  .word -2147483648
  .word -2147483647
  .word 0
  .word 4294967294
  .word 4294967295
