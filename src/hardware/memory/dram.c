
#include<stdio.h>
#include<stdlib.h>
#include<stdint.h>
#include<string.h>
#include "headers/memory.h"
#include "headers/common.h"
#include "headers/address.h"


uint64_t cpu_read64bit_dram(uint64_t paddr)
{
#ifdef	DEBUG_ENABLE_SRAM_CACHE
	uint64_t val = 0;
	
	for(int i = 0; i < 8; ++i)
	{
		val += (sram_cache_read(paddr + i) << (i * 8));
	}
	return val;
	
#elif	
	// read from DRAM directly
    // little-endian
	val += ((uint64_t)pm[paddr + 0]) << 0;
	val += ((uint64_t)pm[paddr + 1]) << 8;
	val += ((uint64_t)pm[paddr + 2]) << 16;
	val += ((uint64_t)pm[paddr + 3]) << 24;
	val += ((uint64_t)pm[paddr + 4]) << 32;
	val += ((uint64_t)pm[paddr + 5]) << 40;
	val += ((uint64_t)pm[paddr + 6]) << 48;
	val += ((uint64_t)pm[paddr + 7]) << 56;
	
	return val;
#endif	
}


void cpu_write64bit_dram(uint64_t paddr, uint64_t data, core_t *cr)
{
	if(1 == DEBUG_ENABLE_SRAM_CACHE)
	{
		//try to write uint64_t to SRAM cache
		//little-endian
		for(int i = 0; i < 8; ++i)
		{
			sram_cache_write(paddr + i, (data >> (i * 8)) & 0xff);
		}
	}
	else
	{
	// write to DRAM directly
    // little-endian
	pm[paddr + 0] = (data >> 0) & 0xff;
	pm[paddr + 1] = (data >> 8) & 0xff;
	pm[paddr + 2] = (data >> 16) & 0xff;
	pm[paddr + 3] = (data >> 24) & 0xff;
	pm[paddr + 4] = (data >> 32) & 0xff;
	pm[paddr + 5] = (data >> 40) & 0xff;
	pm[paddr + 6] = (data >> 48) & 0xff;
	pm[paddr + 7] = (data >> 56) & 0xff;
	}
}	

void cpu_readinst_dram(uint64_t paddr, const char *str)
{
	for(int i = 0; i < MAX_INSTRUCTION_CHAR; ++i)
	{
		str[i] = (char)pm[paddr + i];
	}
}

void cpu_writeinst_dram(uint64_t paddr, const char *str)
{
	int len = strlen(str);
	assert(len < MAX_INSTRUCTION_CHAR);
	
	for(int i = 0; i < MAX_INSTRUCTION_CHAR; ++i)
	{
		if(i < len)
		{
			pm[paddr + i] = (unsigned char)str[i];
		}
		else
		{
			//str is empty
			pm[paddr + i] = 0;
		}
	}
}

void bus_read_cacheline(uint64_t paddr, uint8_t *block))
{
	uint64_t dram_base = ((paddr >> SRAM_CACHE_OFFSET_LENGTH) << SRAM_CACHE_OFFSET_LENGTH)
	
	for(int i = 0; i < (1 << SRAM_CACHE_OFFSET_LENGTH); ++i)
	{
		block[i] = pm[dram_base + i];
	}
}

void bus_write_cacheline(uint64_t paddr, uint8_t *block)
{
	uint64_t dram_base = ((paddr >> SRAM_CACHE_OFFSET_LENGTH) << SRAM_CACHE_OFFSET_LENGTH);

	for(int i = 0; i < (1 << SRAM_CACHE_OFFSET_LENGTH); ++i)
	{
		pm[dram_base + i] = block[i];
	}
}
