#ifndef _PROCESS_H
#define _PROCESS_H

typedef struct VIRTUAL_MEMORY_AREA_STRUCT
{
	struct VIRTUAL_MEMORY_AREA_STRUCT *prev;
	struct VIRTUAL_MEMORY_AREA_STRUCT *next;
	unsigned long vma_start;
	unsigned long vma_end;
	union
	{
		unsigned long mode_value;
		struct
		{
			unsigned long read:	1;
			unsigned long write: 1;
			unsigned long execute: 1;
			unsigned long private: 1;
		}vma_mode;
	};
	//actually we need inode here but we do not implement file system
	char filepath[128];
	//used for RBT indexing
	int rbt_color;
}vm_area_t;


typedef struct PROCESS_CONTROL_BLOCK_STRUCT
{
	unsigned long pid;
	
	struct
	{
		//page global directory
		//this value is what's in CR3 register right now
		union 
		{
			unsigned long pgd_paddr;
			pte123_t *pgd;
		};
		//virtual' memory area
		linkedlist_internal_t vma;
	}mm;
	kstack_t *kstack;
	
	context *context;
	struct PROCESS_CONTROL_BLOCK_STRUCT *prev;
	struct PROCESS_CONTROL_BLOCK_STRUCT *next;
}pcb_t;


void syscall_init();

pcb_t *get_current_pcb();

#endif
