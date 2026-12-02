
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "headers/cpu.h"
#include "headers/memory.h"
#include "headers/interrupt.h"
#include "headers/process.h"


int KERNEL_free(void *ptr)
{
	unsigned long stack_lower_bound = 100;
	if(stack_lower_bound > (unsigned long)ptr)
	{
		//ptr points to the area in simulator's heap
		free(ptr);
		return 1;
	}
	//ptr points to previous stack
	return 0;
}