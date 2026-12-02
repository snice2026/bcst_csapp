
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "headers/cpu.h"
#include "headers/memory.h"
#include "headers/process.h"
#include "header/interrupt.h"
#include "header/address.h"

typedef void (*intrrupt_handler_t)();

typedef struct IDT_ENTRY_STRUCT
{
	intrrupt_handler_t handler;
}idt_entry_t;

idt_entry_t idt[256];

void pagefault_handler();
void syscall_handler();
void timer_handler();

void do_syscall(int syscall_no);
void fix_pagefault();
void os_schedule();

void idt_init()
{
	idt[0x0e].handler = pagefault_handler;
	idt[0x80].handler = syscall_handler;
	idt[0x81].handler = timer_handler;
}

static void print_kstack();

unsigned long get_kstack_top_TSS()
{
	//Trick: we do not use GDT. Instead, TR directly points to TSS (actually Stack)
	unsigned long ks = tr_global_tss.ES0;
	assert(ks % KERNEL_STACK_SIZE == 0);
	return ks;
}

unsigned long get_kstack_RSP()
{
	return (((cpu_reg.rsp) >> 13) << 13);
}

/*
	TRAP FRAME IS PART OF HARDWARE's CONCERN
	
	8191 +--------------+ RSP from TSS when interrupt begin 
		 | Trap Frame	|
		 +--------------+ RSP after trap
		 | User Frame 	|
		 +--------------+
		 |				|
		 | Used by		|
		 | Kernel func	|
		 |				|	
		 +--------------+
		 | Thread info	|
	0	 +--------------+

*/

static void hardware_push_trapframe(trapframe_t *tf)
{
	//This function simulates the implementation of CPU hardware
	//It's part of CPU's interrupt handling
	
	//1. Get the current rsp value. This value is a virtual address.
	// This virtual address points to the kernel stack top
	// this virtual address comes from TSS of the process in DRAM
	// The kernel stack is allocated on PCB creation, and stored to TSS in DRAM
	// when the process is switched to
	// This function is only invoked when trap from user mode to kernel mode
	// So ensure that the kernel stack is empty now
	//Attention: rsp is virtual address, mapped by kernel part of page table
	//but in our simulator, the kernel virtual address is the address of the simulator process
	unsigned long rsp = cpu_reg.rsp;
	assert(rsp == get_kstack_top_TSS());
	
	//2.Push the prepared trapframe to kernel stack
	unsigned int tf_size = sizeof(trapframe_t);
	assert(tf_size < KERNEL_STACK_SIZE);
	rsp -= tf_size;
	memcpy((trapframe_t *)rsp, tf, tf_size);
	
	//3. update rsp
	cpu_pc.rsp = rsp;
}

static void hardware_pop_trapframe()
{
	unsigned int tf_size = sizeof(trapframe_t);
	assert(tf_size < KERNEL_STACK_SIZE);
	
	unsigned long rsp = cpu_reg.rsp;
	assert((rsp + tf_size) == get_kstack_top_TSS());
	
	trapframe_t tf;
	memcpy(&tf, (trapframe_t *)rsp, tf_size);
	
	//pop trap frame
	rsp += tf_size;
	cpu_reg.rsp = rsp;
	
	//restore the SS and ESP registers to their values prior to the interrupt or exception
	cpu_pc.rip = tf.rip;
	
	cpu_reg.rsp = tf.rsp;
}

static void software_push_userframe()
{
	//check the size
	unsigned int uf_size = sizeof(userframe_t);
	unsigned int tf_size = sizeof(trapframe_t);
	assert(tf_size < KERNEL_STACK_SIZE);
	assert(uf_size < KERNEL_STACK_SIZE - sizeof(trapframe_t));
	
	//get the vaddr of kstack low
	unsigned long rsp = cpu_reg.rsp;
	assert((rsp + tf_size + uf_size) == get_kstack_top_TSS());
	
	//store user frame to kstack
	rsp -= uf_size;
	userframe_t uf = {
		.regs = cpu_reg,
		.flags = cpu_flags
	};
	memcpy((userframe_t *)rsp, &uf, uf_size);
	
		
	//push rsp
	cpu_reg.rsp = rsp;
}

static void software_pop_userframe()
{
	//check the size
	unsigned int uf_size = sizeof(userframe_t);
	unsigned int tf_size = sizeof(trapframe_t);
	assert(tf_size < KERNEL_STACK_SIZE);
	assert(uf_size < KERNEL_STACK_SIZE - sizeof(trapframe_t));
	
	//get the vaddr of kstack low
	unsigned long rsp = cpu_reg.rsp;
	assert((rsp + tf_size + uf_size) == get_kstack_top_TSS());
	
	//restore user frame from kstack
	userframe_t uf;
	memcpy(&uf, (userframe_t *)rsp, uf_size);
	rsp += uf_size;
	
	//restore cpu registers from user frame
	memcpy(&cpu_reg, &uf.regs, sizeof(cpu_reg));
	memcpy(&cpu_flags, &uf.flags, sizeof(cpu_flags));
	
	//pop rsp
	cpu_reg.rsp = rsp;
}

