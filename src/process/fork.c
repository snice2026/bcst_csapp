
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "headers/cpu.h"
#include "headers/memory.h"
#include "headers/process.h"
#include "header/interrupt.h"
#include "header/syscall.h"
#include "header/algorithm.h"
#include "header/address.h"


//from page fault
int copy_physicalframe(pte4_t *child_pte, unsigned long parnet_ppn);
int enough_frames(int request_num);
void map_pte4(pte4_t *pte, unsigned long ppn);

static pcb_t *fork_naive_copy(pcb_t *parent_pcb);
static pcb_t *fork_cow(pcb_t *parent_pcb);

unsigned long syscall_fork()
{
	pcb_t *parent = get_current_pcb();
	pcb_t *child = NULL;
	
#if defined(USE_FORK_NATIVE_COPY)
	child = fork_naive_copy(parent);
#elif defined(USE_FORK_COW)
	child = fork_cow(parent);
#endif

	if(child == NULL)
	{
		return 0;
	}
	
	return 1;
}

static unsigned long get_newpid()
{
	//find the max pid of current processes
	pcb_t *p = get_current_pcb();
	pcb_t *x = p;
	unsigned long max_pid = p->pid;
	
	while(x->next != p)
	{
		max_pid = max_pid < x->pid ? x->pid : max_pid;
		x = x->next;
	}
	return max_pid + 1;

}

void update_userframe_returnvalue(pcb_t *p, unsigned long retval)
{
	p->context.regs.rax = retval;
	unsigned long uf_vaddr = (unsigned long)p->kstack + KERNEL_STACK_SIZE;
	
	userframe_t *uf = (userframe_t *)uf_vaddr;
	uf->regs.rax = retval; 
}	

static void copy_vmareas(pcb_t *src, pcb_t *dst)
{
#ifdef USE_FORK_COW
	assert(src != NULL && dst != NULL);
	
	dst>mm.vma.head = 0;
	dst->mm.vma.count = 0;
	dst->mm.vma.update_head = src->mm.vma.update_head;
	
	if(src->mm.vma.count == 0)
	{
		return;
	}	
	
	vm_area_t *src_vma = (vm_area_t *)src->mm.vma.head;
	for(int i = 0; i < src->mm.vma.count; ++i)
	{
		vm_area_t *dst_vma = KERNEL_malloc(sizeof(vm_area_t));
		dst_vma->vma_start = src_vma->vma_start;
		dst_vma->vma_end = src_vma->vma_end;
		dst_vma->mode_value = src_vma->mode_value;
		stpcpy(dst_vma-filepath, src_vma->filepath);
		dst_vma->rbt_color = src_vma->rbt_color;
		
		//update the shared bit in vma mode
		src_vma->vma_mode.private = 0;
		dst_vma->vma_mode.private = 0;
		
		//add the new virtual memory area to child process
		vma_add_area(dst, dst_vma);
		
		//move to next vma in parent
		src_vma = src_vma->next;
	}
	
	assert(dst->mm.vma.count == src->mm.vma.count);
#endif	
}

unsigned long syscall_fork()
{
	pcb_t *parent = get_current_pcb();
	
	pcb_t *child_pcb = KERNEL_malloc(sizeof(pcb_t));
	
	memcpy(child_pcb, parent_pcb, sizeof(pcb_t));
	
	child_pcb->pid get_newpid();
	
	//parent_pcb->mm.pgd;
	
	//aligned_alloc stack should be aligned
	//kstack_t *child_kstack = KERNEL_malloc(sizeof(kstack_t));
	kstack_t *child_kstack = aligned_alloc(KERNEL_STACK_SIZE, KERNEL_STACK_SIZE);
	memcpy(child_kstack, (kstack_t *)parent_pcb->kstack, sizeof(kstack_t));
	child_pcb->kstack = child_kstack;
	child_kstack->threadinfo.pcb = child_pcb;
	
	child_pcb->context.regs.rsp = (unsigned long)child_kstack + KERNEL_STACK_SIZE -
									sizeof(trapframe_t) - sizeof(userframe_t);
	
	
	parent_pcb->next->prev = child_pcb;
	child_pcb->next = parent_pcb->next->prev;
	parent_pcb->next = child_pcb;
	child_pcb->prev = parent_pcb;
	
	
	update_userframe_returnvalue(parent_pcb, child_pcb->pid);
	update_userframe_returnvalue(child_pcb, 0);
	
	return 0;
}

