/*
 * sys.c - Syscalls implementation
 */
#include "include/buffer.h"
#include "include/mm_address.h"
#include <buffer.h>
#include <devices.h>
#include <errno.h>
#include <hardware.h>
#include <interrupt.h>
#include <io.h>
#include <mm.h>
#include <mm_address.h>
#include <sched.h>
#include <utils.h>

#define LECTURA 0
#define ESCRIPTURA 1

int zeos_ticks;

int check_fd(int fd, int permissions) {
  if (fd != 1)
    return -EBADF;
  if (permissions != ESCRIPTURA)
    return -EACCES;
  return 0;
}

int sys_ni_syscall() { return -ENOSYS; }

/* called from entry.S when a syscall returns an error */
void save_errno(int ret) { current()->errno = -ret; }

int sys_get_errno(void) { return current()->errno; }

/* Give the keyboard to the first waiting reader, if any. */
static void kbd_hand_off(void) {
  if (list_empty(&kbd_queue)) {
    kbd_owner = NULL;
    return;
  }
  struct list_head *first_node = list_first(&kbd_queue);
  struct task_struct *next_task =
      list_entry(first_node, struct task_struct, list);
  kbd_owner = next_task;
  list_del(first_node);
  next_task->state = ST_READY;
  list_add_tail(&next_task->list, &ready_queue);
}

static void kill_thread(struct task_struct *t) {
  unsigned int t_frame = (unsigned int)t >> 12;

  list_del(&t->list);
  if (t == kbd_owner)
    kbd_hand_off();

  del_ss_pag(get_PT(t), t_frame);
  free_frame(t_frame);
}

void sys_exit(void) {
  struct task_struct *p = current();
  unsigned int p_frame = (unsigned int)p >> 12;

  struct list_head *pos, *n;
  list_for_each_safe(pos, n, &p->threads) {
    kill_thread(list_entry(pos, struct task_struct, threads));
  }

  page_table_entry *pdir = get_DIR(p);
  page_table_entry *sys_pt = get_PT(p);

  unsigned int dir_frame = (unsigned int)pdir >> 12;
  unsigned int usr_pt_frame = (unsigned int)pdir[1].bits.pbase_addr;

  page_table_entry *usr_pt = (page_table_entry *)(usr_pt_frame << 12);

  for (int i = 0; i < NUM_PAG_DATA; i++) {
    unsigned int f = get_frame(usr_pt, i);
    free_frame(f);
  }

  /* heap pages (malloc'd and never freed) */
  for (int i = HEAP_FIRST_PAG; i < HEAP_LAST_PAG; i++)
    if (usr_pt[i].bits.present)
      free_frame(get_frame(usr_pt, i));

  /* this is commented, do NOT uncomment,
   * it leaks the process' task union but we need the stack
   * to return after invalidating the TLB
   * it's the OS resposability to fix the leak in another moment
   */
  // del_ss_pag(sys_pt, p_frame);
  del_ss_pag(sys_pt, dir_frame);
  del_ss_pag(sys_pt, usr_pt_frame);
  free_frame(p_frame);
  free_frame(dir_frame);
  free_frame(usr_pt_frame);

  /* force scheduler */
  sched_next_rr();
}

void sys_exit_thread(void) {
  struct task_struct *t = current();

  if (list_empty(&t->threads))
    sys_exit(); /* does not return */

  list_del(&t->threads);

  free_frame((unsigned int)t >> 12);

  sched_next_rr();
}

static int next_pid = 2;
static int next_tid = 2;

/* in entry.S */
extern void ret_from_fork(void);

/* Copy the current process' user page 'idx' (index in its user PT) into
 * frame 'f', mapping 'f' temporarily in the system PT to reach it. */
static void copy_user_page(page_table_entry *sys_pt, int idx, unsigned int f) {
  set_ss_pag(sys_pt, f, f, 0);
  copy_data((void *)USER_PAG_ADDR(idx), (void *)(f << 12), PAGE_SIZE);
  del_ss_pag(sys_pt, f);
}

