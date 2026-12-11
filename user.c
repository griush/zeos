#include <libc.h>

char buff[24];
int result;

void hex_to_str(unsigned int val, char *buf) {
  const char digits[] = "0123456789ABCDEF";
  int i;
  for (i = 7; i >= 0; i--) {
    buf[i] = digits[val & 0xF];
    val >>= 4;
  }
  buf[8] = '\0';
}

int print(const char *msg) { return write(1, msg, strlen(msg)); }

/* ---- threads test ---- */

#define EBADF 9
#define EFAULT 14

int reader_done = 0;
int step = 0;

/* reads from the keyboard while main keeps working */
void reader_thread(void *arg) {
  char b[5];

  print((char *)arg);
  int n = read(b, 5);
  print("[THREAD] Leido: ");
  write(1, b, n);
  print("\n");

  reader_done = 1;
  exit_thread();
}

void errno_thread(void *arg) {
  write(5, "x", 1); /* fails with EBADF */
  step = 1;
  while (step != 2)
    ; /* main fails with a different error */

  if (errno == EBADF)
    print("[THREAD] errno propio OK\n");
  else
    print("[THREAD] errno MAL\n");

  step = 3;
  exit_thread();
}

void test_threads(void) {
  /* stacks are never freed: a thread may still be using its stack
   * inside exit_thread when main sees the flag */
  char *stack1 = malloc(4096);
  char *stack2 = malloc(4096);

  create_thread(reader_thread, stack1 + 4096,
                "[THREAD] Escribe 5 caracteres:\n");

  int last = gettime();
  while (!reader_done) {
    if (gettime() - last > 1000) {
      print("[MAIN] sigo trabajando...\n");
      last = gettime();
    }
  }

  create_thread(errno_thread, stack2 + 4096, NULL);
  while (step != 1)
    ;
  read(NULL, 1); /* fails with EFAULT */
  step = 2;
  while (step != 3)
    ;

  if (errno == EFAULT)
    print("[MAIN] errno propio OK\n");
  else
    print("[MAIN] errno MAL\n");
}

/* ---- malloc test ---- */

void ok(int cond, char *msg) {
  print(cond ? "[OK]  " : "[MAL] ");
  print(msg);
  print("\n");
}

void test_malloc(void) {
  char *a = malloc(10);
  ok(a != NULL, "malloc(10)");
  a[0] = 'x';
  a[9] = 'y';
  ok(a[0] == 'x' && a[9] == 'y', "escribir y leer en a");

  int f = fork();
  if (f == 0) {
    a[0] = 'b';
    ok(a[0] == 'b', "MALLOC HIJO: a[0] == 'b'");
    exit();
  } else {
    a[0] = 'c';
    ok(a[0] == 'c', "MALLOC PADRE: a[0] == 'c'");
  }

  char *big = malloc(3 * 4096); /* more than one page */
  ok(big != NULL, "malloc(3 paginas)");
  big[0] = 1;
  big[3 * 4096 - 1] = 2; /* touch first and last byte */
  ok(big[0] == 1 && big[3 * 4096 - 1] == 2, "primer y ultimo byte de big");

  ok(malloc(0) == NULL, "malloc(0) -> NULL");
  ok(free(a + 1) < 0, "free de un puntero que no es de malloc falla");

  ok(free(a) == 0, "free(a)");
  char *c = malloc(10);
  ok(c == a, "malloc reutiliza el hueco de a");

  ok(free(big) == 0, "free(big)");
  ok(free(c) == 0, "free(c)");
}

int __attribute__((__section__(".text.main"))) main(void) {
  char buf[9];

  test_malloc();
  test_threads();

  print("\nEscribe 5 caracteres por teclado para continuar:\n");

  char read_buf[32];
  int bytes_leidos = read(read_buf, 5);

  if (bytes_leidos > 0) {
    print("Has escrito: ");
    write(1, read_buf, bytes_leidos);
    print("\n");
  } else {
    print("Error en sys_read\n");
  }

  print("\nEjecutando fork()...\n");

  int pid = fork();
  if (pid < 0) {
    print("Error al ejecutar fork()\n");
  }

  if (pid == 0) {
    print("[HIJO] Esperando 3 teclas...\n");
    char child_buf[10];
    int ret_hijo = read(child_buf, 3);
    if (ret_hijo > 0) {
      print("[HIJO] Leido con exito: ");
      write(1, child_buf, ret_hijo);
      print("\n[HIJO] Finalizando...\n");
    }
    exit();
  } else {
    print("[PADRE] Esperando 3 teclas...\n");
    char parent_buf[10];
    int ret_padre = read(parent_buf, 3);
    if (ret_padre > 0) {
      print("[PADRE] Leido con exito: ");
      write(1, parent_buf, ret_padre);
      print("\n[PADRE] Finalizando...\n");
    }
  }

  print("Type long buffer (70 chars): ");
  char rd_buf2[70];
  int b = read(rd_buf2, 70);
  write(1, rd_buf2, b);
  print("\n");

  while (1) {
    /* Bucle infinito final */
  }
}
