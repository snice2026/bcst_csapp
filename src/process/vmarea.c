
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "headers/process.h"
#include "header/interrupt.h"
#include "header/algorithm.h"
#include "header/address.h"


int allocate_physicalframe(pte4_t *pte);

static unsigned long construct_vma_node()
{
	vm_area_t *vma = KERNEL_malloc(sizeof(vm_area_t));
	vma->filepath[0] = '\0';
	vma->next = vma;
	vma->prev = vma;
	vma->vma_start = 0;
	vma->vma_end = 0;
	vma->vma_mode.read = 0;
	vma->vma_mode.write = 0;
	vma->vma_mode.execute = 0;
	vma->vma_mode.private = 0;
	
}

static int destruct_vma_node(unsigned long vma_addr)
{
	vm_area_t *vma = (vm_area_t*)vma_addr;
	KERNEL_free(vma);
}

static int is_null_vma_node(unsigned long vma_addr)
{
	vm_area_t *vma = (vm_area_t*)vma_addr;
	return vma == NULL;
}
static int compare_vma_nodes(unsigned long a, unsigned long b)
{
	vm_area_t *vma = (vm_area_t *)a;
	vm_area_t *vmb = (vm_area_t *)b;
	
	int same = (strcmp(vma->filepath, vmb->filepath) == 0);
	same = same && (vma->vma_start == vmb->vma_start);
	same = same && (vma->vma_end == vmb->vma_end);
	same = same && (vma->mode_value == vmb->mode_value);
	
	return same;
}

unsigned long get_prev_vma(unsigned long vma_addr)
{
	vm_area_t *vma = (vm_area_t *)vma_addr;
	if(vma != NULL)
	{
		return (unsigned long)(vma->prev);
	}
	return (unsigned long)NULL;
}

int set_prev_vma(unsigned long vma_addr, unsigned long vma_prev_addr)
{
	vm_area_t *vma = (vm_area_t *)vma_addr;
	
	if(vma != NULL)
	{
		vma->prev = (vm_area_t *)vma_prev_addr;
		return 1;
	}
	return 0;
}

unsigned long get_next_vma(unsigned long vma_addr)
{
	vm_area_t *vma = (vm_area_t *)vma_addr;
	if(vma != NULL)
	{
		return (unsigned long)(vma->next);
	}
	return (unsigned long)NULL;
}
int set_next_vma(unsigned long vma_addr, unsigned long vma_next_addr)
{
	if(vma != NULL)
	{
		vma->next = (vm_area_t *)vma_next_addr;
		return 1;
	}
	return 0;
}

static unsigned long get_vma_value(unsigned long vma_addr)
{
	return 0;
}

static int set_vma_value(unsigned long vma_addr, unsigned long vma_value)
{
	return 1;
}

static linkedlist_node_interface vma_list_interface = {
	.construct_node = construct_vma_node,
	.destruct_node = destruct_vma_node,
	.is_null_node = is_null_vma_node,
	.compare_nodes = compare_vma_nodes,
	.get_node_prev = get_prev_vma,
	.set_node_prev = set_prev_vma,
	.get_node_next = get_next_vma,
	.set_node_next = set_next_vma,
	.get_node_value = get_vma_value,
	.set_node_value = set_vma_value
};

static int can_vmas_merge(vm_area_t *prev, vm_area_t *next)
{
	assert(prev != NULL && next != NULL);
	assert(prev->vma_start < next->vma_start);
	assert(prev->vma_end < next->vma_end);
	
	//文件相同
	if(strcmp(prev->filepath, next->filepath) == 0 &&
		//并且读写权限相同
		prev->mode_value == next->mode_value &&
		//并且两个地址相邻
		prev->vma_end == next->vma_start)
	{
		return 1;		
	}
	
	return 0;
}

static void check_vm_areas(pcb_t *proc)
{
	assert(proc != NULL);
	vm_area_t *head = proc->mm.vma.head;
	vm_area_t *prev = head;
	vm_area_t *next = head->next;
	
	assert((prev->vma_start % PAGE_SIZE) == 0);
	assert((prev->vma_end % PAGE_SIZE) == 0);
	assert(prev->vma_start < prev->vma_end);
	assert(((prev->vma_end - prev->vma_start) % PAGE_SIZE) == 0);
	
	for(int i = 1; i < proc->mm.vma.count; ++i)
	{	//文件相同
		if(strcmp(prev->filepath == next->filepath) == 0 &&
			//并且读写权限相同
			prev->mode_value == next->mode_value)
		{	
			//它们就不应该相邻。否则，它们应该被合并
			assert(prev->vma_end < next->vma_start);
		}
		else
		{
			assert(prev->vma_end <= next->vma_start);
		}
	}
}

