
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "headers/cpu.h"
#include "headers/memory.h"
#include "headers/common.h"
//#include "headers/algorithm.h"
//#include "headers/instruction.h"
#include "headers/interrupt.h"

typedef struct CORE_STRUCT
{
	union
	{
		unsigned long rip;
		unsigned int eip;
	};
	
	cpu_flags_t flags;
	
	cpu_reg_t reg;
}core_t;


typedef enum INST_OPERATOR
{
	INST_MOV,			//0
	INST_PUSH,			//1
	INST_POP,			//2
	INST_LEAVE,			//3
	INST_CALL,			//4
	INST_RET,			//5
	INST_ADD,			//6
	INST_SUB,			//7
	INST_CMP,			//8
	INST_JNE,			//9
	INST_JMP			//10
}op_t;

typedef enum OPERAND_TYPE
{
	EMPTY,				//0		
	IMM,				//1		$imm
	REG,				//2		ra
	MEM_IMM,			//3		Imm
	MEM_REG1,			//4		(ra)				寄存器间接寻址，地址 = ra
	MEM_IMM_REG1,		//5		Imm(rb)				基址 + 偏移，地址 = Imm + rb
	MEM_REG1_REG2,		//6		(rb,ri)				基址 + 变址，地址 = rb + ri
	MEM_IMM_REG1_REG2,	//7		Imm(rb,ri)			基址 + 变址 + 偏移，地址 = Imm + rb + ri
	MEM_REG2_SCAL,		//8		(,ri,s)				变址 × 比例，地址 = ri * s
	MEM_IMM_REG2_SCAL,	//9		Imm(,ri,s)			变址 × 比例 + 偏移，地址 = Imm + ri * s
	MEM_REG1_REG2_SCAL,	//10	(rb,ri,s)			基址 + 变址 × 比例，地址 = rb + ri * s
	MEM_IMM_REG1_REG2_SCAL,	//11 Imm(rb,ri,s)		基址 + 变址 × 比例 + 偏移，地址 = Imm + rb + ri * s	movq 8(%rax,%rcx,4), %rdx
}od_type_t;

typedef struct OPERAND_STRUCT
{
	od_type_t type; //IMM, REG, MEM
	unsigned long imm;	//immediate number
	unsigned long scal;	//scale number to register2
	unsigned long reg1;	//main register
	unsigned long reg2; //register2
}od_t;

typedef struct INST_STRUCT
{
	op_t op;
	od_t src;
	od_t dst;
}inst_t;

// define cpu core array to support core level parallelism
#define NUM_CORES 1
core_t cores[NUM_CORES];
// active core for current task
uint64_t ACTIVE_CORE;


extern void parse_operands(const char *str, od_t *od, core_t *cr);

/*
		 state
		|		|		|		|		|		|
		|(1)	|(2)	|(3)	|(4)	|(5)	|(6)
		|		|		|		|		|		|
		|op		|empty	|od1	|,		|od2	|empty
		|		|		|		|		|		|
		|
		
						od1 为 od_type_t的11种情况
						就是两种形式，一种没有括号，另一种是()

*/
static void parse_instrution(const char *str, inst_t *inst, core_t *cr)
{
	char op_str[64] = {0};
	int op_len = 0;
	char src_str[64] = {0};
	int src_len = 0;
	char dst_str[64] = {0};
	int dst_len = 0;
	
	char c;
	int count_parenthess = 0;
	int state = 0;
	
	
	for(int i = 0; i < strlen(str); ++i)
	{
		c = str[i];
		if(c == '(' || c == ')')
		{
			count_parenthess++;
		}
		if(state == 0 && c != ' ')
		{
			state = 1;
		}
		else if(state == 1 && c == ' ')
		{
			state = 2;
			continue;
		}
		else if(state == 2 && c != ' ')
		{
			state = 3;
		}
		else if(state == 3 && c == ',' && (0 == count_parenthess || 2 == count_parenthess))
		{
			state = 4;
			continue;
		}
		else if(state == 4 && c != ' ' && c != ',')
		{
			state = 5;
		}
		else if(state == 5 && c == ' ')
		{
			state = 6;
		}
		
		if(state == 1)
		{
			op_str[op_len++] = c;
		}
		else if(state == 3)
		{
			src_str[src_len++] = c;
		}
		else if(state == 5)
		{
			dst_str[dst_len++] = c;
		}
	}
	
	//opt_str src_str dst_str
	parse_operands(src_str, &(inst->src), cr);
	parse_operands(dst_str, &(inst->dst), cr);
	
	
	/*
		typedef enum INST_OPERATOR
	{
		INST_MOV,			//0
		INST_PUSH,			//1
		INST_POP,			//2
		INST_LEAVE,			//3
		INST_CALL,			//4
		INST_RET,			//5
		INST_ADD,			//6
		INST_SUB,			//7
		INST_CMP,			//8
		INST_JNE,			//9
		INST_JMP			//10
	}opt_t;
	*/
	if(strcmp(op_str, "mov") == 0 || strcmp(op_str, "movq") == 0)
	{
		inst->op = INST_MOV;
	}
	else if(strcmp(op_str, "push") == 0)
	{
		inst->op = INST_PUSH;
	}
	else if(strcmp(op_str, "pop") == 0)
	{
		inst->op = INST_POP;
	}
	else if(strcmp(op_str, "leave") == 0)
	{
		inst->op = INST_LEAVE;
	}	
	else if(strcmp(op_str, "call") == 0)
	{
		inst->op = INST_CALL;
	}	
	else if(strcmp(op_str, "ret") == 0)
	{
		inst->op = INST_RET;
	}	
	else if(strcmp(op_str, "add") == 0)
	{
		inst->op = INST_ADD;
	}	
	else if(strcmp(op_str, "sub") == 0)
	{
		inst->op = INST_SUB;
	}	
	else if(strcmp(op_str, "cmp") == 0)
	{
		inst->op = INST_CMP;
	}	
	else if(strcmp(op_str, "jne") == 0)
	{
		inst->op = INST_JNE;
	}
	else if(strcmp(op_str, "jmp") == 0)
	{
		inst->op = INST_JMP;
	}

	debug_printf(DEBUG_PARSEINST, "[%s (%d)] [%s (%d)] [%s (%d)] \n",
	op_str, inst->op, src_str, inst->src.type, dst_str, inst->dst.type);
}


