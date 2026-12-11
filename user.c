#include <libc.h>

int s0, s1;
int suma = 0;
int err_destroy = 0;

void print(char *s)
{
	write(1, s, strlen(s));
}

void hijo_sync(void *arg)
{
	int i;
	for (i = 0; i < 10000; i++);
	err_destroy = semDestroy(s0); /* Debe fallar (-1): no lo creo el */
	semSignal(s0);                /* Despierta a main */
	exit_thread();
}

void hijo_suma(void *arg)
{
	int i;
	for (i = 0; i < 500; i++) {
		semWait(s1);
		suma++;
		semSignal(s1);
	}
	semSignal(s0);
	exit_thread();
}

int __attribute__ ((__section__(".text.main")))
  main(void)
{
	char *st1 = malloc(4096) + 4096;
	char *st2 = malloc(4096) + 4096;
	int ids[40];
	int n = 0, i;

	/* 1. IDs reservados (< 100000) o inexistentes */
	if (semWait(0) == -1 && semWait(99999) == -1 &&
	    semSignal(100000) == -1 && semDestroy(100000) == -1)
		print("OK 1: IDs invalidos/reservados rechazados\n");
	else
		print("FAIL 1\n");

	/* 2. Creacion (>= 100000), bloqueo/desbloqueo y permiso de semDestroy */
	s0 = semCreate(0);
	create_thread(hijo_sync, st1, NULL);
	semWait(s0);

	if (s0 >= 100000 && err_destroy == -1)
		print("OK 2: semCreate, wait/signal y permiso destroy\n");
	else
		print("FAIL 2\n");

	/* 3. Exclusion mutua (initial_value = 1) */
	s1 = semCreate(1);
	create_thread(hijo_suma, st1, NULL);
	create_thread(hijo_suma, st2, NULL);
	semWait(s0);
	semWait(s0);

	if (suma == 1000)
		print("OK 3: exclusion mutua correcta\n");
	else
		print("FAIL 3\n");

	/* 4. Destruccion valida y uso posterior */
	if (semDestroy(s1) == 0 && semWait(s1) == -1 && semSignal(s1) == -1 &&
	    semDestroy(s1) == -1 && semDestroy(s0) == 0)
		print("OK 4: semDestroy e invalidacion posterior\n");
	else
		print("FAIL 4\n");

	/* 5. Llenar la tabla de semaforos (sin memoria/espacio) */
	while (n < 40 && (ids[n] = semCreate(1)) != -1)
		n++;
	if (n > 0 && n < 40 && ids[n] == -1)
		print("OK 5: limite de tabla controlado\n");
	else
		print("FAIL 5\n");

	for (i = 0; i < n; i++)
		semDestroy(ids[i]);

	while (1);
}