int vma_add_area(pcb_t *proc, vm_area_t *area)
{
#ifdef VMA_DEBUG
	check_vm_areas(proc);
#endif	

	//need to insert the node into sequence
	assert(proc != NULL)
	
	if(proc->mm.vma.count == 0)
	{
		linkedlist_internal_insert(&(proc->mm.vma),
		&vma_list_interface, area);
		return 1;
	}
	else
	{
		//search the node and insert behind
		vm_area_t *head = (vm_area_t *)proc->mm.vma.head;
		assert(area->vma_start != head->vma->start);
	
		//search for the correct vma
		vm_area_t *p = head;
		int count = proc->mm.vma.count;
		
		//note that vma should be SORTED
		for(int i = 0; i < count; i++)
		{
			if(area->vma_start < p->vma_start)
			{
				if(can_vmas_merge(area, p) == 1)
				{
					//we just enlarge a to vma
					//[vma], [a]
					//[a-------]
					p->start = area->vma_start;
					return 1;
				}
				else
				{
					linkedlist_internal_insert_before(&proc->mm, &vma_list_interface, p, area);
					return 1;
				}
			}
			p = p->next;
		}
		
		if(can_vmas_merge(p, area) == 1)
		{
			p->vma_end = area->vma_end;
			return 1;
		}
		else
		{
			linkedlist_internal_insert_before(&(proc->mm.vma), &vma_list_interface, p, area);
			return 1;
		}
	}
	
	return 0;
}

static pte4_t *create_pagetable(pte123_t *pt, unsigned long *vpns, int level)
{
	assert(pt != NULL);
	
	if(level == 4)
	{
		pte4_t *pte4 = (pte4_t *)(&pt[vpns[3]);
		return pte4;
	}
	
	pte123_t pte = pt[vpns[level - 1]];
	if(pte.present == 1)
	{
		//hit, no need to malloc for next level
		unsigned long pt_next = pte.paddr;
		return create_pagetable((pte123_t *)pt_next, vpns, level + 1);
	}
	else
	{
		pte123_t *table_next = KERNEL_malloc(PAGE_TABLE_ENTRY_NUM * sizeof(pte123_t));
		pte.present = 1;
		return create_pagetable(table_next, vpns, level + 1);
	}
	
	return NULL;
}

void setup_pagetable_from_vma(pcb_t *proc)
{
#ifdef VMA_DEBUG
	check_vm_areas(proc);
#endif
	
	assert(proc != NULL);

	if(proc->mm.pgd == NULL)
	{
		proc->mm.pgd = KERNEL_malloc(PAGE_TABLE_ENTRY_NUM * sizeof(pte123_t));
		
	}
	vm_area_t *a = (vm_area_t*)(proc->mm.vma.head);
	for(int i = 0; i < proc->mm.vma.count; ++i)
	{
		unsigned long readonly = (a->vma_mode.read == 1) && (a->vma_mode.write == 0);
		unsigned long page_num = (a->vma_end - a->vma_start) / PAGE_SIZE;
		for(int j = 0; j < page_num; ++j)
		{
			unsigned long vpn1234 = a->vma_start + j * PAGE_SIZE;
			assert((vpn1234 % PAGE_SIZE));
			
			address_t vaddr = {.address_value = vpn1234};
			unsigned long vpns[4] = {vaddr.vpn1, vaddr.vpn2, vaddr.vpn3, vaddr.vpn4};
			
			pte4_t *pte4 = create_pagetable(proc->mm.pgd, &vpns, 1);
			pte4.present = 1;
			pte4.readonly = readonly;
			
			allocate_physicalframe(pte4);
		}

	}

}

vm_area_t *search_vma_addr(pcb_t *p, unsigned long vaddr)
{
	assert(p != NULL);
	
	vm_area_t *a = (vm_area_t*)(p->mm.vma.head);
	
	for(size_t i = 0; i < p->mm.vma.count; i++)
	{
		if(a->vma_start <= vaddr && vaddr < a->vma_end)
		{
			return a;
		}
		a = a->next;
	}
	return NULL;
}