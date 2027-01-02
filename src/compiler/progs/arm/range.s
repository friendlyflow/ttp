# range.s: progs/arm/range.ff for GNU as: operands at the edges of each kind of field. Its bytes must equal
# what ttpc --target arm makes of range.ff after the ELF header.
  .text
    .globl _start
_start:
  .arm
  .syntax unified
  .arch armv7-a
  .fpu vfpv3-d16
  ldr r0, [r1, #-4095]
  ldr r0, [r1, #-4094]
  ldr r0, [r1, #0]
  ldr r0, [r1, #4094]
  ldr r0, [r1, #4095]
  ldrh r0, [r1, #-255]
  ldrh r0, [r1, #-254]
  ldrh r0, [r1, #0]
  ldrh r0, [r1, #254]
  ldrh r0, [r1, #255]
  ldrd r0, r1, [r12, #-255]
  ldrd r0, r1, [r12, #-254]
  ldrd r0, r1, [r12, #0]
  ldrd r0, r1, [r12, #254]
  ldrd r0, r1, [r12, #255]
  vldr d0, [r1, #-1020]
  vldr d0, [r1, #-1016]
  vldr d0, [r1, #0]
  vldr d0, [r1, #1016]
  vldr d0, [r1, #1020]
  add r0, r1, #0
  add r0, r1, #1
  add r0, r1, #254
  add r0, r1, #255
  lsl r0, r1, #0
  lsl r0, r1, #1
  lsl r0, r1, #30
  lsl r0, r1, #31
  movw r0, #0
  movw r0, #1
  movw r0, #65534
  movw r0, #65535
