#ifndef __ALGORRITHM_H
#define __ALGORRITHM_H
#include <stdint.h>

typedef struct
{
    int localdepth;     // the local depth
    int counter;        // the counter of slots (have data)
    char **karray;
    uint64_t *varray;
}hashtable_bucket_t;

typedef struct
{
    int num;    // number of buckets = 1 << globaldepth
    int globaldepth;    // the global depth

    int size;           // the size of (key, value) tuples of each bucket
    hashtable_bucket_t **directory;     // the internal table is actually an array

}hashtable_t;

hashtable_t *hashtable_construct(int size);
void hashtable_free(hashtable_t *tab);
int hashtable_get(hashtable_t *tab, char *key, uint64_t *valptr);
hashtable_t *hashtable_insert(hashtable_t *tab, char *key, uint64_t value);

typedef struct
{
	unsigned long  (*construct_node)();
	int (*destruct_node)(unsigned long);
	int (*is_null_node)(unsigned long);
	int (*compare_nodes)(unsigned long, unsigned long);
	unsigned long (*get_node_prev)(unsigned long);
	int (*set_node_prev)(unsigned long, unsigned long);
	unsigned long (*get_node_next)(unsigned long);
	int (*set_node_next)(unsigned long, unsigned long);
	unsigned long (*get_vma_value)(unsigned long);
	int (*set_vma_value)(unsigned long, unsigned long);
	
}linkedlist_node_interface;

#define ILLIST_CONSTRUCT (1 << 0)
#define ILLIST_DESTRUCT (1 << 1)
#define ILLIST_CHECKNULL (1 << 2)
#define ILLIST_COMPARE (1 << 3)
#define ILLIST_PREV (1 << 4)
#define ILLIST_NEXT (1 << 5)
#define ILLIST_VALUE (1 << 6)
// void linkedlist_validate_interface(linkedlist_validate_interface *i_node, unsigned long flags);

typedef struct LINKEDLIST_INTERNAL_STRUCT
{
	unsigned long head;
	long count;
	
	//this: this pointer
	//unsigned long "node": the id of new head node
	int (*update_head)(struct LINKEDLIST_INTERNAL_STRUCT *this, unsigned long);
}linkedlist_internal_t;

int linkedlist_internal_add(linkedlist_internal_t *list, linkedlist_node_interface *i_node,
	unsigned long value);
int linkedlist_internal_insert(linkedlist_internal_t *list, linkedlist_node_interface *i_node,
	unsigned long node);
int linkedlist_internal_delete(linkedlist_internal_t *list, linkedlist_node_interface *i_node,
	unsigned long node);
unsigned long linkedlist_internal_index(linkedlist_internal_t *list, linkedlist_node_interface *i_node,
	unsigned long index);
unsigned long linkedlist_internal_next(linkedlist_internal_t *list, linkedlist_node_interface *i_node);


#endif
