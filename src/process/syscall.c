




void syscall_init()
{
	syscall_table[01].handler = write_handler;
	syscall_table[39].handler = getpid_handler;
	syscall_table[57].handler = fork_handler;
	syscall_table[59].handler = execve_handler;
	syscall_table[60].handler = exit_handler;
	syscall_table[61].handler = wait_handler;
	syscall_table[62].handler = kill_handler;
}

static void destory_user_register()
{
	//when run kernel thread, user register should be useless
	memset(&cpu_reg, 0, sizeof(cpu_reg));
	memset(&cpu_flag, 0, sizeof(cpu_flag));
}

static void write_handler()
{
	unsigned long file_no = cpu_reg.rdi;
	unsigned long buf_vaddr = cpu_reg.rsi;
	unsigned long buf_length = cpu_reg.rdx;
	
	destory_user_register();
	
	for(int i = 0; i < buf_length; ++i)
	{
		
		
	}
}

static void getpid_handler()
{
	
}

static void fork_handler()
{
	
}

static void execve_handler
{
	
}

static void exit_handler()
{
	unsigned long exit_status = cpu_reg.rdi;
	
	//The following resource are allocated on KERNEL STACK
	printf("\033[33;1mgoodbye !\n\033[0m");
}

static void wait_handler()
{
	
}

static void kill_handler()
{
	
}

void do_syscall(int syscall_no)
{
	
	assert(0 <= syscall_no && syscall_no <=63);
	syscall_table[syscall_no].handler();
}
