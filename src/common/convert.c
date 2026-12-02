
#include<stdio.h>
#include<stdlib.h>
#include<stdint.h>
#include<string.h>
#include<headers/common.h>

uint64_t string2uint(const char *str)
{
	return string2uint_range(str, 0, -1);
}

/*
										|---------
				   x		0~9 a~f		v 0~9 a~f |
			 ^(1) ---> (4) ---------> (5)---------
		  0 /  ^ \-------	
		   /   | |		  \
		  /    | | |----   \
		   1~9 | v v 0~9|   \space
state  (0)-----	>(2)----    -------> (6)
		  \    | ^
		  -\  0| |
			\  |/1~9
			 v(3)


if first char is '0' state 0 to 1
... 		  is between'1' and '9'	state 0 to 2
			  is '-' state 0 to 3
in state 1 if char is between '0' and '9' state to 2
...					is 'x' state to 4
					is 'space' state to 6
in state 2 if char is between '0' and '9' state to 2
					is 'space' state to 6
in state 3 if char is '0' state  to 1
		   if char is between '1' and '9' state to 2
in state 4 if char is between '0' and '9' or between 'a' and 'f' state to 5
in state 5 if char is between '0' and '9' or between 'a' and 'f' state to 5
...				   is 'space' state to 6
			
*/


// start: starting index inclusive
// end: ending index includsive
uint64_t string2uint_range(const char *str, int start, int end)
{
	end = (end == -1) ? strlen(str) - 1 : end;
	
	uint64_t uv = 0;
	int signed_bit = 0; //0 positive	-1 negative
	//DFA 
	int state = 0;
	
	for(int i = start; i <= end; ++i)
	{
		char c = str[i];
		
		if(0 == state)
		{
			if('0' == c)
			{
				state = 1;
				continue;
			}
			else if('1' <= c && c <= '9')
			{
				state = 2;
				uv = c - '0';
				continue;
			}
			else if('-' == c)
			{
				state = 3;
				signed_bit = 1;
				continue;
			}
			else if(' ' == c || '\t' == c || '\r' == c || '\n' == c)
			{
				//skip leading spaces
				state = 0;
				continue;
			}
			else
			{
				//afefdsgdfbf
				goto fail;
			}
		}
		else if(1 == state)
		{
			if('0' <= c && c <= '9')
			{
				state = 2;
				uv = uv * 10 + (c - '0');
				continue;
			}
			else if('x' == c)
			{
				state = 4;
				continue;
			}
			else if(' ' == c)
			{
				state = 6;
				continue;
			}
			else 
			{
				goto fail;
			}
		}
		else if(2 == state)
		{
			if('0' <= c && c <= '9')
			{
				state = 2;
				uint64_t pv = uv;
				uv = uv * 10 + (c - '0');
				//maybe overflow
				if(pv > uv)
				{
					printf("(uint64_t)%s overflow: cannot convert\n", str);
                    goto fail;
				}
				
				continue;
			}
			else if(' ' == c)
			{
				state = 6;
				continue;
			}
			else 
			{
				goto fail;
			}
		}
		else if(3 == state)
		{
			if('0' == c)
			{
				state = 1;
				continue;
			}
			else if('1' <= c && c <= '9')
			{
				state = 2;
				uv = c - '0';
				continue;
			}			
			else
			{
				//afefdsgdfbf
				goto fail;
			}
		}
		else if(4 == state)
		{
			if('0' <= c && c <= '9')
			{
				state = 5;
				uv = uv * 16 + (c - '0');
				continue;
			}
			else if('a' <= c && c <= 'f')
			{
				state = 5;
				uv = uv * 16 + (c - 'a' + 10);
				continue;
			}
			else if(' ' == c || '\t' == c || '\r' == c || '\n' == c)
			{
				//skip leading spaces
				state = 6;
				continue;
			}
			else
			{
				//afefdsgdfbf
				goto fail;
			}
		}
		else if(5 == state)
		{
			if('0' <= c && c <= '9')
			{
				state = 5;
				uint64_t pv = uv;
				uv = uv * 16 + c - '0';
				//maybe overflow
				if(pv > uv)
				{
					printf("(uint64_t)%s overflow: cannot convert\n", str);
                    goto fail;
				}
				continue;
			}
			else if('a' <= c && c <= 'f')
			{
				state = 5;
				uint64_t pv = uv;
				uv = uv * 16 + (c - 'a' + 10);
				//maybe overflow
				if(pv > uv)
				{
					printf("(uint64_t)%s overflow: cannot convert\n", str);
                    goto fail;
				}
				continue;
			}
			else if(' ' == c || '\t' == c || '\r' == c || '\n' == c)
			{
				//skip leading spaces
				state = 6;
				continue;
			}
			else
			{
				//afefdsgdfbf
				goto fail;
			}
		}
		else if(6 == state)
		{
			if(' ' == c)
			{
				state = 6;
				continue;
			}
			else
			{
				//afefdsgdfbf
				goto fail;
			}
		}
	}
	
	if(0 == signed_bit)
	{
		return uv;
	}
	else if(1 == signed_bit)
	{
		if((uv & 0x8000000000000000) != 0)
		{
			printf("(int64_t)<%s>:  signed overflow cannot be converted\n", str);
		}
		int64_t sv = -1 * (int64_t)uv;
		return sv;
	}
	
	
	
 fail:
    printf("type converter: <%s> cannot be converted to integer\n", str);
    exit(0);
}

uint32_t uint2float(uint32_t u)
{
	
	return 0;
}