unsigned long syscall_fork()
{
	pcb_t *parent = get_current_pcb();
	pcb_t *child = NULL;
	
	
#if defined(USE_FORK_NATIVE_COPY)
	child = fork_naive_copy(parent);
#elif defined(USE_FORK_COW)
	child = fork_cow(parent);
	
#endif

	if(child == NULL)
	{
		return 0;
	}
	return 1;
}

static pte123_t *copy_pagetable(pte123_t *src, int level)
{
	pte123_t*dst = KERNEL_malloc(sizeof(pte123_t) * PAGE_TABLE_ENTRY_NUM);
	memcpy(dst, src, sizeof(pte123_t)*PAGE_TABLE_ENTRY_NUM);

	if(level == 4)
	{	
#ifdef	USE_FORK_COW
		//copy on write
		//set all pte4 to be read only
		for(int j = 0; j < PAGE_TABLE_ENTRY_NUM; ++j)
		{
			if(dst[j].present == 1)
			{
				pte4_t *pte = (pte4_t *)&dst[j];
				
				pte->readonly = 1;
				(&src[i])->readonly = 1;
				
				unsigned long ppn = (unsigned long)(((pte4_t *)&src[j])->ppn);
				map_pte4((pte4_t *)&dst[j], ppn);
			}
			
		}
#endif
		return dst;
	}
	
	for(int i; i < PAGE_TABLE_ENTRY_NUM; ++i)
	{
		if(src[i].present == 1)
		{
			pte123_t *src_next = (pte123_t *)(unsigned long)(src[i].paddr)
			dst[i].paddr = (unsigned long)copy_pagetable(src_next, level + 1);
		}
	}
}


static pcb_t *copy_pcb(pcb_t *parent_pcb)
{

	pcb_t *child_pcb = KERNEL_malloc(sizeof(pcb_t));
	if(child_pcb == NULL)
	{
		return NULL;
	}
	
	memcpy(child_pcb, parent_pcb, sizeof(pcb_t));
	
	//update child PID
	child_pcb->pid = get_newpid();
	
	kstack_t *child_kstack = aligned_alloc(KERNEL_STACK_SIZE, KERNEL_STACK_SIZE);
	memcpy(child_kstack, (kstack_t *)parent_pcb->kstack, sizeof(kstack_t));
	child_pcb->kstack = child_kstack;
	child_kstack->threadinfo.pcb = child_pcb;
	
	child_pcb->context.regs.rsp = (unsigned long)child_kstack + KERNEL_STACK_SIZE - sizeof(trapframe_t) - sizeof(userframe_t);

	if(parent_pcb-prev == parent_pcb)
	{
		assert(parent_pcb->next == parent_pcb);
		parent_pcb-prev = child_pcb;
	}
	parent_pcb-next = child_pcb;
	child_pcb-prev = parent_pcb;
	
	
	//call once return twice
	update_userframe_returnvalue(parent_pcb, child_pcb->pid);
	update_userframe_returnvalue(child_pcb, 0);
	
	//copy the entries page table of parent
	child_pcb->mm.pgd = copy_pagetable(parent_pcb->mm.pgd, 1); 
	
	//copy virtual memory areas
	copy_vmareas(parent_pcb, child_pcb);
	
#if defined(USE_TLB_HARDWARE) && defined(USE_PAGETABLE_VA2PA)
	flush_tlb();
#endif

	return child_pcb;
}

static pcb_t *fork_naive_copy(pcb_t *parent_pcb)
{
	pcb_t *child_pcb = copy_pcb(parent_pcb);
	assert(child_pcb != NULL);

	copy_userframes(parent_pcb->mm.pgd, child_pcb->mm.pgd, 1);
	assert(compare_pagetables(child_pcb->mm.pgd, parent_pcb->mm.pgd, 1) ==1);
	
	return child_pcb;
}

static pcb_t *fork_cow(pcb_t *parent_pcb)
{
	pcb_t *child_pcb = copy_pcb(parent_pcb);
	assert(child_pcb != NULL);

	return child_pcb;
}





