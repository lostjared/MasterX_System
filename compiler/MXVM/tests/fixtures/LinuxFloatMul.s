.section .data
	LinuxFloatMul_lhs: .double 2
	LinuxFloatMul_rhs: .double 3
	.extern stderr
	.extern stdin
	.extern stdout
.section .bss
.section .text
	.extern atof
	.extern atol
	.extern calloc
	.extern exit
	.extern free
	.extern printf
	.extern strlen
	.p2align 4, 0x90
.global main
main:
	push %rbp
	mov %rsp, %rbp
	push %rbx
	sub $8, %rsp
	movsd LinuxFloatMul_lhs(%rip), %xmm0
	movsd LinuxFloatMul_rhs(%rip), %xmm1
	mulsd %xmm1, %xmm0
	movsd %xmm0, LinuxFloatMul_lhs(%rip)
	xor %eax, %eax
	movq -8(%rbp), %rbx
	leave
	ret



.section .note.GNU-stack,"",@progbits