// lookup table
static const char *reg_name_list[72] = {
    "%rax","%eax","%ax","%ah","%al",
    "%rbx","%ebx","%bx","%bh","%bl",
    "%rcx","%ecx","%cx","%ch","%cl",
    "%rdx","%edx","%dx","%dh","%dl",
    "%rsi","%esi","%si","%sih","%sil",
    "%rdi","%edi","%di","%dih","%dil",
    "%rbp","%ebp","%bp","%bph","%bpl",
    "%rsp","%esp","%sp","%sph","%spl",
    "%r8","%r8d","%r8w","%r8b",
    "%r9","%r9d","%r9w","%r9b",
    "%r10","%r10d","%r10w","%r10b",
    "%r11","%r11d","%r11w","%r11b",
    "%r12","%r12d","%r12w","%r12b",
    "%r13","%r13d","%r13w","%r13b",
    "%r14","%r14d","%r14w","%r14b",
    "%r15","%r15d","%r15w","%r15b",
};

static unsigned long reflect_register(const char *str, core_t *cr)
{
	// lookup table
    cpu_reg_t *reg = &(cr->reg);
    uint64_t reg_addr[72] = {
        (uint64_t)(uintptr_t)&(reg->rax),(uint64_t)(uintptr_t)&(reg->eax),(uint64_t)(uintptr_t)&(reg->ax),(uint64_t)(uintptr_t)&(reg->ah),(uint64_t)(uintptr_t)&(reg->al),
        (uint64_t)(uintptr_t)&(reg->rbx),(uint64_t)(uintptr_t)&(reg->ebx),(uint64_t)(uintptr_t)&(reg->bx),(uint64_t)(uintptr_t)&(reg->bh),(uint64_t)(uintptr_t)&(reg->bl),
        (uint64_t)(uintptr_t)&(reg->rcx),(uint64_t)(uintptr_t)&(reg->ecx),(uint64_t)(uintptr_t)&(reg->cx),(uint64_t)(uintptr_t)&(reg->ch),(uint64_t)(uintptr_t)&(reg->cl),
        (uint64_t)(uintptr_t)&(reg->rdx),(uint64_t)(uintptr_t)&(reg->edx),(uint64_t)(uintptr_t)&(reg->dx),(uint64_t)(uintptr_t)&(reg->dh),(uint64_t)(uintptr_t)&(reg->dl),
        (uint64_t)(unsigned long long)(uintptr_t)&(reg->rsi),(uint64_t)(unsigned long long)(uintptr_t)&(reg->esi),(uint64_t)(unsigned long long)(uintptr_t)&(reg->si),(uint64_t)(unsigned long long)(uintptr_t)&(reg->sih),(uint64_t)(uintptr_t)&(reg->sil),
        (uint64_t)(uintptr_t)&(reg->rdi),(uint64_t)(uintptr_t)&(reg->edi),(uint64_t)(uintptr_t)&(reg->di),(uint64_t)(uintptr_t)&(reg->dih),(uint64_t)(uintptr_t)&(reg->dil),
        (uint64_t)(uintptr_t)&(reg->rbp),(uint64_t)(uintptr_t)&(reg->ebp),(uint64_t)(uintptr_t)&(reg->bp),(uint64_t)(uintptr_t)&(reg->bph),(uint64_t)(uintptr_t)&(reg->bpl),
        (uint64_t)(uintptr_t)&(reg->rsp),(uint64_t)(uintptr_t)&(reg->esp),(uint64_t)(uintptr_t)&(reg->sp),(uint64_t)(uintptr_t)&(reg->sph),(uint64_t)(uintptr_t)&(reg->spl),
        (uint64_t)(uintptr_t)&(reg->r8),(uint64_t)(uintptr_t)&(reg->r8d),(uint64_t)(uintptr_t)&(reg->r8w),(uint64_t)(uintptr_t)&(reg->r8b),
        (uint64_t)(uintptr_t)&(reg->r9),(uint64_t)(uintptr_t)&(reg->r9d),(uint64_t)(uintptr_t)&(reg->r9w),(uint64_t)(uintptr_t)&(reg->r9b),
        (uint64_t)(uintptr_t)&(reg->r10),(uint64_t)(uintptr_t)&(reg->r10d),(uint64_t)(uintptr_t)&(reg->r10w),(uint64_t)(uintptr_t)&(reg->r10b),
        (uint64_t)(uintptr_t)&(reg->r11),(uint64_t)(uintptr_t)&(reg->r11d),(uint64_t)(uintptr_t)&(reg->r11w),(uint64_t)(uintptr_t)&(reg->r11b),
        (uint64_t)(uintptr_t)&(reg->r12),(uint64_t)(uintptr_t)&(reg->r12d),(uint64_t)(uintptr_t)&(reg->r12w),(uint64_t)(uintptr_t)&(reg->r12b),
        (uint64_t)(uintptr_t)&(reg->r13),(uint64_t)(uintptr_t)&(reg->r13d),(uint64_t)(uintptr_t)&(reg->r13w),(uint64_t)(uintptr_t)&(reg->r13b),
        (uint64_t)(uintptr_t)&(reg->r14),(uint64_t)(uintptr_t)&(reg->r14d),(uint64_t)(uintptr_t)&(reg->r14w),(uint64_t)(uintptr_t)&(reg->r14b),
        (uint64_t)(uintptr_t)&(reg->r15),(uint64_t)(uintptr_t)&(reg->r15d),(uint64_t)(uintptr_t)&(reg->r15w),(uint64_t)(uintptr_t)&(reg->r15b),
    };
	
	for(int i = 0; i < 72; ++i)
	{
		if(strcmp(str, reg_name_list[i]) == 0)
		{
			//I'm the index inside reg_name_list
			return reg_addr[i];
		}
	}
	printf("parse register %s error\n", str);
    exit(0);
}



