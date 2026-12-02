#include <libc.h>

char buff[24];
int pid;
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

/* ===================== MALLOC / FREE ===================== */

extern int errno;

#define PAGE 4096
#define MAX_HEAP 1024           /* > heap slots (996), never overflows */

char *heap_ptrs[MAX_HEAP];
int fails;

void print_int(int n)
{
	char b[12];
	itoa(n, b);
	print(b);
}

void print_hex(unsigned int n)
{
	char b[9];
	hex_to_str(n, b);
	print("0x");
	print(b);
}

void check(int cond, const char *msg)
{
	print(cond ? "  [OK]   " : "  [FAIL] ");
	print(msg);
	print("\n");
	if (!cond) fails++;
}

int str_eq(const char *a, const char *b)
{
	while (*a && *a == *b) { a++; b++; }
	return *a == *b;
}

void str_cpy(char *dst, const char *src)
{
	while ((*dst++ = *src++));
}

void wait_ticks(int n)
{
	int t = gettime();
	while (gettime() - t < n);
}

/* malloc pages until it fails; returns how many it got */
int fill_heap(void)
{
	int n = 0;
	while (n < MAX_HEAP && (heap_ptrs[n] = malloc(PAGE)) != NULL)
		n++;
	return n;
}

void empty_heap(int n)
{
	while (n > 0)
		free(heap_ptrs[--n]);
}

void test_malloc(void)
{
	int i, ok;

	fails = 0;
	print("\n=== TEST MALLOC/FREE ===\n");

	/* baseline: how many pages can we get with an empty heap */
	int n_ini = fill_heap();
	int err_full = errno;
	empty_heap(n_ini);
	print("  paginas disponibles al inicio: ");
	print_int(n_ini);
	print("\n");
	check(n_ini > 0, "malloc hasta agotar devuelve alguna pagina");
	check(err_full == 12, "al agotar, errno = ENOMEM");

	print("[1] malloc basico\n");
	char *a = malloc(10);
	char *b = malloc(PAGE);
	print("  a = "); print_hex((unsigned)a);
	print("  b = "); print_hex((unsigned)b); print("\n");
	check(a != NULL && b != NULL, "malloc(10) y malloc(4096) no devuelven NULL");
	check(((int)a & (PAGE - 1)) == 0 && ((int)b & (PAGE - 1)) == 0,
	      "direcciones alineadas a pagina");
	check(a != b, "direcciones distintas");
	check((unsigned)a >= 0x400000 + 28 * PAGE, "direccion por encima de datos+codigo");

	print("[2] contenido\n");
	ok = 1;
	for (i = 0; i < PAGE; i++) if (b[i] != 0) ok = 0;
	check(ok, "pagina nueva a cero");
	for (i = 0; i < PAGE; i++) b[i] = (char)(i * 7);
	ok = 1;
	for (i = 0; i < PAGE; i++) if (b[i] != (char)(i * 7)) ok = 0;
	check(ok, "escribir y leer la pagina entera");

	print("[3] syscalls con buffer del heap\n");
	str_cpy(a, "  (texto escrito desde el heap)\n");
	check(write(1, a, strlen(a)) == strlen(a), "write() desde un buffer del heap");

	print("[4] tamanos invalidos\n");
	check(malloc(0) == NULL && errno == 22, "malloc(0) -> NULL, EINVAL");
	check(malloc(PAGE + 1) == NULL && errno == 22, "malloc(4097) -> NULL, EINVAL");
	check(malloc(-5) == NULL && errno == 22, "malloc(-5) -> NULL, EINVAL");

	print("[5] free invalidos\n");
	check(free((void *)0x400000) == -1, "free de pagina de datos -> -1");
	check(free((void *)(0x400000 + 20 * PAGE)) == -1, "free de pagina de codigo -> -1");
	check(free(a + 1) == -1, "free de direccion no alineada -> -1");
	check(free((void *)(0x400000 + 1000 * PAGE)) == -1, "free de pagina no reservada -> -1");
	check(free((void *)0x10000) == -1, "free de direccion del kernel -> -1");
	check(free(NULL) == -1, "free(NULL) -> -1");

	print("[6] free y reutilizacion\n");
	check(free(a) == 0, "free(a) -> 0");
	check(free(a) == -1, "doble free(a) -> -1");
	char *c = malloc(1);
	check(c == a, "el siguiente malloc reutiliza el hueco de a");

	print("[7] fork copia el heap\n");
	str_cpy(c, "padre");
	int p = fork();
	if (p == 0) {
		check(str_eq(c, "padre"), "[HIJO] ve la copia del heap del padre");
		check(b[100] == (char)(100 * 7), "[HIJO] ve el contenido de b");
		str_cpy(c, "hijo");
		check(str_eq(c, "hijo"), "[HIJO] puede escribir en su heap");
		exit();
	}
	check(p > 0, "fork() con heap funciona");
	wait_ticks(100);        /* let the child run and exit */
	check(str_eq(c, "padre"), "[PADRE] su heap no cambia por el hijo");

	free(b);
	free(c);

	print("[8] fork sin memoria para copiar el heap\n");
	int n = fill_heap();
	/* enough for fork's fixed frames (task, dir, PT, data), not for the heap copy */
	for (i = 0; i < 30 && n > 0; i++)
		free(heap_ptrs[--n]);
	p = fork();
	if (p == 0) exit();     /* should not happen */
	check(p == -1 && errno == 12, "fork() -> -1, ENOMEM");
	empty_heap(n);

	print("[9] sin fugas\n");
	int n_fin = fill_heap();
	empty_heap(n_fin);
	print("  paginas disponibles al final: ");
	print_int(n_fin);
	print("\n");
	check(n_fin == n_ini, "mismas paginas que al inicio (free, exit, fork fallido)");

	print(fails == 0 ? "=== MALLOC: TODO OK ===\n" : "=== MALLOC: HAY FALLOS ===\n");
}

int __attribute__ ((__section__(".text.main")))
  main(void)
{
	char buf[9];

	test_malloc();

	print("\n=== TEST READ DE ZEOS ===\nPID actual: ");
	hex_to_str(getpid(), buf);
	print(buf);
	print("\n");

	print("\n[PRUEBA 1] Escribe 5 caracteres por teclado para continuar:\n");

	char read_buf[32];
	int bytes_leidos = read(read_buf, 5);

	if (bytes_leidos > 0) {
		print("¡Desbloqueado! Has escrito: ");
		write(1, read_buf, bytes_leidos);
		print("\n");
	} else {
		print("Error en sys_read\n");
	}

	print("\n[PRUEBA 2] Ejecutando fork()...\n");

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

	print("[PRUEBA 3] Type long buffer (70 chars): ");
	char rd_buf2[70];
	int b = read(rd_buf2, 70);
	write(1, rd_buf2, b);
	print("\n");

	while(1) {
		/* Bucle infinito final */
	}
}