int sys_fork(void) {
  struct task_struct *parent = current();
  page_table_entry *parent_dir = get_DIR(parent);
  page_table_entry *sys_pt = get_PT(parent);
  unsigned int sys_pt_frame = parent_dir[0].bits.pbase_addr;
  page_table_entry *parent_usr_pt =
      (page_table_entry *)((unsigned int)parent_dir[1].bits.pbase_addr << 12);

  /* 0 = task_union, 1 = dir, 2 = user PT, 3.. = data pages */
  int frames[3 + NUM_PAG_DATA];
  int i, n;

  /* reserve everything, roll back on failure */
  for (n = 0; n < 3 + NUM_PAG_DATA; n++) {
    frames[n] = alloc_frame();
    if (frames[n] == -1) {
      while (--n >= 0)
        free_frame(frames[n]);
      return -ENOMEM;
    }
  }

  union task_union *child = (union task_union *)(frames[0] << 12);
  page_table_entry *child_dir = (page_table_entry *)(frames[1] << 12);
  page_table_entry *child_usr_pt = (page_table_entry *)(frames[2] << 12);

  set_ss_pag(sys_pt, frames[0], frames[0], 0);
  set_ss_pag(sys_pt, frames[1], frames[1], 0);
  set_ss_pag(sys_pt, frames[2], frames[2], 0);

  /* user page table */
  clear_page_table(child_usr_pt);

  for (i = HEAP_FIRST_PAG; i < HEAP_LAST_PAG; i++) {
    if (!parent_usr_pt[i].bits.present)
      continue;
    int f = alloc_frame();
    if (f == -1) {
      int j;
      for (j = HEAP_FIRST_PAG; j < i; j++)
        if (child_usr_pt[j].bits.present)
          free_frame(get_frame(child_usr_pt, j));
      del_ss_pag(sys_pt, frames[0]);
      del_ss_pag(sys_pt, frames[1]);
      del_ss_pag(sys_pt, frames[2]);
      set_cr3(parent_dir); /* flush TLB */
      for (n = 0; n < 3 + NUM_PAG_DATA; n++)
        free_frame(frames[n]);
      return -ENOMEM;
    }
    set_ss_pag(child_usr_pt, i, f, 1);
    copy_user_page(sys_pt, i, f);
  }

  /* code: shared with the parent */
  for (i = 0; i < NUM_PAG_CODE; i++)
    child_usr_pt[NUM_PAG_DATA + i].entry =
        parent_usr_pt[NUM_PAG_DATA + i].entry;

  /* data: private copy */
  for (i = 0; i < NUM_PAG_DATA; i++) {
    set_ss_pag(child_usr_pt, i, frames[3 + i], 1);
    copy_user_page(sys_pt, i, frames[3 + i]);
  }

  set_cr3(parent_dir); /* flush TLB */

  /* directory */
  clear_page_table(child_dir);
  set_ss_pag(child_dir, 0, sys_pt_frame, 0);
  set_ss_pag(child_dir, 1, frames[2], 1);

  /* setup PCB */
  copy_data(parent, child, sizeof(union task_union));

  child->task.PID = next_pid++;
  child->task.TID = next_tid++;
  INIT_LIST_HEAD(&child->task.threads);
  child->task.quantum = parent->quantum;
  child->task.state = ST_READY;
  child->task.pending_chars = 0;
  child->task.dir_pages_baseAddr = child_dir;

  child->stack[KERNEL_STACK_SIZE - 10] = 0;                    /* eax = 0 */
  child->stack[KERNEL_STACK_SIZE - 17] = (DWord)ret_from_fork; /* ret addr */
  child->stack[KERNEL_STACK_SIZE - 18] = 0;                    /* fake ebp */
  child->task.kernel_esp = (DWord)&child->stack[KERNEL_STACK_SIZE - 18];

  /* schedule it */
  list_add_tail(&child->task.list, &ready_queue);

  return child->task.PID;
}

struct write_params {
  int fd;
  char *buffer;
  int size;
};

int sys_write(void *params) {
  struct write_params p;
  int done = 0;

  if (!access_ok(VERIFY_READ, params, sizeof(p)))
    return -EFAULT;
  copy_from_user(params, &p, sizeof(p));

  int cfd = check_fd(p.fd, ESCRIPTURA);
  if (cfd != 0)
    return cfd;

  if (p.buffer == 0)
    return -EFAULT; /* bad buffer */
  if (p.size < 0)
    return -EINVAL; /* bad write size */
  if (!access_ok(VERIFY_READ, p.buffer, p.size))
    return -EFAULT;

  char s_buff[256];
  while (done < p.size) {
    int n = p.size - done;
    if (n > 256)
      n = 256;
    copy_from_user(p.buffer + done, s_buff, n);
    sys_write_console(s_buff, n);
    done += n;
  }
  return done;
}

struct read_params {
  char *b;
  int maxchars;
};

