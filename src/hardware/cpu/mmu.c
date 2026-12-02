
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


#define NUM_TLB_CACHE_LINE_PER_SET	4

typedef struct
{
	int valid;
	uint64_t tag;
	uint64_t ppn;
}tlb_cacheline_t;

typedef struct
{
	tlb_cacheline_t lines[NUM_TLB_CACHE_LINE_PER_SET];
}tlb_cacheset_t;

typedef struct
{
	tlb_cacheset_t sets[1 << TLB_CACHE_INDEX_LENGTH];
}tlb_cache_t;

static tlb_cache_t mmu_tlb;

static int read_tlb(uint64_t vaddr_value, uint64_t *paddr_value_ptr,
			int *free_tbl_line_index);
static int write_tlb(uint64_t vaddr_value, uint64_t paddr_value, 
			int free_tlb_line_index);

static uint64_t page_walk(uint64_t vaddr_value, int write_request);
static void page_fault_handle(pte4_t *pte, address_t vaddr);

// swap in/out
int swap_in(uint64_t saddr, uint64_t ppn);
int swap_out(uint64_t saddr, uint64_t ppn);

// vaddr - the virutal address to be translated into physical address
// write_request - if this translation is caused by write request
uint64_t va2pa(uint64_t vaddr, uint64_t write_request)
{
#ifdef USE_NAVIE_VA2PA
	return vaddr % PHYSICAL_MEMORY_SPACE;
#endif	
	uint64_t paddr = 0;
	
#if defined(USE_TLB_HARDWARE) && defined(USE_PAGETABLE_VA2PA)
	int free_tlb_line_index = -1;
	int tbl_hit = read_tlb(vaddr, &paddr, &free_tbl_line_index);
	
	//TODO: add flag to read tlb failed
	if(tlb_hit)
	{
		return paddr;
	}
#endif

#ifdef USE_PAGETABLE_VA2PA
	//assume that page_walk is consuming much time
	paddr = page_walk(vaddr, write_request);
#endif

#if defined(USE_TLB_HARDWARE) && defined(USE_PAGETABLE_VA2PA)
		
	if(paddr != 0)
	{
		if(write_tlb(vaddr, paddr, free_tbl_line_index) == 1)
		{
			
			return paddr;
		}
	}
#endif 

	return paddr;

}

#if defined(USE_TLB_HARDWARE) && defined(USE_PAGETABLE_VA2PA)
void flush_tlb()
{
	memset(&mmu_tlb, 0, sizeof(tlb_cache_t));
}

static int read_tlb(uint64_t vaddr_value, uint64_t *paddr_value_ptr,
			int *free_tlb_line_index)
{
	address_t vaddr = {
		.address_value = vaddr_value
	};
	
	tlb_cacheset_t *set = &mmu_tlb.sets[vaddr.tlbi];
	*free_tlb_line_index = -1;
	
	for(int i = 0; i < NUM_TLB_CACHE_LINE_PER_SET; ++i)
	{
		tlb_cacheline_t *line = &set->lines[i];
		
		if(0 == line->valid)
		{
			*free_tlb_line_index = i;
		}
		if(vaddr.tlbt == line->tag && 1 == line->valid)
		{
			//TLB read hit
			*paddr_value_ptr = line->ppn << TLB_CACHE_OFFSET_LENGTH + vaddr.tlbo;
			return 1;
		}
	}
	
	//TLB read miss
	*paddr_value_ptr = NULL;
	return 0;
}

static int write_tlb(uint64_t vaddr_value, uint64_t paddr_value, 
			int free_tlb_line_index)
{
	address_t vaddr = {
		.address_value = vaddr_value
	};
	
	address_t paddr = {
		.address_value = paddr_value
	};
	
	tlb_cacheset_t *set = &mmu_tlb.sets[vaddr.tlbi];
	if(0 <= free_tlb_line_index && free_tlb_line_index < NUM_TLB_CACHE_LINE_PER_SET)
	{
		tlb_cacheset_t *line = &set->lines[free_tbl_line_index];
		line->valid = 1;
		line->ppn = paddr.ppn;
		line->tag = vaddr.tlbt;
		
		return 1;
	}
	
	//no free TLB cache line, select one RANDOM victim
	int random_victim_index = random() % NUM_TLB_CACHE_LINE_PER_SET;
	
	tlb_cacheset_t *line = &set->lines[random_victim_index];
	
	line->valid = 1;
	line->ppn = paddr.ppn;
	line->tag = vaddr.tlbt;
	
	return 1;	
}
#endif


