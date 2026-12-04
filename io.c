/*
 * io.c - 
 */

#include <io.h>

#include <types.h>

#include <hardware.h>

/**************/
/** Screen  ***/
/**************/

#define NUM_COLUMNS 80
#define NUM_ROWS    25

#define SCREEN_BASE  0xb8000
#define BLANK_CELL   0x0200   /* space */

Byte x, y=19;

/* Atributo de color dinámico (inicializado a 0x0200: verde sobre negro) */
Word current_color = 0x0200;

/* Estados de la maquina de estados ANSI */
#define STATE_NORMAL  0
#define STATE_ESC     1
#define STATE_ARG     2

int scr_state = STATE_NORMAL;
int arg1 = 0;
int arg2 = 0;
int current_arg = 1;

static void delete_char_at(Byte px, Byte py)
{
  if (px < NUM_COLUMNS && py < NUM_ROWS && px >= 0 && py >= 0) {
    Word *screen = (Word *)SCREEN_BASE;
    screen[py * NUM_COLUMNS + px] = (current_color & 0xFF00) | ' ';
  }
}

static void scroll_up(void)
{
  Word *screen = (Word *)SCREEN_BASE;
  int i;

  for (i = 0; i < (NUM_ROWS - 1) * NUM_COLUMNS; i++)
    screen[i] = screen[i + NUM_COLUMNS];

  for (i = (NUM_ROWS - 1) * NUM_COLUMNS; i < NUM_ROWS * NUM_COLUMNS; i++)
    screen[i] = BLANK_CELL;
}

static void newline(void)
{
  x = 0;
  if (y >= NUM_ROWS - 1)
    scroll_up();
  else
    y++;
}

void printc(char c)
{
  bochs_out(c);

  switch (scr_state) {
    case STATE_NORMAL:
      if (c == '\033') {          /* Carácter de Escape (ASCII 27 / 0x1B) */
        scr_state = STATE_ESC;
      }
      else if (c == '\n') {
        newline();
      }
      else if (c == '\b') {     /* Borrar carácter en la posición actual */
        delete_char_at(x, y);
      }
      else {
        /* Imprimir carácter con el color activo */
        Word ch = (Word) (c & 0x00FF) | (current_color & 0xFF00);
        Word *screen = (Word *)SCREEN_BASE;
        screen[y * NUM_COLUMNS + x] = ch;
        
        if (++x >= NUM_COLUMNS)
          newline();
      }
      break;

    case STATE_ESC:
      if (c == '[') {
        scr_state = STATE_ARG;  /* Inicio de secuencia \033[ */
        arg1 = 0;
        arg2 = 0;
        current_arg = 1;
      } else {
        scr_state = STATE_NORMAL;
      }
      break;

    case STATE_ARG:
      if (c >= '0' && c <= '9') {
        /* Acumular números de los argumentos */
        if (current_arg == 1) arg1 = arg1 * 10 + (c - '0');
        else arg2 = arg2 * 10 + (c - '0');
      }
      else if (c == ';') {
        /* Separador entre argumento 1 y argumento 2 */
        current_arg = 2;
      }
      else if (c == 'f') {
        /* Comando 'f': Mover cursor a (fila = arg1, columna = arg2) */
        if (arg1 < NUM_ROWS) y = (Byte)arg1;
        if (arg2 < NUM_COLUMNS) x = (Byte)arg2;
        scr_state = STATE_NORMAL;
      }
      else if (c == 'm') {
        /* Comando 'm': Cambiar color (arg1 = texto, arg2 = fondo) */
        Byte fg = (Byte)(arg1 & 0x0F);
        Byte bg = (Byte)(arg2 & 0x07);
        current_color = (Word)(((bg << 4) | fg) << 8);
        scr_state = STATE_NORMAL;
      }
      else if (c == 'X') {
        /* Comando 'X': Borrar la celda actual */
        delete_char_at(x, y);
        scr_state = STATE_NORMAL;
      }
      else {
        scr_state = STATE_NORMAL;
      }
      break;
  }
}

void printc_xy(Byte mx, Byte my, char c)
{
  Word *screen = (Word *)SCREEN_BASE;

  if (mx >= NUM_COLUMNS || my >= NUM_ROWS || c == '\n')
    return;

  bochs_out(c);
  screen[my * NUM_COLUMNS + mx] = (Word) (c & 0x00FF) | 0x0200;
}

void printk(char *string)
{
  int i;
  for (i = 0; string[i]; i++)
    printc(string[i]);
}
