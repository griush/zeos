#include <utils.h>
#include <types.h>

#include <mm_address.h>
#include <mm.h>
#include <sched.h>

void copy_data(void *start, void *dest, int size)
{
  DWord *p = start, *q = dest;
  Byte *p1, *q1;
  while(size > 4) {
    *q++ = *p++;
    size -= 4;
  }
  p1=(Byte*)p;
  q1=(Byte*)q;
  while(size > 0) {
    *q1++ = *p1++;
    size --;
  }
}
/* Copia de espacio de usuario a espacio de kernel, devuelve 0 si ok y -1 si error*/
int copy_from_user(void *start, void *dest, int size)
{
  DWord *p = start, *q = dest;
  Byte *p1, *q1;
  while(size > 4) {
    *q++ = *p++;
    size -= 4;
  }
  p1=(Byte*)p;
  q1=(Byte*)q;
  while(size > 0) {
    *q1++ = *p1++;
    size --;
  }
  return 0;
}
/* Copia de espacio de kernel a espacio de usuario, devuelve 0 si ok y -1 si error*/
int copy_to_user(void *start, void *dest, int size)
{
  DWord *p = start, *q = dest;
  Byte *p1, *q1;
  while(size > 4) {
    *q++ = *p++;
    size -= 4;
  }
  p1=(Byte*)p;
  q1=(Byte*)q;
  while(size > 0) {
    *q1++ = *p1++;
    size --;
  }
  return 0;
}

/* access_ok: Checks if a user space pointer is valid
 * @type:  Type of access: %VERIFY_READ or %VERIFY_WRITE. Note that
 *         %VERIFY_WRITE is a superset of %VERIFY_READ: if it is safe
 *         to write to a block, it is always safe to read from it
 * @addr:  User space pointer to start of block to check
 * @size:  Size of block to check
 * Returns true (nonzero) if the memory block may be valid,
 *         false (zero) if it is definitely invalid
 */
int access_ok(int type, const void * addr, unsigned long size)
{
  unsigned long addr_ini, addr_fin;

  addr_ini=(((unsigned long)addr)>>12);
  addr_fin=((((unsigned long)addr)+size)>>12);
  if (addr_fin < addr_ini) return 0; //This looks like an overflow ... deny access

  switch(type)
  {
    case VERIFY_WRITE:
      /* Should suppose no support for automodifyable code */
      if ((addr_ini>=PAG_LOG_INIT_DATA)&&
          (addr_fin<=PAG_LOG_INIT_DATA+NUM_PAG_DATA))
	  return 1;
    default:
      if ((addr_ini>=PAG_LOG_INIT_DATA)&&
          (addr_fin<=(PAG_LOG_INIT_DATA+NUM_PAG_CODE+NUM_PAG_DATA)))
          return 1;
  }

  /* heap: every page of the block must be inside the heap and malloc'd */
  if (size > 0 &&
      addr_ini >= PAG_LOG_INIT_DATA + HEAP_FIRST_PAG &&
      (((unsigned long)addr + size - 1) >> 12) < PAG_LOG_INIT_DATA + HEAP_LAST_PAG)
  {
    page_table_entry *usr_pt = get_user_PT(current());
    unsigned long pag;
    for (pag = addr_ini; pag <= (((unsigned long)addr + size - 1) >> 12); pag++)
      if (!usr_pt[pag - PAG_LOG_INIT_DATA].bits.present) return 0;
    return 1;
  }
  return 0;
}

void hex_to_str(unsigned int val, char *buf)
{
  const char digits[] = "0123456789ABCDEF";
  int i;
  for (i = 7; i >= 0; i--) {
    buf[i] = digits[val & 0xF];
    val >>= 4;
  }
  buf[8] = '\0';
}
