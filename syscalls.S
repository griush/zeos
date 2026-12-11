#include <asm.h>

ENTRY(exit)
	pushl %ebp
	movl %esp, %ebp
	pushl %ebx
 
	leal 8(%ebp), %ebx
	movl $1, %eax          /* sys_exit */
	int $0x93
 
	/* does not return */
	popl %ebx
	popl %ebp
	ret

ENTRY(fork)
	pushl %ebp
	movl %esp, %ebp
	pushl %ebx
 
	leal 8(%ebp), %ebx
	movl $2, %eax          /* sys_fork */
	int $0x93
 
	popl %ebx
	cmpl $0, %eax
	jge fork_end
	movl $-1, %eax
fork_end:
	popl %ebp
	ret

ENTRY(read)
	pushl %ebp
	movl %esp, %ebp
	pushl %ebx
 
	leal 8(%ebp), %ebx
	movl $3, %eax           /* sys_read */
	int $0x93
 
	popl %ebx
	cmpl $0, %eax
	jge read_end
	movl $-1, %eax
read_end:
	popl %ebp
	ret

ENTRY(write)
	pushl %ebp
	movl %esp, %ebp
	pushl %ebx
 
	leal 8(%ebp), %ebx
	movl $4, %eax           /* sys_write */
	int $0x93
 
	popl %ebx
	cmpl $0, %eax
	jge write_end
	movl $-1, %eax
write_end:
	popl %ebp
	ret
 
ENTRY(gettime)
	pushl %ebp
	movl %esp, %ebp
	pushl %ebx
 
	leal 8(%ebp), %ebx
	movl $10, %eax          /* sys_gettime */
	int $0x93
 
	popl %ebx
	cmpl $0, %eax
	jge gettime_end
	movl $-1, %eax
gettime_end:
	popl %ebp
	ret

ENTRY(getpid)
	pushl %ebp
	movl %esp, %ebp
	pushl %ebx
 
	leal 8(%ebp), %ebx
	movl $20, %eax          /* sys_getpid */
	int $0x93
 
	popl %ebx
	cmpl $0, %eax
	jge getpid_end
	movl $-1, %eax
getpid_end:
	popl %ebp
	ret

ENTRY(malloc)
	pushl %ebp
	movl %esp, %ebp
	pushl %ebx
 
	leal 8(%ebp), %ebx
	movl $5, %eax           /* sys_malloc */
	int $0x93
 
	popl %ebx
	cmpl $0, %eax
	jge malloc_end
	movl $0, %eax           /* NULL on error */
malloc_end:
	popl %ebp
	ret

ENTRY(free)
	pushl %ebp
	movl %esp, %ebp
	pushl %ebx
 
	leal 8(%ebp), %ebx
	movl $6, %eax           /* sys_free */
	int $0x93
 
	popl %ebx
	cmpl $0, %eax
	jge free_end
	movl $-1, %eax
free_end:
	popl %ebp
	ret

ENTRY(create_thread)
	pushl %ebp
	movl %esp, %ebp
	pushl %ebx
 
	leal 8(%ebp), %ebx
	movl $7, %eax           /* sys_create_thread */
	int $0x93
 
	popl %ebx
	cmpl $0, %eax
	jge create_thread_end
	movl $-1, %eax
create_thread_end:
	popl %ebp
	ret

ENTRY(exit_thread)
	pushl %ebp
	movl %esp, %ebp
	pushl %ebx
 
	leal 8(%ebp), %ebx
	movl $8, %eax           /* sys_exit_thread */
	int $0x93
 
	/* does not return */
	popl %ebx
	popl %ebp
	ret

ENTRY(get_errno)
	pushl %ebp
	movl %esp, %ebp
	pushl %ebx
 
	leal 8(%ebp), %ebx
	movl $9, %eax           /* sys_get_errno */
	int $0x93
 
	popl %ebx
	popl %ebp
	ret


ENTRY(semCreate)
	pushl %ebp
	movl %esp, %ebp
	pushl %ebx

	leal 8(%ebp), %ebx
	movl $11, %eax          /* sys_semCreate */
	int $0x93

	popl %ebx
	cmpl $0, %eax
	jge semCreate_end
	negl %eax
	movl %eax, errno
	movl $-1, %eax
semCreate_end:
	popl %ebp
	ret

ENTRY(semWait)
	pushl %ebp
	movl %esp, %ebp
	pushl %ebx

	leal 8(%ebp), %ebx
	movl $12, %eax          /* sys_semWait */
	int $0x93

	popl %ebx
	cmpl $0, %eax
	jge semWait_end
	negl %eax
	movl %eax, errno
	movl $-1, %eax
semWait_end:
	popl %ebp
	ret

ENTRY(semSignal)
	pushl %ebp
	movl %esp, %ebp
	pushl %ebx

	leal 8(%ebp), %ebx
	movl $13, %eax          /* sys_semSignal */
	int $0x93

	popl %ebx
	cmpl $0, %eax
	jge semSignal_end
	negl %eax
	movl %eax, errno
	movl $-1, %eax
semSignal_end:
	popl %ebp
	ret

ENTRY(semDestroy)
	pushl %ebp
	movl %esp, %ebp
	pushl %ebx

	leal 8(%ebp), %ebx
	movl $14, %eax          /* sys_semDestroy */
	int $0x93

	popl %ebx
	cmpl $0, %eax
	jge semDestroy_end
	negl %eax
	movl %eax, errno
	movl $-1, %eax
semDestroy_end:
	popl %ebp
	ret