int sys_read(void *params) {
  struct read_params p;
  int done = 0;

  if (!access_ok(VERIFY_READ, params, sizeof(p)))
    return -EFAULT;
  copy_from_user(params, &p, sizeof(p));

  if (p.b == NULL)
    return -EFAULT; /* bad buffer */
  if (p.maxchars < 0)
    return -EINVAL; /* bad read size */
  if (!access_ok(VERIFY_WRITE, p.b, p.maxchars))
    return -EFAULT;
  if (p.maxchars == 0)
    return 0;

  char kbuf[BUFFER_LEN];

  if (kbd_owner == NULL) { /* == kbd_queue is empty */
    kbd_owner = current();
  } else { /* someone else taking chars */
    current()->state = ST_BLOCKED;
    list_add_tail(&current()->list, &kbd_queue);
    sched_next_rr();
  }

  while (done < p.maxchars) {
    if (!buffer_full(&kbd_buffer) &&
        buffer_count(&kbd_buffer) < p.maxchars - done) {
      current()->pending_chars = p.maxchars - done;
      current()->state = ST_BLOCKED;
      list_add(&current()->list, &kbd_queue);
      sched_next_rr();
      continue;
    }

    int n = 0;
    while (!buffer_empty(&kbd_buffer) && (done + n) < p.maxchars &&
           n < BUFFER_LEN) {
      kbuf[n++] = read_buffer(&kbd_buffer);
    }
    copy_to_user(kbuf, p.b + done, n);
    done += n;
  }

  current()->pending_chars = 0;

  kbd_hand_off();
  return done;
}

struct sem_create_params {
  int initial_value;
};

struct sem_id_params {
  int semid;
};

int sys_semCreate(void *params) {
  struct sem_create_params p;
  int i;

  if (!access_ok(VERIFY_READ, params, sizeof(p)))
    return -EFAULT;
  copy_from_user(params, &p, sizeof(p));

  for (i = 0; i < MAX_SEMS; i++) {
    if (!user_sems[i].used) {
      user_sems[i].used = 1;
      user_sems[i].count = p.initial_value;
      user_sems[i].owner_tid = current()->TID;
      INIT_LIST_HEAD(&user_sems[i].blocked_threads);
      return USER_SEM_BASE + i;
    }
  }
  return -ENOMEM;
}

int sys_semWait(void *params) {
  struct sem_id_params p;
  int idx;
  struct semaphore *s;

  if (!access_ok(VERIFY_READ, params, sizeof(p)))
    return -EFAULT;
  copy_from_user(params, &p, sizeof(p));

  idx = p.semid - USER_SEM_BASE;
  if (idx < 0 || idx >= MAX_SEMS || !user_sems[idx].used)
    return -EINVAL;

  s = &user_sems[idx];
  s->count--;
  if (s->count < 0) {
    update_process_state_rr(current(), &s->blocked_threads);
    sched_next_rr();
    if (!s->used)
      return -EINVAL;
  }
  return 0;
}

int sys_semSignal(void *params)
{
	struct sem_id_params p;
	int idx;
	struct semaphore *s;

	if (!access_ok(VERIFY_READ, params, sizeof(p)))
		return -EFAULT;
	copy_from_user(params, &p, sizeof(p));

	idx = p.semid - USER_SEM_BASE;
	if (idx < 0 || idx >= MAX_SEMS || !user_sems[idx].used)
		return -EINVAL;

	s = &user_sems[idx];
	s->count++;
	if (s->count <= 0 && !list_empty(&s->blocked_threads)) {
		struct task_struct *t = list_entry(list_first(&s->blocked_threads), struct task_struct, list);
		update_process_state_rr(t, &ready_queue);
	}
	return 0;
}

int sys_semDestroy(void *params)
{
	struct sem_id_params p;
	int idx;
	struct semaphore *s;

	if (!access_ok(VERIFY_READ, params, sizeof(p)))
		return -EFAULT;
	copy_from_user(params, &p, sizeof(p));

	idx = p.semid - USER_SEM_BASE;
	if (idx < 0 || idx >= MAX_SEMS || !user_sems[idx].used)
		return -EINVAL;

	s = &user_sems[idx];
	if (s->owner_tid != current()->TID)
		return -EPERM;

	s->used = 0;
	while (!list_empty(&s->blocked_threads)) {
		struct task_struct *t = list_entry(list_first(&s->blocked_threads), struct task_struct, list);
		update_process_state_rr(t, &ready_queue);
	}
	return 0;
}

struct create_thread_params {
  void (*function)(void *arg);
  void *stack; /* top of the new thread's user stack */
  void *param;
};