#ifdef USE_PAGETABLE_VA2PA
/*
		|-----------------------|											再通过PT8+vpn4
		|vpn1|vpn2|vpn3|vpn4|vpo|											找到PA16
va		|-----------------------|											|-------|	
														再通过PMD5+vpn3		|	 	|			再通过PA16+vpo
														找到PT8				|-------|			找到物理页表项	
								再通过PUD3+vpn2			|-------|			|PA的ppn|			|-------|-
			再通过PGD1+vpn1		找到PMD5				|		|			|-------|			|	 	||
			找到PUD3			|--------|				|-------|		 						|		||---> 4K
								|	 	 |				|PT的ppn|								|	 	||
CR找到		|--------|			|------- |				|-------|							PA16|-------|-
PGD的页号	|	 	 |			|PMD的ppn|		 												|vpo 	|
PGD1		|--------|			|------- |														|		|
			|PUD的ppn|		 	 ...			 			...			 		...				|	 	|
			|--------|		 																	|-------|
			  ...			PUD3|--------|			PMD5|--------|		PT8	|--------|			
	  	PGD1|--------|			|	 	 |				|	 	 |			|	 	 |
			|... 	 |			|--------|				|--------|			|--------|
			|--------|			|PMD的ppn|				|PT的ppn |			|PA的ppn |
			|PUD的ppn|			|--------|				|--------|			|--------|
			|--------|
				...					...						...					...					...
				PGD					PUD						PMD					PT				  	PA

	//input virtual address
	//output physical address
*/
static uint64_t page_walk(uint64_t vaddr_value, int write_request)
{
	//parse address
	address_t vaddr = {
		.vaddr_value = vaddr_value
	};
	int vpns[4] = {
		vaddr.vpn1,
		vaddr.vpn2,
		vaddr.vpn3,
		vaddr.vpn4
	};
	int vpo = vaddr.vpo;
	
	int page_table_size = PAGE_TABLE_ENTRY_NUM * sizeof(pte123_t);
	
	pte123_t *pgd = (pte123_t *)cpu_controls.cr3;
	assert(pgd != NULL);
	assert(sizeof(pte123_t) == sizeof(pte4_t));
	assert(page_table_size == (1 << 12));
	
	int level = 0;
	pte123_t *tab = pgd;
	while(level < 3)
	{
		int vpn = vpns[level];
		if(tab[vpn].present != 1)
		{
			printf("MMU (%1x): level %d page fault: [%x].present == 0\n", vaddr_value, level, tab[vpn].present);
			goto RAISE_PAGE_FAULT;
		}
		
		tab = (pte123_t *)((uint64_t)(tab[vpn].paddr));
		level += 1;
	}

	pte4_t *pte = &((pte4_t *)tab)[vaddr.vpn4];
	if(1 == pte->present)
	{
		
		address_t paddr = {
			.ppn = pte->ppn,
			.ppo = vpo
		};
		
		if(pte->readonly == 1 && write_request)
		{
			printf(REDSTR("Protection Fault\n"));
			goto RAISE_PAGE_FAULT;
		}
		
		return paddr.paddr_value;
	}
	else
	{
		printf(REDSTR("MMU (%1x): level 4 page fault: [%x].present == 0\n"), vaddr_value, vaddr.vpn4);
		//page table entry not exists
#ifdef DEBUG_PAGE_WALK
		printf(REDSTR("page_walk level 4: [%x].present == 0\n"), vaddr_value, vaddr.vpn1);
#endif	
		//search paddr from main memory and disk
		//TODO: raise exception 14(0x0e) (page fault) here
		//switch privilege from user mode (ring 3) to kernel mode (ring 0)
		page_fault_handle(pte, vaddr);
	}
	
RAISE_PAGE_FAULT:
	mmu_vaddr_pagefault = vaddr.vaddr_value;

	interrupt_stack_switch(0x0e);
	return 0;
}


