
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "headers/cpu.h"
#include "headers/memory.h"
#include "header/interrupt.h"
#include "headers/process.h"



int swap_in(unsigned long saddr, unsigned long ppn);
int swap_out(unsigned long saddr, unsigned long ppn);

typedef struct 
{
	int allocated;
	int dirty;
	int time;
	
	pte4_t *pte4;	// the reversed mapping with mapping to disk
	unsigned long saddr;	//binding the reversed mapping with mapping to disk
}pd_t;



static pd_t page_map[MAX_NUM_PHYSICAL_PAGE];

static pte4_t *get_entry4(pte123_t *pte, address_t *vaddr)
{
	
}

#define	MAX_REVERSED_MAPPING_NUMBER (4)

typedef struct
{

	pte4_t *mapping[MAX_REVERSED_MAPPING_NUMBER];
	
	unsigned long reversed_counter;
	
	unsigned long saddr;

}pd_t;




void pagemap_update_time(unsigned long ppn)
{
	assert(0 < ppn && ppn < MAX_NUM_PHYSICAL_PAGE);
	assert(page_map[ppn].allocated == 1);
	assert(page_map[ppn].pte4->present == 1);
	for(int i = 0; i < MAX_NUM_PHYSICAL_PAGE; ++i)
	{
		page_map[i].time += 1;
	}
	page_map[ppn].time = 0;
}

void pagemap_dirty(unsigned long ppn)
{
	assert(0 < ppn && ppn < MAX_NUM_PHYSICAL_PAGE);
	assert(page_map[ppn].allocated == 1);
	assert(page_map[ppn].pte4->present == 1);
	page_map[ppn].dirty = 1;
	page_map[ppn].pte4->dirty = 1;
}

void set_pagemap_swapaddr(unsigned long ppn, unsigned long swap_address)
{
	assert(0 < ppn && ppn < MAX_NUM_PHYSICAL_PAGE);
	page_map[ppn].saddr = swap_address;
}

void map_pte4(pte4_t *pte, unsigned long ppn)
{
	assert(page_map[ppn].dirty == 0);
	assert(page_map[ppn].reversed_counter < MAX_REVERSED_MAPPING_NUMBER);
	
	page_map[ppn].saddr = pte->saddr;
	
	pte->present = 1;
	pte->ppn = ppn;
	pte->dirty = 0;
	
	page_map[ppn].allocated = 1;	//allocated for vaddr
//	page_map[ppn].dirty = 0;		//allocated as clean
	page_map[ppn].time = 0;			//most recently used physical page
	
	int success = 0;
	for(int i = 0; i < MAX_REVERSED_MAPPING_NUMBER; ++i)
	{
		if(page_map[ppn].mapping[i] == NULL)
		{			
			page_map[ppn].mapping[i] = pte;
			success = 1;
			break;				
		}
		
	}
	assert(success == 1);
	page_map[ppn].reversed_counter += 1;
}

void unmap_pte4(unsigned long ppn)
{
	assert(0 < ppn && ppn < MAX_NUM_PHYSICAL_PAGE);
	assert(page_map[ppn].allocated == 1);
	pte4_t *pte = page_map[ppn].pte4;
	assert(pte->present == 1);
	
	pte->pte_value = 0;
	pte->present = 0;
	//In this case, page_map[ppn] would be mapped by other page table 
	//Previously, this is use to store the swap address 
	//Now we need to move the swap address to the page table 
	pte.saddr = page_map[ppn].saddr;
}

