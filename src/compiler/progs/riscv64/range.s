# range.s: progs/riscv64/range.ff for GNU as: operands at the edges of each kind of field. Its bytes must equal
# what ttpc --target riscv64 makes of range.ff after the ELF header.
  .text
    .globl _start
_start:
  .option norvc
  jal x0, rangem
  .skip 6000
rangem:
  beq x6, x5, rangel
  addi x0, x0, 0
rangel:
  jalr x0, 0(x1)
  .option norvc
  addi x5, x6, -2048
  addi x5, x6, -2047
  addi x5, x6, 0
  addi x5, x6, 2046
  addi x5, x6, 2047
  slli x5, x6, 0
  slli x5, x6, 1
  slli x5, x6, 62
  slli x5, x6, 63
  jalr x5, -2048(x6)
  jalr x5, -2047(x6)
  jalr x5, 0(x6)
  jalr x5, 2046(x6)
  jalr x5, 2047(x6)
  sd x7, -2048(x6)
  sd x7, -2047(x6)
  sd x7, 0(x6)
  sd x7, 2046(x6)
  sd x7, 2047(x6)
  csrrw x5, 0, x6
  csrrw x5, 1, x6
  csrrw x5, 4094, x6
  csrrw x5, 4095, x6
  lui x5, 524288
  lui x5, 524289
  lui x5, 0
  lui x5, 1048574
  lui x5, 1048575
  .option rvc
  c.addi16sp sp, -512
  .option norvc
  .option rvc
  c.addi16sp sp, -496
  .option norvc
  .option rvc
  c.addi16sp sp, 480
  .option norvc
  .option rvc
  c.addi16sp sp, 496
  .option norvc
  .option rvc
  c.lui x5, 1048544
  .option norvc
  .option rvc
  c.lui x5, 1048545
  .option norvc
  .option rvc
  c.lui x5, 30
  .option norvc
  .option rvc
  c.lui x5, 31
  .option norvc
  .option rvc
  c.ldsp x5, 0(sp)
  .option norvc
  .option rvc
  c.ldsp x5, 8(sp)
  .option norvc
  .option rvc
  c.ldsp x5, 496(sp)
  .option norvc
  .option rvc
  c.ldsp x5, 504(sp)
  .option norvc
  .option rvc
  c.addi4spn x8, sp, 4
  .option norvc
  .option rvc
  c.addi4spn x8, sp, 8
  .option norvc
  .option rvc
  c.addi4spn x8, sp, 1016
  .option norvc
  .option rvc
  c.addi4spn x8, sp, 1020
  .option norvc
  .option rvc
  c.addi x5, -32
  .option norvc
  .option rvc
  c.addi x5, -31
  .option norvc
  .option rvc
  c.addi x5, 30
  .option norvc
  .option rvc
  c.addi x5, 31
  .option norvc
  .option rvc
  c.li x5, -32
  .option norvc
  .option rvc
  c.li x5, -31
  .option norvc
  .option rvc
  c.li x5, 0
  .option norvc
  .option rvc
  c.li x5, 30
  .option norvc
  .option rvc
  c.li x5, 31
  .option norvc
  .byte -128
  .byte -127
  .byte 0
  .byte 254
  .byte 255
  .word -2147483648
  .word -2147483647
  .word 0
  .word 4294967294
  .word 4294967295
  .byte 1
