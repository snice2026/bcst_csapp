
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <assert.h>


typedef enum
{
    MODIFIED,   // exclusive dirty, global 1 缓存数据被改过但还没写回内存，只有当前 CPU 有这份数据，其他 CPU 的副本都无效
    EXCLUSIVE,  // exclusive clean, global 1 缓存数据和内存一致，只有当前 CPU 有这份数据，其他 CPU 没有
    SHARED,      // shared clean, global >= 2 缓存数据和内存一致，多个 CPU 都持有这份数据，可以一起读
    INVALID     // invalid   缓存数据过期无效，不能使用，需要重新从内存或其他 CPU 加载
}state_t;

typedef struct 
{
    state_t state;
    int value;
}line_t;

// #define NUM_PROCESSOR (2048)
#define NUM_PROCESSOR (4)

line_t cache[NUM_PROCESSOR];

int mem_value = 15213;

int check_state()
{
    int m_count = 0;
    int e_count = 0; 
    int s_count = 0; 
    int i_count = 0; 

    for (int i = 0; i < NUM_PROCESSOR; ++ i)
    {
    if(MODIFIED == cache[i].state)
    {
        m_count += 1;
    }
    else if(EXCLUSIVE == cache[i].state)
    {
        e_count += 1;
    }
    else if(SHARED == cache[i].state)
    {
        s_count += 1;
    }
    else if(INVALID == cache[i].state)
    {
        i_count += 1;
    }
    }

    /*
        M   E   S   I
    M   X   X   X   O
    E   X   X   X   O
    S   X   X   O   O
    I   O   O   O   O
    */
#ifdef DEBUG
    printf("M %d\t E %d\t S %d\t I %d\n", m_count, e_count, s_count, i_count);
#endif

    if((1 == m_count && NUM_PROCESSOR-1 == i_count) ||
        (1 == e_count && NUM_PROCESSOR-1 == i_count) ||
        (s_count >= 2 && NUM_PROCESSOR-s_count == i_count) ||
        (NUM_PROCESSOR == i_count) )
    {
        return 1;
    }

    return 0;
}

// i - the index of processor
// read_value - the address of read value
// int return - if this event is related with target physical address
int read_cacheline(int i, int *read_value)
{
    if (cache[i].state == MODIFIED)
    {
        // read hit
#ifdef DEBUG
        printf("[%d] read hit; dirty value %d\n", i, cache[i].value);
#endif
        *read_value = cache[i].value;
        return 1;    
    }
    else if (cache[i].state == EXCLUSIVE)
    {
        // read hit
#ifdef DEBUG
        printf("[%d] read hit; dirty value %d\n", i, cache[i].value);
#endif
        *read_value = cache[i].value;
        return 1;    
    }
    else if (cache[i].state == SHARED)
    {
        // read hit
#ifdef DEBUG
        printf("[%d] read hit; dirty value %d\n", i, cache[i].value);
#endif
        *read_value = cache[i].value;
        return 1;    
    }
    else
    {
        // read miss
        // bus broadcast
        for (int j = 0; j < NUM_PROCESSOR; ++ j)
        {
            if (i != j)
            {
                if (cache[j].state == MODIFIED)
                {
                    // write back
                    // there are exactly 2 copies in processors
                    mem_value = cache[j].value;
                    cache[j].state = SHARED;

                    // update read miss cache
                    cache[i].state = SHARED;
                    cache[i].value = cache[j].value;

                    *read_value = cache[i].value;
#ifdef DEBUG
                    printf("[%d] read miss; [%d] supplies dirty value %d; write back; s_count == 2\n", i, j, cache[i].value);
#endif

                    return 1;                    
                }
                else if (cache[j].state == EXCLUSIVE)
                {
                    // no memory transaction
                    cache[i].state = SHARED;
                    cache[i].value = cache[j].value;

                    // there are exactly 2 copies in processors
                    cache[j].state = SHARED;

                    *read_value = cache[i].value;
#ifdef DEBUG
                    printf("[%d] read miss; [%d] supplies clean value %d; s_count == 2\n", i, j, cache[i].value);
#endif

                    return 1;                      
                }
                else if (cache[j].state == SHARED)
                {
                    // >=3
                    cache[i].state = SHARED;
                    cache[i].value = cache[j].value;

                    *read_value = cache[i].value;
#ifdef DEBUG
                    printf("[%d] read miss; [%d] supplies clean value %d; s_count == 3\n", i, j, cache[i].value);
#endif

                    return 1;    
                }            
            }
        }
        // all others are invalid
        cache[i].state = EXCLUSIVE;
        cache[i].value = mem_value;

        *read_value = cache[i].value;

#ifdef DEBUG
        printf("[%d] read miss; mem supplies clean value %d; e_count == 1\n", i, cache[i].value);
#endif

        return 1;
    }

    return 0;
}

// i - the index of processor
// write_value - the value to be written to the physical address
// int return - if this event is related with target physical address
int write_cacheline(int i, int write_value)
{
    if (cache[i].state == MODIFIED)
    {
        // write hit
        cache[i].value = write_value;

#ifdef DEBUG
        printf("[%d] write hit; update to value %d\n", i, cache[i].value);
#endif

        return 1;    
    }
    else if (cache[i].state == EXCLUSIVE)
    {
        // write hit
        cache[i].state = MODIFIED;
        cache[i].value = write_value;

#ifdef DEBUG
        printf("[%d] write hit; update to value %d\n", i, cache[i].value);
#endif

        return 1;    
    }
    else if (cache[i].state == SHARED)
    {
        // broadcast write invalid
        for (int j = 0; j < NUM_PROCESSOR; ++ j)
        {
            if (i != j)
            {
                cache[j].state = INVALID;
                cache[j].value = 0;
            }
        }

        cache[i].state = MODIFIED;
        cache[i].value = write_value;
#ifdef DEBUG
        printf("[%d] write hit; broadcast invalid; update to value %d\n", i, cache[i].value);
#endif        
        return 1;    
    }
    else
    {
        for (int j = 0; j < NUM_PROCESSOR; ++ j)
        {
            if (i != j)
            {
                if (cache[j].state == MODIFIED)
                {
                    // write back
                    mem_value = cache[j].value;

                    // invalid old cache line
                    cache[j].state = INVALID;
                    cache[j].value = 0;

                    // write allocate
                    cache[i].value = mem_value;

                    // update to modified
                    cache[i].state = MODIFIED;
                    cache[i].value = write_value;
#ifdef DEBUG
                    printf("[%d] write miss; broadcast invalid to M; update to value %d\n", i, cache[i].value);
#endif
                    return 1;
                }
                else if (cache[j].state == EXCLUSIVE)
                {
                    // invalid old cache line
                    cache[j].state = INVALID;
                    cache[j].value = 0;

                    // update to modified
                    cache[i].state = MODIFIED;
                    cache[i].value = write_value;
#ifdef DEBUG
                    printf("[%d] write miss; broadcast invalid to E; update to value %d\n", i, cache[i].value);
#endif
                    return 1;
                }
                else if (cache[j].state == SHARED)
                {
                    for (int k = 0; k < NUM_PROCESSOR; ++ k)
                    {
                        if (i != k)
                        {
                            cache[k].state = INVALID;
                            cache[k].value = 0;
                        }
                    }
                    cache[i].state = MODIFIED;
                    cache[i].value = write_value;

#ifdef DEBUG
                    printf("[%d] write miss; broadcast invalid to S; update to value %d\n", i, cache[i].value);
#endif
                        return 1;
                }
            }
        }

        // all other are invalid
        // write allcoate
        cache[i].value = mem_value;
        cache[i].state = MODIFIED;
        cache[i].value = write_value;

#ifdef DEBUG
        printf("[%d] write miss; all invalid; update to value %d\n", i, cache[i].value);
#endif
        return 1;

    }
    return 0;
}

// 深入理解计算机系统1E 内存--MESI 缓存一致性协议 1:25:40 替换
// 替换只是将满的缓存行空出一行，后续还要继续执行read_cacheline() 或者 write_cacheline()
// i - the index of processor
// int return - if this event is related with target physical address
int evict_cacheline(int i)
{
    if (cache[i].state == MODIFIED)
    {
        // write back
        mem_value = cache[i].value;
        cache[i].state = INVALID;
        cache[i].value = 0;

#ifdef DEBUG
        printf("[%d] evict; write back value %d\n", i, cache[i].value);
#endif

        return 1;
    }
    else if (cache[i].state == EXCLUSIVE)
    {
        cache[i].state = INVALID;
        cache[i].value = 0;

#ifdef DEBUG
        printf("[%d] evict\n", i);
#endif

        return 1;
    }
    else if (cache[i].state == SHARED)
    {
        cache[i].state = INVALID;
        cache[i].value = 0;

        // may left only one shared to be exclusive
        int s_count = 0;
        int last_s = -1;

        for(int j = 0; j < NUM_PROCESSOR; ++j)
        {
            if(cache[j].state == SHARED)
            {
                last_s = j;
                s_count++;
            }            
        }

        if(1 == s_count)
        {
            cache[last_s].state = EXCLUSIVE;
        }

#ifdef DEBUG
        printf("[%d] evict\n", i);
#endif

        return 1;

    }

    // evict when cache line is Invalid
    // not related with target physical address
    return 0;
}

void print_cacheline()
{
    for(int i = 0; i < NUM_PROCESSOR; ++i)
    {
        char c;

        switch (cache[i].state)
        {
        case MODIFIED:
            c = 'M';
            break;
        case EXCLUSIVE:
            c = 'E';
        case SHARED:
            c = 'S';
        case INVALID:
            c = 'I';
        default:
            c = '*';
            break;
        }

        printf("\t[%d]      state %c        value %d\n", i, c, cache[i].value);
    }
    printf("\t                          mem value %d\n", mem_value);
}

int main()
{
    // set a seed for random number generator
    srand(123456);
#if 0    
    // generating pseudo random number based on the seed
    
    printf("%d \n",rand());
    printf("%d \n",rand());
    printf("%d \n",rand());
#endif

    int read_value;

    //cacheline is empty at the begainning
    for (int i = 0; i < NUM_PROCESSOR; ++ i)
    {
        cache[i].state = INVALID;
        cache[i].value = 0;
    }

    // for(int i = 0; i < 10000; ++i)
    for(int i = 0; i < 10; ++i)
    {
        int core_index = rand() % NUM_PROCESSOR;
        int op = rand() % 3;

        int do_print = 0;
        if(0 == op)
        {
            do_print = read_cacheline(core_index, &read_value);
        }
        else if(1 == op)
        {
            do_print = write_cacheline(core_index, rand() % 1000);
        }
        else if(2 == op)
        {
            do_print = evict_cacheline(core_index);
        }
#ifdef DEBUG
        if(do_print)
        {
            print_cacheline();
        }
#endif
        if(0 == check_state())
        {
            printf("failed\n");
            return 1;
        }
    }

    printf("pass\n");
    return 0;
}

