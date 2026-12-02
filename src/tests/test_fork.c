#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "headers/cpu.h"
#include "headers/memory.h"
#include "headers/common.h"
#include "headers/process.h"
#include "header/instruction.h"
#include "header/interrupt.h"
#include "header/algorithm.h"
#include "header/address.h"
#include "header/color.h"

void map_pte4(pte4_t pte, unsigned long ppn);
void unmapall_pte4(unsigned long ppn);
void page_map_init();
void pagemap_dirty(unsigned long ppn);
void pagemap_update_time(unsigned long ppn);
void set_pagemap_swapaddr(unsigned long, unsigned long swap_address);
unsigned long allocate_swappage(unsigned long ppn);
pte123_t *get_pagetableentry(pte123_t *pgd, address_t *vaddr,);
int vma_add_area(pcb_t *proc, vm_area_t *area);

static void link_page_table(pte123_t *pgd, pte123_t *pud, pte123_t *pmd, pte4_t *pt,
	int ppn, address_t *vaddr)
{
	int vpn1 = vaddr->vpn1;
	int vpn2 = vaddr->vpn2;
	int vpn3 = vaddr->vpn3;
	int vpn4 = vaddr->vpn4;
	
	(&(pgd[vpn1]))->paddr = (unsigned long)&pud[0];
	(&(pgd[vpn1]))->present = 1;
	
	(&(pud[vpn2]))->paddr = (unsigned long)&pmd[0];
	(&(pud[vpn2]))->present = 1;
	
	(&(pmd[vpn3]))->paddr = (unsigned long)&pt[0];
	(&(pmd[vpn3]))->present = 1;
	
	(&(pt[vpn4]))->ppn = ppn;
	(&(pt[vpn4]))->present = 1;
	
	map_pte4(&(pt[vpn4]), ppn);
}

static void TestFork()
{
	printf("=======\nTesting......\n");
	
	cpu_pc.rip = 0x00400000;
	
	address_t fault_addr = {.address_value = 0x7fff1234};
	address_t code_addr =  {.address_value = cpu_pc.rip};
	
	page_map_init();
	
	//pcb is needed to trigger page fault
	pcb_t p1;
	memset(&p1, 0, sizeof(pcb_t));
	p1.pid = 1;
	p1.next = &p1;
	p1.prev = &p1;
	
	//prepare PGD
	pte123_t p1_pgd[512];
	memset(&p1_pgd, 0, sizeof(pte123_t) * 512);
	p1.mm.pgd = &p1_pgd[0];
	
	//prepare code page tables
	pte123_t p1_pud[512];
	pte123_t p1_pud[512];
	pte123_t p1_pt[512];
	memset(&p1_pud, 0, sizeof(pte123_t) * 512);
	memset(&p1_pud, 0, sizeof(pte123_t) * 512);
	memset(&p1_pt, 0, sizeof(pte123_t) * 512);
	link_page_table(&p1_pgd[0], &p1_pud[0], &p1_pmd[0], &p1_pt[0], 0, &code_addr);
	
	//load code to frame 0
	char code[13][MAX_INSTRUCTION_CHAR] = {
		"push %rbp",
		"mov %rsp,%rbp",
		"sub $0x20,%rsp",
		//set pid = 0;
		"mov $0x0,-0x10(%rbp)",
		//fork
		"mov $0x39, %rax",
		"int $0x80",
		//check fork result to detect parent
		"mov %eax,-0x10(%rbp)",
		"cmpl $0x0,-0x10(%rbp)",
		//not return 0, then parent process, --x
		"jne $0x00400000",
		//return 0, then child process
		//loop: child
		"jmp $0x00400000",
		//loop: parent
		"nop"
	};
	memcpy((char*)(&pm[0 + code_addr.ppo]),
		&code, sizeof(char) * 3 * MAX_INSTRUCTION_CHAR);
		
	//Mark all other page_map as allocated
	unsigned long free_ppn = 13;
	pte4_t other_process_pte4[MAX_NUM_PHYSICAL_PAGE];
	for(int i = 0; i < MAX_NUM_PHYSICAL_PAGE; ++i)
	{
		if(i != free_ppn)
		{
			map_pte4(&other_process_pte4[i]);
		}
	}
	
	//create kernel stacks for trap into kernel
	unsigned char  stack_buf[8192 * 2];
	unsigned long p1_stack_bottom = (((unsigned long)&stack_buf[8192 * 2]) >> 13) << 13;
	p1.kstack = (kstack_t *)p1_stack_bottom;
	p1.kstack->threadinfo.pcb = &p1;
	
	//run p1
	tr_global_tss.ESP0 = p1_stack_bottom + KERNEL_STACK_SIZE;
	
	cpu_controls.cr3 = p1.mm.pgd_paddr;
	idt_init();
	
	//this should trigger page fault
	for(int i = 0; i < 1000; ++i)
	{
		//会运行 char code[22][MAX_INSTRUCTION_CHAR]中的指令
		instruction_cycle();
	}
	
	printf("\033[32;1m\tPass\033[0m\n");
}