static void copy_on_write(pte4_t *pte)
{
	//pte: the corresponding pte of COW vaddr
	assert(pte->present == 1);
	assert(pte->readonly == 1);
	
	printf(BLUESTR("\tCopy-on-Write\n"));
	
	//Get the old ppn, this ppn should be mapped by multiple process
	unsigned long old_ppn = (unsigned long)pte->ppn;
	assert(page_map[old_ppn].reversed_counter > 1);
	
	//Update the left mappings
	pte4_t *remaining[MAX_REVERSED_MAPPING_NUMBER];
	int remaining_count = 0;
	for(int i = 0; i < MAX_REVERSED_MAPPING_NUMBER; ++i)
	{
		pte4_t *t = page_map[old_ppn].mapping[i];
		if(t != pte && t != NULL)
		{
			remaining[i] = t;
			remaining_count += 1;
		}
		else 
		{
			remaining[i] = NULL;
		}
	}

	//remove all remaining from old ppn
	unmapall_pte4(old_ppn);
	
	//reinsert and update r/w mode
	for(int i = 0; i < MAX_REVERSED_MAPPING_NUMBER; ++I)
	{
		if(remaining[i] != NULL)
		{
			assert(remaining[i]->readonly == 1);
			map_pte4(remaining[i], old_ppn);
			if(remaining_count == 1)
			{
				/*
					if only one pte is left, set it to read/write
					this is the case: old mappings = [parent, child]
					both are read only, the new mappings are [parent]
					[child], both are read/write.
				*/
				remaining[i]->readonly = 0;
			}
		}
		
	}
	
	//allocate new physical frame for the PTE
	//Copy data in physical frame
	int success = copy_physicalframe(pte, old_ppn);
	pte->readonly = 0;
	assert(success == 1);
	assert(pte->present == 1);
	unsigned long new_ppn = (unsigned long)pte->ppn;
	assert(new_ppn != old_ppn);
	
	printf(BLUESTR("\tPTE<%p> remove from frame[%ld] new frame[%ld] was allocated\n"), 
	pte, old_ppn, new_ppn);
}

int allocate_physicalframe(pte4_t *pte)
{
	for(int i = 0; i < MAX_NUM_PHYSICAL_PAGE; ++i)
	{
		if(page_map[i].allocated == 0)
		{
			//found i as free ppn
			map_pte4(pte, i);
			return 1;
		}
	}
	
	return 0;
}

void  fix_pagefault()
{
	//get page table directory from rsp
	pcb_t *pcb = get_current_pcb();
	
	//same as what is stored in CR3 register exactly
	pte123_t *pgd = pcb->mm.pgd;
	
	//get fault address from MMU register
	address_t vaddr = {.address_value = mmu_vaddr_pagefault};
	
	//get  the level 4 page table entry
	pte4_t  *pte = (pte4_t *)get_pagetableentry(pgd, &vaddr, 4, 1);
	
#ifdef USE_FORK_COW
	//check read/write in vma
	vm_area_t *area = search_vma_addr(pcb, vaddr.vaddr_value);
	if(NULL == area)
	{
		//not in area
		assert(0);
	}
	else
	{
		//found in area
		if(pte->readonly == 1 && area->vma_mode.write == 1)
		{
			copy_on_write(pte);
		}
		else
		{
			assert(0);
		}
		
		return;
	}
#endif

	
	
}

int copy_physicalframe(pte4_t *child_pte, unsigned long parent_ppn)
{
	assert(0 <= parent_ppn && parent_ppn < MAX_REVERSED_MAPPING_NUMBER);
	if(allocate_physicalframe(child_pte) == 1)
	{
		unsigned long ppn = child_pte->ppn;
		memcpy(&pm[ppn << PHYSICAL_PAGE_OFFSET_LENGTH],
			&pm[parent_ppn << PHYSICAL_PAGE_OFFSET_LENGTH], PAGE_SIZE);
		
	}
	// TODO && ATTENTION !! In real world, we may evict victim to provide enough space for new child frame
	// But in our case, parent_ppn may be evicted. This is bad.
	// So we should fail the fork
	return 1;
}

int enough_frames(int request_num)
{
	int free_num = 0;
	for(int i = 0; i < MAX_REVERSED_MAPPING_NUMBER; ++i)
	{
		
	}
}