int sys_create_thread(void *params) {
  struct create_thread_params p;
  struct task_struct *parent = current();

  if (!access_ok(VERIFY_READ, params, sizeof(p)))
    return -EFAULT;
  copy_from_user(params, &p, sizeof(p));

  if (p.function == NULL)
    return -EFAULT;

  /* activation frame of function(param): return address and param */
  DWord *user_stack = (DWord *)p.stack - 2;
  if (!access_ok(VERIFY_WRITE, user_stack, 2 * sizeof(DWord)))
    return -EFAULT;

  int frame = alloc_frame();
  if (frame == -1)
    return -ENOMEM;

  union task_union *thread = (union task_union *)(frame << 12);
  set_ss_pag(get_PT(parent), frame, frame, 0);

  /* same process: PID, page directory and quantum come with the copy */
  copy_data(parent, thread, sizeof(union task_union));

  thread->task.TID = next_tid++;
  thread->task.state = ST_READY;
  thread->task.pending_chars = 0;
  thread->task.errno = 0;
  list_add_tail(&thread->task.threads, &parent->threads);

  user_stack[0] = 0; /* return address: never used, it must call exit_thread */
  user_stack[1] = (DWord)p.param;

  /* return to user mode at function, on the new user stack */
  thread->stack[KERNEL_STACK_SIZE - 5] = (DWord)p.function; /* user eip */
  thread->stack[KERNEL_STACK_SIZE - 2] = (DWord)user_stack; /* user esp */

  /* first task_switch returns through ret_from_fork, like fork's child */
  thread->stack[KERNEL_STACK_SIZE - 17] = (DWord)ret_from_fork;
  thread->stack[KERNEL_STACK_SIZE - 18] = 0; /* fake ebp */
  thread->task.kernel_esp = (DWord)&thread->stack[KERNEL_STACK_SIZE - 18];

  list_add_tail(&thread->task.list, &ready_queue);

  return thread->task.TID;
}

int sys_gettime(void) { return zeos_ticks; }

int sys_getpid(void) { return current()->PID; }

struct malloc_params {
  int size;
};

int sys_malloc(void *params) {
  struct malloc_params p;
  int idx, i;

  if (!access_ok(VERIFY_READ, params, sizeof(p)))
    return -EFAULT;
  copy_from_user(params, &p, sizeof(p));

  if (p.size <= 0)
    return -EINVAL;
  int n = (p.size + sizeof(int) + PAGE_SIZE - 1) / PAGE_SIZE;

  page_table_entry *usr_pt = get_user_PT(current());

  for (idx = HEAP_FIRST_PAG; idx + n <= HEAP_LAST_PAG; idx++) {
    for (i = 0; i < n && !usr_pt[idx + i].bits.present; i++)
      ;
    if (i == n)
      break;
    idx += i;
  }
  if (idx + n > HEAP_LAST_PAG)
    return -ENOMEM;

  for (i = 0; i < n; i++) {
    int frame = alloc_frame();
    /* rollback */
    if (frame == -1) {
      while (--i >= 0) {
        free_frame(get_frame(usr_pt, idx + i));
        del_ss_pag(usr_pt, idx + i);
      }
      return -ENOMEM;
    }
    set_ss_pag(usr_pt, idx + i, frame, 1);
  }

  DWord *page = (DWord *)USER_PAG_ADDR(idx);
  for (i = 0; i < n * PAGE_SIZE / sizeof(DWord); i++)
    page[i] = 0;

  int *block = (int *)page;
  block[0] = p.size;
  return (int)(block + 1);
}

struct free_params {
  void *addr;
};

int sys_free(void *params) {
  struct free_params p;
  int i;

  if (!access_ok(VERIFY_READ, params, sizeof(p)))
    return -EFAULT;
  copy_from_user(params, &p, sizeof(p));

  unsigned int addr = (unsigned int)p.addr - sizeof(int);
  unsigned int idx = USER_ADDR_PAG(addr);

  if (addr & (PAGE_SIZE - 1))
    return -EINVAL;
  if (idx < HEAP_FIRST_PAG || idx >= HEAP_LAST_PAG)
    return -EINVAL;

  page_table_entry *usr_pt = get_user_PT(current());

  if (!usr_pt[idx].bits.present)
    return -EINVAL;

  int size = *(int *)addr;
  if (size <= 0 || size > (HEAP_LAST_PAG - idx) * PAGE_SIZE - sizeof(int))
    return -EINVAL;
  int n = (size + sizeof(int) + PAGE_SIZE - 1) / PAGE_SIZE;

  for (i = 0; i < n; i++)
    if (!usr_pt[idx + i].bits.present)
      return -EINVAL;

  for (i = 0; i < n; i++) {
    free_frame(get_frame(usr_pt, idx + i));
    del_ss_pag(usr_pt, idx + i);
  }
  set_cr3(get_DIR(current())); /* flush TLB */
  return 0;
}