//for each pagable (swappable) physical page
//create one reversed mapping
pd_t page_map[MAX_NUM_PHYSICAL_PAGE];

static void page_fault_handle(pte4_t *pte, address_t vaddr)
{
	//select a victim to be evicted physical page to swap to disk
	assert(pte->present == 0);
	
	//this is the selected ppn for vaddr
	int ppn = -1;
	int lru_ppn = -1;
	int lru_time = -1;
	
	pte4_t *victim = NULL;
	
	//深入理解计算机系统23 内存 Page Fault 
	//1. try to request one free physical page from DRAM
	//kernel's responsibility
	for(int i = 0; i < MAX_NUM_PHYSICAL_PAGE; ++i)
	{
		if(0 == page_map[i].allocated)
		{
			printf("PageFault: use free ppn %d\n", i);
			//found i as free ppn;
			
			ppn = i;
			page_map[ppn].allocated = 1;	//allocated for vaddr
			page_map[ppn].dirty = 0;	//allocated as clean
			page_map[ppn].time = 0;	//least resently used physical page
			page_map[ppn].pte4 = pte;
			
			pte->present = 1;
			pte->dirty = 0;
			pte->ppn = ppn;
			
			return;
		}
	}
	
	//深入理解计算机系统25 内存 实现反向映射与交换空间
	//2. no free physical page : select one clean page(LRU) and overwrite
	//in this case, there is no DRAM DISK transaction
	lru_ppn = -1;
	lru_time = -1;
	for(int i = 0; i < MAX_NUM_PHYSICAL_PAGE; ++i)
	{
		if(page_map[i].dirty == 0 && lru_time < page_map[i].time)
		{
			lru_time = page_map[i].time;
			lru_ppn = i;
		}
	}
	if(lru_ppn != -1 && lru_ppn < MAX_NUM_PHYSICAL_PAGE)
	{
		ppn = lru_ppn;
		
		//reversed mapping
		victim = page_map[ppn].pte4;
		victim->pte_value = 0;
		victim->present = 0;
		victim->saddr = page_map[ppn].saddr;
		
		//load page from disk to physical memory
		swap_in(pte->saddr, ppn);
		
		pte->pte_value = 0;
		pte->present = 1;
		pte->ppn = ppn;
		pte->dirty = 0;
		
		
		page_map[ppn].allocated = 1;
		page_map[ppn].time = 0;
		page_map[ppn].dirty = 0;
		page_map[ppn].pte4 = pte;
		page_map[ppn].saddr = pte->saddr;
		
		return;
		
	}
	
	//3.neither free nor clean page: select one victim 
	lru_ppn = -1;
	lru_time = -1;
	for(int i = 0; i < MAX_NUM_PHYSICAL_PAGE; ++i)
	{
		if(lru_time < page_map[i].time)
		{
			lru_time = page_map[i].time;
			lru_ppn = i;
		}
	}
	
	assert(0 <= lru_ppn && lru_ppn < MAX_NUM_PHYSICAL_PAGE);
	
	{
		ppn = lru_ppn;	
				
		//write back
		swap_out(page_map[ppn].saddr, ppn);
		
		//reversed mapping
		victim = page_map[ppn].pte4;
		
		victim->pte_value = 0;
		victim->present = 0;
		victim->saddr = page_map[ppn].saddr;
		
		//load page from disk to physical memory
		swap_in(pte->saddr, ppn);
		
		pte->pte_value = 0;
		pte->present = 1;
		pte->ppn = ppn;
		pte->dirty = 0;
		
		
		page_map[ppn].allocated = 1;
		page_map[ppn].time = 0;
		page_map[ppn].dirty = 0;
		page_map[ppn].pte4 = pte;
		page_map[ppn].saddr = pte->saddr;
		
				
	}
}
#endif

