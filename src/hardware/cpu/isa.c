
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "headers/cpu.h"
#include "headers/memory.h"
#include "headers/common.h"
#include "headers/algorithm.h"
#include "headers/instruction.h"
#include "headers/interrupt.h"

//update the rip pointer to the next instruction sequentially
static inline void increase_pc()
{
	//we are handling the fix-length of assembly string here
	//but their size can be variable as true X86 instruction
	//that's because the operands' sizes follow the specific encoding rule
	//the risc-v is a fixed length ISA
	cpu_pc.rip = cpu_pc.rip + sizeof(char) * MAX_INSTRUCTION_CHAR;
	
}




void mov_handler(od_t *src_od, od_t *dst_od)
{
	if(src_od->type == OD_REG && dst_od->type == OD_REG)
	{
		//src: register
		//dst: register
		*(unsigned long *)(dst_od->value) = *(unsigned long *)(src_od->value);
		increase_pc();
		cpu_flags.__flags_value = 0;
		return;
	}
	else if(src_od->type == OD_REG && dst_od->type == OD_MEM)
	{
		//src: register
		//dst: virtual address
		unsigned long dst_pa = va2pa(dst_od->value);
		cpu_write64bits_dram(dst_pa, *(unsigned long *)(src_od->value));
		increase_pc();
		cpu_flags.__flags_value = 0;
	}
	else if(src_od->type == OD_MEM && dst_od->type == OD_REG)
	{
		//src: virtual address 
		//dst: register
		unsigned long src_pa = va2pa(src_od->value);
		*(unsigned long *)(dst_od->value) = cpu_read64bits_dram(src_pa);
		increase_pc();
		cpu_flags.__flags_value = 0;
	}
	else if()
	{
		//src: virtual address 
		//dst: register		
		*(unsigned long *)(dst_od->value) = src_od->value;
		increase_pc();
		cpu_flags.__flags_value = 0;
	}
}

void push_handler(od_t *src_od, od_t *dst_od)
{
	if(src_od->type == OD_REG)
	{
		//src: register
		//dst: empty
		cpu_reg.rsp = cpu_reg.rsp - 8;
		cpu_write64bits_dram(cpu_reg.rsp, *(unsigned long *)(src_od->value));
		increase_pc();
		cpu_flags.__flags_value = 0;
	}
	
}

void pop_handler(od_t *src_od, od_t *dst_od)
{
	//src: register
	//dst: empty
	if(src_od->type == OD_REG)
	{
		unsigned long oldval = cpu_read64bits_dram(cpu_reg.rsp);
		cpu_reg.rsp = cpu_reg.rsp + 8;
		*(unsigned long*)(src_od->value) = oldval;
		increase_pc();
		cpu_flags.__flags_value = 0;
	}
	
}

void leave_handler(od_t *src_od, od_t *dst_od)
{
	//movq %rbp, %rsp
	cpu_reg.rsp = cpu_reg.rbp;
	
	//popq %rbp
	unsigned long oldval = cpu_read64bits_dram(cpu_reg.rsp);
	cpu_reg.rsp = cpu_reg.rsp + 8;
	cpu_reg.rbp = oldval;
	increase_pc();
	cpu_flags.__flags_value = 0;
	
}

void call_handler(od_t *src_od, od_t *dst_od)
{
	//src: immediate number: virtual address of target function starting
	//dst: empty
	//push the return value
	//x86-64 put the return value into the ram
	//but arm64 put the return value into the register x30(LR)
	cpu_reg.rsp = cpu_reg.rsp - 8;
	cpu_write64bits_dram(cpu_reg.rsp, cpu_pc.rip + sizeof(char) * MAX_INSTRUCTION_CHAR);
	//jump to target function address
	//TODO: support PC relative addressing
	cpu_pc.rip = (src_od->value);
	cpu_flags.__flags_value = 0;
}


void ret_handler(od_t *src_od, od_t *dst_od)
{
	//src: empty
	//dst: empty
	//pop rsp
	//but jump rirectly to the address X30 pointer to in arm64
	unsigned long ret_addr = cpu_read64bits_dram(cpu_reg.rsp);
	cpu_reg.rsp = cpu_reg.rsp + 8;
	cpu_pc.rip = ret_addr;
	cpu_flags.__flags_value = 0;
}

void add_handler(od_t *src_od, od_t *dst_od)
{
	if(src_od->type == OD_REG && dst_od->type = OD_REG)
	{
		//src: register (value: 64bit map)
		//dst: register (value: 64bit map)
		unsigned long val = *(unsigned long *)(dst_od->value) + *(unsigned long)(src_od->value);
		
		int val_sign = ((val >> 63) & 0x1);
		int src_sign = ((*(unsigned long *)(src_od->value) >> 63) & 0x1)
		int dst_sign = ((*(unsigned long *)(src_od->value) >> 63) & 0x1)
		
		//set condition flags
		cpu_flags.CF = (val < *(unsigned long *)(src_od->value)); //unsigned 
		//if result is zero, set to 1		
		cpu_flags.ZF = (val == 0);
		//if last bit is 1, set to 1
		cpu_flags.SF = (val_sign);
		//signed
		//src_sign == 0 && dst_sign == 0 means two digital are positive
		//src_sign == 1 && dst_sign == 1 means two digtial are negtive
		cpu_flags.OF = (src_sign == 0 && dst_sign == 0 && val_sign == 1) || (src_sign == 1 && dst_sign == 1 && val_sign == 0);
	
		//update register
		*(unsigned long *)(dst_od->value) = val;
		// signed and unsigned value follow the same addition. e.g.
        // 5 = 0000000000000101, 3 = 0000000000000011, -3 = 1111111111111101, 5 + (-3) = 0000000000000010
		increase_pc();
		return;
	}
}