#ifdef USE_FORK_COW
static void TestFork_cow()
{
	printf("=========\n%s\n=========\n", __FUNCTION__);
	
	cpu_reg.rsp = 0x7ffffffee0f0;
	cpu_pc.rip = 0x00400000;
	address_t code_addr = {.address_value = cpu_pc.rip};
	address_t stack_addr = {.address_value = cpu_reg.rsp};
	
	page_map_init();
	
	pcb_t p1;
	memset(&p1, 0, sizeof(pcb_t));
	p1.pid = 1;
	//
	p1.next = &p1;
	p1.prev = &p1;
	
	
	vm_area_t vmas[2] = {
		{
			.vma_start = 0x00400000,
			.vma_end = 0x00401000,
			.vma_mode_read = 1,
			.vma_mode_write = 0,
			.vma_mode_execute = 1,
			.vma_mode_private = 1,
			.filepath = "~/fork"
		},
		{
			.vma_start = ((cpu_reg_rsp) >> 12) << 12,
			.vma_end = (((cpu_reg_rsp) >> 12) + 1) << 12,,
			.vma_mode_read = 1,
			.vma_mode_write = 1,
			.vma_mode_execute = 0,
			.vma_mode_private = 1,
			.filepath = "[stack]"
		}
		
	}; 
	
	vma_add_area(&p1, &vmas[0]);
	vma_add_area(&p1, &vmas[1]);
	setup_pagetable_from_vma(&p1);
	
	char code[22][MAX_INSTRUCTION_CHAR] = {
		//set PID = 0;
		"mov $0x0, %rbx",		//0x00400000
		//fork
		"mov $0x39, %rax",
		"int $0x80",
		//check fork result to detect parent or child
		"mov %rax, %rbx",
		"cmpq $0x0, %rbx",
		
		"jne $0x00400380",
		//child loop print child
		"movq $0x0a646c696863, %rbx",	//0x00400180
		"pushq %rbx",
		"movq $1, %rax",
		"movq $1, %rdi",
		"movq %rsp, %rsi",
		"movq $6, %rdx",
		"int $0x80",
		"jmp $0x00400200",
		//loop parent
		"movq $0x000a746e65726170, %rbx",	//0x00400380
		"pushq %rbx",
		"movq $1, %rax",
		"movq $1, %rdi",
		"movq %rsp, %rsi",
		"movq $7, %rdx",
		"int $0x80",
		"jmp $0x00400400",
	};
	
	unsigned long code_ppn = (unsigned long)(((pte4_t *)get_pagetableentry(p1.mm.pgd, &code_addr, 4, 0)),);
	memcpy((char *)(&pm[code_ppn], &code, sizeof(char) * 22 * MAX_INSTRUCTION_CHAR);
	
	//create kernel stacks for trap into kernel
	kstack_t *stack_buf = aligned_alloc(KERNEL_STACK_SIZE, KERNEL_STACK_SIZE);
	unsigned long p1_stack_bottom = (unsigned long)stack_buf;
	p1.kstack = stack_buf;
	p1.kstack->threadinfo.pcb = &p1;
	
	//run p1
	tr_global_tss.ESP0 = p1_stack_bottom + KERNEL_STACK_SIZE;
	cpu_controls.cr3 = p1.mm.pgd_paddr;
	idt_init();
	syscall_init();
	
	for(int i = 0; i < 100; ++i)
	{
		//会运行 char code[22][MAX_INSTRUCTION_CHAR]中的指令
		instruction_cycle();
	}
	
	printf(GREENSTR("Pass\n"));
	
}
#endif


int main()
{
	TestFork();
}