//str: assembly code string, mov $rsp,$rbp
//od: pointer to the address to store the parsed operand
//cr: active core processor
void parse_operands(const char *str, od_t *od, core_t *cr)
{
	od->type = EMPTY;
	od->imm = 0;
	od->scal = 0;
	od->reg1 = 0;
	od->reg2 = 0;
	
	int str_len = strlen(str);
	if(str_len == 0)
	{
		//empty operand string
		return;
	}
	if(str[0] == '$')
	{
		//immediate number
		od->type = IMM;
		//try to parse the immediate  number
		od->imm = string2uint_range(str, 1, -1);
	}
	else if(str[0] == '%')
	{
		//register
		od->type = REG;
		od->reg1 = reflect_register(str, cr);
	}
	else 
	{
		//memory
		/*
		state
		|			 |				|			|			|		
		|(1)		 |(2)			|(3)		|(4)		|	
		|			 |				|			|			|		
		|%s			 |(%s			|,%s		|,%s		|	
		|			 |				|			|			|		
		|parenthese=0 parenthese=1  parenthese=1 parenthese=1
		 comma=0	  comma=0	    comma=1	 	 comma=2
		*/
		
		char imm[64] = {0};
		int imm_len = 0;
		char reg1[64] = {0};
		int reg1_len = 0;
		char reg2[64] = {0};		
		int reg2_len = 0;
		char scal[64] = {0};
		int scal_len = 0;
		
		int parenthese = 0; // ()
		int comma = 0;		// ,
		
		for(int i = 0; i < str_len; ++i)
		{
			char c = str[i];
			
			if(c == '(' || c == ')')
			{
				parenthese++;
				continue;
			}
			else if(c == ',')
			{
				comma++;
				continue;
			}
			else
			{
				//parse imm(reg1,reg2,scal)
				if(parenthese == 0)
				{
					// xxx
					imm[imm_len] = c;
					imm_len++;
					continue;
				}
				else if(parenthese == 1)
				{
					if(comma == 0)
					{
						//???(xxx
						// xxx(
						reg1[reg1_len] = c;
						reg1_len++;
						continue;
					}
					else if(comma == 1)
					{
						//???(,xxx
						//???(???,xxx
						//(,xxx
						//???(,xxx
						reg2[reg2_len] = c;
						reg2_len++;
						continue;
					}
					else if(comma == 2)
					{
						//(,???,xxx
						//???(,???,xxx
						//(???,???,xxx
						//???(???,???,xxx
						scal[scal_len] = c;
						scal_len++;
					}
				}
				
			}
			
		}
		//imm, reg1, reg2, scal
		if(imm_len > 0)
		{
			od->imm = string2uint(imm);
			if(parenthese == 0)
			{
				//imm
				od->type = MEM_IMM;
				return;
			}
		}
		if(scal_len > 0)
		{
			od->scal = string2uint(scal);
			if(od->scal != 1 && od->scal != 2 && od->scal != 4 && od->scal != 8)
			{
				printf("%s is not a legal scaler\n", scal);
                exit(0);
			}
		}
		if(reg1_len > 0)
		{
			od->reg1 = reflect_register(reg1, cr);
		}
		if(reg2_len > 0)
		{
			od->reg2 = reflect_register(reg2, cr);
		}
		
		 // set operand type
		 if(comma == 0)
		 {
			 if(imm_len > 0)
			 {
				 //Imm(rb)
				 od->type = MEM_IMM_REG1;
				 return;
			 }
			 else
			 {
				 //(ra)
				 od->type = MEM_REG1;
				 return;
			 }
		 }
		 else if(comma == 1) 
		 {
			 if(imm_len > 0)
			 {
				 //Imm(rb,ri)
				 od->type = MEM_IMM_REG1_REG2;
				 return;
			 }
			 else
			 {
				 //(rb,ri)
				 od->type = MEM_REG1_REG2;
				 return;
			 }
		 }
		 else if(comma == 2) 
		 {
			if(reg1_len > 0)
			{ 
				if(imm_len > 0)
				{
				//MEM_IMM_REG1_REG2_SCAL,	//11 Imm(rb,ri,s)		基址 + 变址 × 比例 + 偏移，地址 = Imm + rb + ri * s	movq 8(%rax,%rcx,4), %rdx
					 od->type = MEM_IMM_REG1_REG2_SCAL;
					 return;
				}
				else
				{
					//MEM_REG1_REG2_SCAL,	//10	(rb,ri,s)			基址 + 变址 × 比例，地址 = rb + ri * s
					 od->type = MEM_REG1_REG2_SCAL;
					 return;
				}
			}
			else
			{
				if(imm_len > 0)
				{
					//MEM_IMM_REG2_SCAL,	//9		Imm(,ri,s)			变址 × 比例 + 偏移，地址 = Imm + ri * s
					od->type = MEM_IMM_REG2_SCAL;
					return;
				}
				else
				{
					//MEM_REG2_SCAL,		//8		(,ri,s)				变址 × 比例，地址 = ri * s
					od->type = MEM_REG2_SCAL;
					return;
				}
			 
			}
		 }
	}
}

