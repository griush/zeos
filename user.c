#include <libc.h>

#define PROMPT "zeos> "

int print(const char *s) { return write(1, s, strlen(s)); }

/* \033[a;b<cmd> */
void esc(int a, int b, char cmd)
{
	char s[16], n[8];
	int i = 0, j;
	s[i++] = '\033'; s[i++] = '[';
	itoa(a, n); for (j = 0; n[j]; j++) s[i++] = n[j];
	s[i++] = ';';
	itoa(b, n); for (j = 0; n[j]; j++) s[i++] = n[j];
	s[i++] = cmd;
	write(1, s, i);
}

void gotoxy(int row, int col) { esc(row, col, 'f'); }
void color(int fg, int bg)    { esc(fg, bg, 'm'); }

int __attribute__ ((__section__(".text.main")))
  main(void)
{
	int r, i, row, col;
	char c;

	color(2, 0);
	for (r = 0; r < 25; r++) {
		gotoxy(r, 0);
		for (i = 0; i < 79; i++) print(" ");
	}

	color(14, 0);
	gotoxy(1, 33); print("Bienvenido a ZeOS");

	gotoxy(3, 24);
	for (i = 0; i < 8; i++) {
		color(15, i);
		print("    ");
	}

	row = 5;
	col = strlen(PROMPT);
	color(10, 0);
	gotoxy(row, 0); print(PROMPT);
	color(15, 0);

	while (1) {
		if (read(&c, 1) <= 0) continue;

		if (c == '\n') {
			print("\n");
			if (row < 24) row++;
			col = strlen(PROMPT);
			color(10, 0); print(PROMPT); color(15, 0);
		}
		else if (c == '\b') {
			if (col > strlen(PROMPT)) {
				col--;
				gotoxy(row, col);
				print("\b");
			}
		}
		else if (col < 79) {
			write(1, &c, 1);
			col++;
		}
	}
}
