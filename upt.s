	.file	"upt.c"
	.text
	.def	exit;	.scl	3;	.type	32;	.endef
	.seh_proc	exit
exit:
	pushq	%rbp
	.seh_pushreg	%rbp
	pushq	%rdi
	.seh_pushreg	%rdi
	leaq	(%rsp), %rbp
	.seh_setframe	%rbp, 0
	.seh_endprologue
	movl	%ecx, 24(%rbp)
	movl	24(%rbp), %eax
	movslq	%eax, %rdx
	movl	$0, %eax
	movq	%rdx, %rdi
/APP
 # 28 "src/kernel/bin/../ulib.h" 1
	int $0x80
 # 0 "" 2
/NO_APP
	.seh_endproc
	.globl	_start
	.def	_start;	.scl	2;	.type	32;	.endef
	.seh_proc	_start
_start:
	pushq	%rbp
	.seh_pushreg	%rbp
	movq	%rsp, %rbp
	.seh_setframe	%rbp, 0
	subq	$32, %rsp
	.seh_stackalloc	32
	.seh_endprologue
	movq	%rcx, 16(%rbp)
	movl	$1, %ecx
	call	exit
	nop
	addq	$32, %rsp
	popq	%rbp
	ret
	.seh_endproc
	.ident	"GCC: (Rev3, Built by MSYS2 project) 16.2.0"
