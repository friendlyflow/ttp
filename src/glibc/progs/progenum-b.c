/* progenum's second unit: its enum choice of other constants (C_V, C_UPPER_V
   names the first's has not), C_HELP of the same value.
   Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
   software under the GNU General Public License, version 3; no warranty.  */
typedef enum choice { C_ERR = -1, C_EOF = 0, C_HELP, C_V, C_UPPER_V, C_S } CHOICE;
int b_main (int o)
{
  CHOICE c = (CHOICE) o;
  switch (c) {
  case C_HELP: return 20;
  case C_V: return 21;
  case C_UPPER_V: return 22;
  case C_S: return 23;
  default: return C_S * 100;
  }
}
