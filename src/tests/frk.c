#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>

int main()
{
	long long pid = 0;
		
	pid = fork();
	if(pid = 0)
	{
		//this is a child process
		while(1)
		printf("child\n");
	}
	else
	{
		//this is a parent process
		while(1)
		printf("parent\n");
	}
	
}