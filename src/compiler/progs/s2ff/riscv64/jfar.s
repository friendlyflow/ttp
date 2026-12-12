	.option norvc
	.text
	.globl	jfar
	.type	jfar, @function
jfar:
	beqz	a0, .L1
	j	1f
1:	addi	a0, a0, 1
	jal	far_callee
	jal	ra, far_callee
	j	far_tail
.L1:
	ret
	.size	jfar, .-jfar
