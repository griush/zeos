#include <libc.h>

int print(const char *s)
{
	return write(1, s, strlen(s));
}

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
	int r, i;

	color(2, 0);
	for (r = 0; r < 25; r++) {
		gotoxy(r, 0);
		for (i = 0; i < 79; i++) print(" ");
	}

	print("\033[2;10f\033[14;0mProva posicio (2,10) en groc");
	print("\033[4;20f\033[15;1mText blanc amb fons blau");
	print("\033[6;10f\033[4;0mText en vermell");

	print("\033[2;0m");
	//color(2,0);

	print("\033[8;10fABCDE");
	print("\033[8;12f\033[X");   
	print("\033[8;14f\b");       

	while (1);
}