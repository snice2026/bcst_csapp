
assembly
section .data
	buffer db "...", 0xA
section .text
	global _start
	_start:
		mov rbx, 0
	loop:
		cmp rbx, 0xFFFFFFFFFFFFFFFF
		je end
		mov rax, 1
		mov rdi, 1
		mov rsi, buffer
		mov rdx, 4
		syscall
		add rbx, 1
		jmp loop
		add rbx, 1
		jmp loop
	end: