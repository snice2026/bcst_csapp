
/*
    #define _GNU_SOURCE
    It's a functional testing macro which is used to tell glibc header file to "opening all available extensions",
    including ISO C, POSIX, BSD, SVID, X/Open and various GNU extension interfaces. It has nothing to do with licenses and copyrights.
    In practice use, the most common scenario is that certain functions (such as basename, memmemmem, strtok_r, asprintf, sched_detaffinity, etc ) 
    does not expose declaration by default and when compiled, they report implicit declaration warning and symbol cannot be found. Adding this macro is enough
    Must be written before all #include, otherwise it'll not take effect    
    There's two ways of writing with the same effect
    the other style is "gcc -D_GNU_SOURCE" specified at compile time

    Side effect: Decreased code portability
    This is its biggest pit. After enabling _GNU_SOURCE, two types of "dangerous" interfaces will be enabled
    1.GNU custom behavior: For example, basename() has two versions, POSIX version will modify the passed parameters
    while GNU version will not. After defining _GNU_SOURCE, include <string.h>, the obtained version is GNU, which has inconsistent
    behavior and standards. It cannot be compiled by switching to other libc(such as macOS, BSD) 
    2.Abandoned traditional functions: some old interfaces that has been removed by POSIX, relaying on them will 
    lock the code to glibc platform

    When to use and when not to use
    。Should use: Clearly require GNU extensions(such as asprintf, memmem, thread affinity related) or compile old code
    too lazy to open macro one by one 
    。Should not be used: when writing cross platform code. If you only rely on standard interfaces priorize using more precise macro, 
    such as POSIX_C_SOURCE 200808L OR _XOPEN_SOURCE 700, to enable only the feature you need and improve portability

    Addendum: which switch did it turn on
    In features.h of glibc, the definition of _GNU_SOURCE is equivalent to opening simultaneously a bunch of macros such as _ISOC99_SOURCE、
    _POSIX_SOURCE、_POSIX_C_SOURCE、_XOPEN_SOURCE、_BSD_SOURCE、_SVID_SOURCE、_LARGEFILE64_SOURCE,etc. Since glibc 2.19, 
    there has been an implicit definition of _DEFAULT_SOURCE. so it is essentially a "master switch" that can be fully opened with just one click

*/
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>
#include <sched.h>

#define PAGE_BYTES  (4096)

int64_t result_page0[PAGE_BYTES / sizeof(int64_t)];
int64_t result_page1[PAGE_BYTES / sizeof(int64_t)];
int64_t result_page2[PAGE_BYTES / sizeof(int64_t)];

typedef struct 
{
    int64_t *cache_write_ptr;
    int cpu_id;
    int length;
}param_t;

int LENGTH = 200000000;


void *work_thread(void *param)
{
    param_t *p = (param_t *)param;
    int64_t *ptr = p->cache_write_ptr;
    int cpu_id = p->cpu_id;
    int length = p->length;

    cpu_set_t mask;
    CPU_ZERO(&mask);
    CPU_SET(cpu_id, &mask);

    pthread_setaffinity_np(pthread_self(), sizeof(mask), &mask);
    printf("    * thread[%lu] running on cpu[%d] writes to %p\n", \
        (unsigned long)pthread_self(), sched_getcpu(), ptr);

    for(int i = 0; i < length; i++)
    {
        ptr += 1;
    }

    return NULL;
}

/*
     cacheline                               
    -------------                           
    |   -------   |        /----- T1                 
    |   | sum  |  | <------                        
    |   -------   |        \----- T2                
    -------------    

*/

void true_sharing_run()
{
    pthread_t t1, t2;

    param_t p1 = {
        .cache_write_ptr = result_page0,
        .cpu_id = 0,
        .length = LENGTH
    };

     param_t p2 = {
        .cache_write_ptr = result_page0,
        .cpu_id = 1,
        .length = LENGTH
    };

    long t0 = clock();

    pthread_create(&t1, NULL, work_thread, (void *)&p1);
    pthread_create(&t2, NULL, work_thread, (void *)&p2);

    pthread_join(t1, NULL);
    pthread_join(t2, NULL);


    printf("[True Sharing]\n\tresult: %lld elapsed tick tock: %ld\n", \
        result_page0[0],    \
        clock() - t0);
}

/*
    cacheline                               
    -------------                           
    |   -------   |                         
    |   | sum  |  | <--------- T1                        
    |   -------   |                        
    |   -------   |  
    |   | sum  |  | <--------- T2
    |   -------   |
    -------------                           

*/
void false_sharing_run()
{
    pthread_t t1, t2;

    param_t p1 = {
        .cache_write_ptr = result_page1,
        .cpu_id = 0,
        .length = LENGTH
    };

    param_t p2 = {
        .cache_write_ptr = result_page1,
        .cpu_id = 1,
        .length = LENGTH
    };

    long t0 = clock();

    t1 = pthread_create(&t1, NULL, work_thread, (void *)&p1);
    t2 = pthread_create(&t2, NULL, work_thread, (void *)&p2);

    pthread_join(t1, NULL);
    pthread_join(t2, NULL);

    printf("[False Sharing]\n\tresult: %lld elapsed tick tock: %ld\n", \
        result_page1[0], \
        clock() - t0);
}


/*
    cacheline                               cacheline
    -------------                           -------------
    |   -------   |                         |   -------  |
    |   | sum  |  | <--------- T1           |   | sum |  |  <--------- T2 
    |   -------   |                         |   -------  |
    -------------                           -------------    

*/

void no_sharing_run()
{
    pthread_t t1, t2;

    param_t p1 = {
        .cache_write_ptr = result_page2,
        .cpu_id = 0;
        .length = LENGTH
    };

    param_t p2 = {
        .cache_write_ptr = result_page2,
        .cpu_id = 1;
        .length = LENGTH
    };

    t1 = pthread_create(&t1, NULL, work_thread, (void *)&p1);
    t2 = pthread_create(&t2, NULL, work_thread, (void *)&p2);

    pthread_join(t1, NULL);
    pthread_join(t2, NULL);

    printf("[No Sharing]\n\tresult: %lld elapsed tick tock: %ld\n", \
        result_page2[0], \
        clock() - t0);
}

int main()
{
    true_sharing_run();
    false_sharing_run();
    no_sharing_run();
}