{
	
	unsigned int tf_size = sizeof(trapframe_t);
	assert(tf_size < KERNEL_STACK_SIZE);
	
	//get the starting address of trap frame
	//which is the low address of kstack now
	unsigned long rsp = cpu_reg.rsp;
	assert((rsp + tf_size) == get_kstack_top_TSS());
	
	//restore the trap frame
	//tf is holding the user thread context
	trapframe_t tf;
	memcpy(&tf, (trapframe_t *)rsp, tf_size);
	
	//pop trap frame
	rsp += tf_size;
	cpu_reg.rsp = rsp;
	
	//restore the CS and EIP registers to their values prior to the interrupt or exception
	cpu_pc.rip = tf.rip;
	
	//restore the EFLAGS register
	//No EFLAGS in this simulator
	
	//a stack switch back to the stack of the interrupted procedure
	cpu_reg.rsp = tf.rsp;
	
	interrupt_handler_t handler = idt[int_vec].handler;
	
	//6.If the call is through an interrupt gate
	//  clears the IF flag in the EFLAGS register
	
	//  Not needed because our interrupt is in isa.c:instruction_cycle
	//  but for kernel routine the code is running in host's CPU
	//	so emulator's interrupt cannot interrupt host's CPU
	
	//7.Begin execution of the handler procedure at the new privilege level
	cpu_pc.rip = (unsigned long)&handler;
	handler();
	
	//interrupt return (iret instruction in kernel code)
	interrupt_return_stack_switching();
	
	//This function will not return
	//The longjmp will move to the instruction cycle of the newly scheduled process
	//This interrupt_stack_switching will not return to the old process (invoker)
	longjmp(USER_INSTRUCTION_ON_IRET, 1);
}

void interrupt_stack_switching(unsigned long int_vec)
{
	assert(0 <= int_vec && int_vec < 255);
	
	trapframe_t tf = {
		.rip = cpu_pc.rip,
		.rsp = cpu_reg.rsp,
	};
	
	cpu_reg.rsp = get_kstack_top_TSS();
	
	hardware_push_trapframe(&tf);
	
	interrupt_handler_t handler = idt[int_vec].handler;

	cpu_pc.rip = (unsigned long )&handler;
	handler();
	
	interrupt_return_stack_switching();
	
	longjmp(USER_INSTRUCTION_ON_IRET, 1);
}

void interrupt_return_stack_switching()
{
	hardware_pop_trapframe();
}


void timer_handler()
{
	printf("\033[32;1m\Timer interrupt to invoke OS scheduling\033[0m\n");
	software_push_userframe();
	/*
		---------------------
		After os_schedule, rip is running in another process
		Though the kernel code part does not change
		PCB, page table, kernel stack are all new
		So the user frame restored here is for the new scheduled process		
		---------------------
	*/
	os_schedule();
	software_pop_userframe();
}

void pagefault_handler()
{
	printf("\033[32;1m\Page fault handling\033[0m\n");
	software_push_userframe();
	fix_pagefault();
	os_schedule();
	software_pop_userframe();
}

void syscall_handler()
{
	printf("\033[32;1m\Invoking System call [%ld]\033[0m\n", cpu_reg.rax);
	
	//push user general registers to kernel stack
	//to save the context of user thread
	software_push_userframe();
	
	unsigned long rsp_after_do_syscall = cpu_reg.rsp;
	
	do_syscall(cpu_reg.rax);
	cpu_reg.rsp = rsp_after_do_syscall;
	
	//after the task of syscall
	//OS schedules to another process
	os_schedule();
	software_pop_userframe();
}


static void print_kstack()
{
	unsigned long kstack_bottom_vaddr = get_kstack_RSP();
	unsigned long kstack_top_vaddr = kstack_bottom_vaddr + KERNEL_STACK_SIZE;
	
	unsigned long tfa = kstack_top_vaddr - sizeof(trapframe_t);
	unsigned long ufa = tfa - sizeof(userframe_t);
	
	pcb_t *pcb = get_current_pcb();
	
	printf("Kernel stack info [PID = %ld]\n" \
	"top vaddr:\t0x%016lx\n" \
	"bottom vaddr:\t0x%016lx\n" \
	"RSP now:\t0x%016lx\n" \
	"RIP now:\t0x%016lx\n", pcb->pid, kstack_top_vaddr, kstack_bottom_vaddr, cpu_reg.rsp, cpu_reg.rip);
	
	//whole stack
	int size64 = sizeof(unsigned long);
	int num64 = KERNEL_STACK_SIZE / size64;
	int n_cols = 8;
	unsigned long base = kstack_top_vaddr - size64;
	for(int r = 0; r < 3; ++r)
	{
		printf("[%16lx]", base);
		for(int c = 0; c < n_cols; ++c)
		{
			unsigned long val64 = *(unsigned long *)base;
		
			if(tfa <= base)
			{
				printf("\033[32;1m%16lx \033[0m", val64);
			}
			else if(ufa <= base)
			{
				printf("%16lx ", val64);
			}
			base -= size64;
		}
		printf("\n");
	}
	
	//trap frame
	printf("======\nTrap frame: 0x%016lx\n", tfa);
	trapframe_t *tf = (trapframe_t *)tfa;
	printf("RIP: 0x%016lx\nRSP: 0x%016lx\n", tf->rip, tf->rsp);
	
	printf("======\nUser frame: 0x%016lx\n", ufa);
	userframe_t *uf = (userframe_t *)ufa;
	printf("RAX: 0x%016lx\n" \
			"RBX: 0x%016lx\n" \
			"RCX: 0x%016lx\n" \
			"RDX: 0x%016lx\n" \
			"RSI: 0x%016lx\n" \
			"RDI: 0x%016lx\n" \
			"RBP: 0x%016lx\n" \
			"RSP : 0x%016lx\n" \
			"CF: %d\tZF: %d\tSF: %d\tOF: %d\n",
			uf->regs.rax,
			uf->regs.rbx,
			uf->regs.rcx,
			uf->regs.rdx,
			uf->regs.rsi,
			uf->regs.rdi,
			uf->regs.rbp,
			uf->regs.rsp,
			uf->regs.cf,
			uf->regs.zf,
			uf->regs.sf,
			uf->regs.of);
	
}
