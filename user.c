#include <libc.h>

char buff[24];
int result;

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

int print(const char *msg) {
	return write(1, msg, strlen(msg));
}

/* ---- threads test ---- */

#define EBADF  9
#define EFAULT 14

int reader_done = 0;
int step = 0;

/* reads from the keyboard while main keeps working */
void reader_thread(void *arg)
{
	char b[5];

	print((char *)arg);
	int n = read(b, 5);
	print("[THREAD] Leido: ");
	write(1, b, n);
	print("\n");

	reader_done = 1;
	exit_thread();
}

void errno_thread(void *arg)
{
	write(5, "x", 1);            /* fails with EBADF */
	step = 1;
	while (step != 2) ;          /* main fails with a different error */

	if (errno == EBADF) print("[THREAD] errno propio OK\n");
	else                print("[THREAD] errno MAL\n");

	step = 3;
	exit_thread();
}

void test_threads(void)
{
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
	while (step != 1) ;
	read(NULL, 1);               /* fails with EFAULT */
	step = 2;
	while (step != 3) ;

	if (errno == EFAULT) print("[MAIN] errno propio OK\n");
	else                 print("[MAIN] errno MAL\n");
}

int __attribute__ ((__section__(".text.main")))
  main(void)
{
	char buf[9];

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

	while(1) {
		/* Bucle infinito final */
	}
}
