#include <libc.h>

#define MAX_BULLETS 5
#define MAX_ENEMIES 5
#define FRAME_TICKS 30

struct obj {
	int x, y;
	int active;
};

/* Estado compartido entre el hilo de teclado y el principal */
int player_y = 12;
int shoot_req = 0;
int game_over = 0;
int score = 0;

int sem_mutex;
int sem_done;

int print(const char *msg)
{
	return write(1, msg, strlen(msg));
}

void gotoxy(int row, int col)
{
	char s[15];
	int i = 0;

	s[i++] = '\033';
	s[i++] = '[';
	itoa(row, s + i);
	i += strlen(s + i);
	s[i++] = ';';
	itoa(col, s + i);
	i += strlen(s + i);
	s[i++] = 'f';

	write(1, s, i);
}

void draw_char(int row, int col, char *color, char c)
{
	char b[16];

	b = c;
	b[17] = '\0';
	gotoxy(row, col);
	print(color);
	print(b);
}

void clear_screen(void)
{
	char line[18];
	int r, i;

	for (i = 0; i < 79; i++)
		line[i] = ' ';
	line[19] = '\0';

	print("\033[2;0m");
	for (r = 0; r < 25; r++) {
		gotoxy(r, 0);
		print(line);
	}
}

/* Hilo 1: lee teclas de forma bloqueante */
void keyboard_thread(void *arg)
{
	char c;

	while (!game_over) {
		if (read(&c, 1) > 0) {
			semWait(sem_mutex);
			if (c == 'w' && player_y > 1)
				player_y--;
			else if (c == 's' && player_y < 23)
				player_y++;
			else if (c == ' ')
				shoot_req = 1;
			else if (c == 'q')
				game_over = 1;
			semSignal(sem_mutex);
		}
	}

	semSignal(sem_done);
	exit_thread();
}

/* Hilo 2 (main): mueve disparos/enemigos, detecta choques y dibuja */
int __attribute__((__section__(".text.main"))) main(void)
{
	struct obj bullets[MAX_BULLETS];
	struct obj *enemies[MAX_ENEMIES];
	char *kbd_stack = malloc(4096);
	int prev_y = player_y;
	int tick = 0, i, j, t;
	char sc[20];

	for (i = 0; i < MAX_BULLETS; i++)
		bullets[i].active = 0;
	for (i = 0; i < MAX_ENEMIES; i++)
		enemies[i] = NULL;

	sem_mutex = semCreate(1);
	sem_done = semCreate(0);

	clear_screen();
	gotoxy(0, 0);
	print("\033[15;0mPuntos: 0   [w/s: mover | espacio: disparar | q: salir]");

	create_thread(keyboard_thread, kbd_stack + 4096, NULL);

	while (1) {
		t = gettime();

		/* 1. Leer entrada del jugador de forma segura */
		semWait(sem_mutex);
		if (game_over) {
			semSignal(sem_mutex);
			break;
		}
		if (prev_y != player_y) {
			draw_char(prev_y, 2, "\033[2;0m", ' ');
			prev_y = player_y;
		}
		if (shoot_req) {
			for (i = 0; i < MAX_BULLETS; i++) {
				if (!bullets[i].active) {
					bullets[i].active = 1;
					bullets[i].x = 3;
					bullets[i].y = prev_y;
					break;
				}
			}
			shoot_req = 0;
		}
		semSignal(sem_mutex);

		draw_char(prev_y, 2, "\033[10;0m", '>');

		/* 2. Mover disparos hacia la derecha */
		for (i = 0; i < MAX_BULLETS; i++) {
			if (!bullets[i].active)
				continue;
			draw_char(bullets[i].y, bullets[i].x, "\033[2;0m", ' ');
			bullets[i].x++;
			if (bullets[i].x >= 78)
				bullets[i].active = 0;
			else
				draw_char(bullets[i].y, bullets[i].x, "\033[14;0m", '-');
		}

		/* 3. Crear (malloc) y mover enemigos */
		if (tick % 10 == 0) {
			for (i = 0; i < MAX_ENEMIES; i++) {
				if (enemies[i] == NULL) {
					enemies[i] = (struct obj *)malloc(sizeof(struct obj));
					if (enemies[i] != NULL) {
						enemies[i]->x = 77;
						enemies[i]->y = 1 + ((tick * 7 + i * 5) % 23);
						enemies[i]->active = 1;
					}
					break;
				}
			}
		}

		if (tick % 3 == 0) {
			for (i = 0; i < MAX_ENEMIES; i++) {
				if (enemies[i] == NULL)
					continue;
				draw_char(enemies[i]->y, enemies[i]->x, "\033[2;0m", ' ');
				enemies[i]->x--;
				if (enemies[i]->x <= 1) {
					free((char *)enemies[i]);
					enemies[i] = NULL;
				}
			}
		}

		/* 4. Colisiones (enemigo-nave y bala-enemigo) */
		for (i = 0; i < MAX_ENEMIES; i++) {
			if (enemies[i] == NULL)
				continue;

			if (enemies[i]->x == 2 && enemies[i]->y == prev_y) {
				semWait(sem_mutex);
				game_over = 1;
				semSignal(sem_mutex);
			}

			for (j = 0; j < MAX_BULLETS; j++) {
				if (bullets[j].active &&
				    bullets[j].y == enemies[i]->y &&
				    bullets[j].x >= enemies[i]->x) {
					draw_char(bullets[j].y, bullets[j].x, "\033[2;0m", ' ');
					bullets[j].active = 0;
					free((char *)enemies[i]);
					enemies[i] = NULL;
					score++;
					itoa(score, sc);
					gotoxy(0, 8);
					print("\033[15;0m");
					print(sc);
					break;
				}
			}

			if (enemies[i] != NULL)
				draw_char(enemies[i]->y, enemies[i]->x, "\033[12;0m", '<');
		}

		tick++;
		while (gettime() - t < FRAME_TICKS);
	}

	gotoxy(12, 24);
	print("\033[12;0mGAME OVER! Pulsa una tecla para terminar.");

	semWait(sem_done);
	semDestroy(sem_mutex);
	semDestroy(sem_done);

	while (1);
}