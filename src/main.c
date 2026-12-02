#include<stdio.h>
#include<stdlib.h>
#include<stdint.h>
#include<string.h>
#include<headers/common.h>


static void TestString2Uint()
{	
	const char *nums[] = 
	{
		"0",
		"-0",
		"0x0",
		"1234",
		"0x1234",
		"0xabcdef",
		"-0xabcdef",
		"-1234",
		"2147483647",
		"-2147483647",
		"0x7fffffffffffffff",
		"0xffffffffffffffff"
	};
	
	printf("sizeof(nums[0]): %d, sizeof(nums):%d   sizeof(nums) / sizeof(nums[0]): %d\n", 	\
	sizeof(nums[0]), sizeof(nums), sizeof(nums) / sizeof(nums[0]));
	
	for(int i = 0; i < 12; ++i)
	{	
		printf("%s => %llx \n", nums[i], string2uint(nums[i]));
	}
}

void TestParsingOperand();

int main()
{
	//TestString2Uint();
	
	TestParsingOperand();
	
	
	return 0;
}



