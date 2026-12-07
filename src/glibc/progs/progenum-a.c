/* Two units' named enums of one tag and other constants, none of another
   value than the other unit's (OpenSSL's apps: each its own enum
   OPTION_choice { OPT_COMMON, OPT_V, ... }, ciphers.c's OPT_V a name
   asn1parse.c's has not: ttpc "unknown name: OPT_V"): the second unit's
   enum its own, its constants named with it.
   Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
   software under the GNU General Public License, version 3; no warranty.  */
#include <stdio.h>
typedef enum choice { C_ERR = -1, C_EOF = 0, C_HELP, C_IN, C_OUT } CHOICE;
int b_main (int);
static int a_main (int o)
{
  CHOICE c = (CHOICE) o;
  switch (c) {
  case C_HELP: return 10;
  case C_IN: return 11;
  case C_OUT: return 12;
  default: return 0;
  }
}
int main (void)
{
  int i;
  for (i = 0; i < 5; i++) printf ("%d %d\n", a_main (i), b_main (i));
  printf ("%d %d\n", (int) C_OUT, (int) sizeof (CHOICE));
  return 0;
}