static inline void next_rip(core_t *cr)
{
	cr->rip = cr->rip + sizeof(char) * MAX_INSTRUCTION_CHAR;
}



void TestParsingOperand()
{

	ACTIVE_CORE = 0;
	core_t *acr = &cores[ACTIVE_CORE];
	char *str[] = 
	{
		"$0x1234",
		"%rax",
		"0xabcdef",
		"(%rsp)",
		"0xabcdef(%rsp)",
		"(%rsp,%rbx)",
		"0xabcdef(%rsp,%rbx)",
		"(,%rbx,8)",
		"0xabcdef(,%rbx,8)",
		"(%rsp,%rbx,8)",
		"0xabcdef(%rsp,%rbx,8)"
	};
	
	printf("rax %p\n", &(acr->reg.rax));
    printf("rsp %p\n", &(acr->reg.rsp));
    printf("rbx %p\n", &(acr->reg.rbx));
	
	int num = sizeof(str) / sizeof(str[0]);	
	
	for(int i = 0; i < num; ++i)
	{
		od_t od;
		parse_operands(str[i], &od, acr);
		
		printf("\n%s\n", str[i]);
		printf("od type:%d\n", od.type);
		printf("od imm:%lx\n", od.imm);
		printf("od reg1:%lx\n", od.reg1);
		printf("od reg2:%lx\n", od.reg2);
		printf("od scal:%lx\n", od.scal);
	}
}

