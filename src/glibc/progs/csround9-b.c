/* Copyright (C) 2026 Nico Verrijdt
   This file is part of ttp. It is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, version 3 of the License.
   It comes with no warranty. See the file LICENSE for the full text.  */
/* csround9's b, an archive member: twin declared under the asm label
   twin64, as support/timespec.h does in the -time64 units; its definition
   is twin64, called through call_twin64.  */
int twin (int x) __asm__ ("twin64");

int
twin (int x)
{
  return x + 64;
}

int
call_twin64 (int x)
{
  return twin (x);
}
