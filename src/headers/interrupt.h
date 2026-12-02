#ifndef __INTERRUPT_H
#define __INTERRUPT_H

#include <stdint.h>
#include <stdlib.h>
#include <setjmp.h>


#define	KERNEL_malloc malloc

int KERNEL_free(void *ptr);




typedef struct STRUCT_TRAPFRAME
{
	//error code
	unsigned long rip;
	//CS: counter segment
	//eflags
	unsigned long rsp;
	//SS: stack segment
	
}trapframe_t;


typedef struct STRUCT_USERFRAME
{
	cpu_reg_t regs;
	cpu_flags_t flags;
	
}userframe_t;

void idt_init();

void interrupt_stack_switching(uint64_t int_vec);
void interrupt_return_stack_switching();

uint64_t get_kstack_top_TSS();
uint64_t get_kstack_RSP();


jmp_buf USER_INSTRUCTION_ON_IRET;

#endif