void sub_handler(od_t *src_od, od_t *dst_od)
{
	if(src_od->type == OD_IMM && dst_od->type = OD_REG)
	{
		//src: register (value: 64bit map)
		//dst: register (value: 64bit map)
		unsigned long val = *(unsigned long *)(dst_od->value) + (~(src_od->value) + 1);
		
		int val_sign = ((val >> 63) & 0x1);
		int src_sign = ((*(unsigned long *)(src_od->value) >> 63) & 0x1)
		int dst_sign = ((*(unsigned long *)(src_od->value) >> 63) & 0x1)
		
		//set condition flags
		cpu_flags.CF = (val > *(unsigned long *)(dst_od->value)); //unsigned 
		cpu_flags.ZF = (val == 0);
		cpu_flags.SF = (val_sign);
		cpu_flags.OF = (src_sign == 1 && dst_sign == 0 && val_sign == 1) || (src_sign == 0 && dst_sign == 1 && val_sign == 0);
	
		//update register
		*(unsigned long *)(dst_od->value) = val;
		// signed and unsigned value follow the same addition. e.g.
        // 5 = 0000000000000101, 3 = 0000000000000011, -3 = 1111111111111101, 5 + (-3) = 0000000000000010
		increase_pc();
		return;
	}
}


void cmp_handler(od_t *src_od, od_t *dst_od)
{
	if(src_od->type == OD_IMM && dst_od->type = OD_MEM)
	{
		dval = cpu_read64bits_dram(dst_od->value);
	}	
	else if(src_od->type == OD_IMM && dst_od->type = OD_REG)
	{
		dval = *(unsigned long *)(dst_od->value);
	}
	
	val = dval + (~(src_od->value) + 1);
	
	int val_sign = ((val >> 63) & 0x1);
	int src_sign = (((src_od->value) >> 63) & 0x1);
	int dst_sign = ((dval >> 63) & 0x1);
	
	// set condition flags
    cpu_flags.CF = (val > dval); // unsigned

    cpu_flags.ZF = (val == 0);
    cpu_flags.SF = val_sign;

    cpu_flags.OF = (src_sign == 1 && dst_sign == 0 && val_sign == 1) || (src_sign == 0 && dst_sign == 1 && val_sign == 0);

    // signed and unsigned value follow the same addition. e.g.
    // 5 = 0000000000000101, 3 = 0000000000000011, -3 = 1111111111111101, 5 + (-3) = 0000000000000010
    increase_pc();
    return;
}

void jne_handler(od_t *src_od, od_t *dst_od)
{
	// src_od is actually a instruction memory address
    // but we are interpreting it as an immediate number
    if (cpu_flags.ZF == 0)
    {
        // last instruction value != 0
        cpu_pc.rip = (src_od->value);
    }
    else
    {
        // last instruction value == 0
        increase_pc();
    }
    cpu_flags.__flags_value = 0;
}

void jmp_handler(od_t *src_od, od_t *dst_od)
{
    cpu_pc.rip = (src_od->value);
    cpu_flags.__flags_value = 0;
}

void lea_handler(od_t *src_od, od_t *dst_od)
{
	// src: virtual address - The effective address computed from instruction
       // dst: register - The register to load the effective address
	if (src_od->type == OD_MEM && dst_od->type == OD_REG)
	{
		*(unsigned long *)(dst_od->value) = src_od->value;
        increase_pc();
        cpu_flags.__flags_value = 0;
        return;
	}
}

void int_handler(od_t *src_od, od_t *dst_od)
{
    if (src_od->type == OD_IMM)
	{
		
		increase_pc();
        cpu_flags.__flags_value = 0;
		
		// This function will not return.
        interrupt_stack_switching(src_od->value);
	}
	
}

void nop_handler(od_t *src_od, od_t *dst_od)
{
    increase_pc();
}

// from inst.c
void parse_instruction(char *inst_str, inst_t *inst);

void instruction_cycle()
{
	setjmp(USER_INSTRUCTION_ON_IRET);

    global_time += 1;
	
	// get the instruction string by program counter
	char inst_str[MAX_INSTRUCTION_CHAR + 10];
    virtual_read_inst(cpu_pc.rip, inst_str);
	
	// decode the run-time instruction operands
	inst_t inst;
    parse_instruction(inst_str, &inst);
	
	// get the function pointer or handler by the operator
	// update CPU and memory according the instrution
	inst.op(&(inst.src), &(inst.dst));
	
	// check timer interrupt from APIC
    if ((global_time % timer_period) == 0)
    {
        interrupt_stack_switching(0x81);
    }
}
