#ifndef MM_ADDRESS_H
#define MM_ADDRESS_H

#define TOTAL_PAGES 1024
#define PAG_LOG_INIT_CODE (PAG_LOG_INIT_DATA+NUM_PAG_DATA)
#define NUM_PAG_CODE 8
#define PAG_LOG_INIT_DATA (L_USER_START>>12)
#define NUM_PAG_DATA 20
#define PAGE_SIZE 0x1000

/* Heap: free slots of the user page table after data+code (malloc/free) */
#define HEAP_FIRST_PAG (NUM_PAG_DATA+NUM_PAG_CODE) /* index in user PT */
#define HEAP_LAST_PAG  TOTAL_PAGES                 /* exclusive */

/* user PT index <-> user logical address */
#define USER_PAG_ADDR(idx)  (((idx) + PAG_LOG_INIT_DATA) << 12)
#define USER_ADDR_PAG(addr) (((addr) >> 12) - PAG_LOG_INIT_DATA)

/* Memory distribution */
/***********************/


#define KERNEL_START     0x10000
#define L_USER_START        0x400000
#define USER_ESP	L_USER_START+(NUM_PAG_DATA)*0x1000

#define PAGE(x) (x>>12)

#endif

