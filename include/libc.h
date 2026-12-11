/*
 * libc.h - macros per fer els traps amb diferents arguments
 *          definició de les crides a sistema
 */

#ifndef __LIBC_H__
#define __LIBC_H__

#ifndef NULL /* already defined for system so this is for user only */
#define NULL ( (void *) 0)
#endif /* NULL */

void itoa(int a, char *b);

int strlen(const char *a);

void perror(void);

/* syscalls
 * defined in syscalls.S
 */
void exit(void);
int  fork(void);
int  read(char *b, int maxchars);
int  write (int fd, const char *buffer, int size);
int  gettime(void);
int  getpid(void);
void *malloc(int size);
int  free(void *addr);
int  create_thread(void (*function)(void *arg), void *stack, void *param);
void exit_thread(void);
int semCreate(int initial_value);
int semWait(int semid);
int semSignal(int semid);
int semDestroy(int semid);

/* errno is per thread, the kernel keeps it in the thread's task_struct */
int  get_errno(void);
#define errno get_errno()

#endif  /* __LIBC_H__ */
