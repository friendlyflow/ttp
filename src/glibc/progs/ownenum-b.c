/* ownenum, unit b (liblzma's stream_decoder_mt.c): a struct of the tag
   lzma_stream_coder (unit a's typedef's name), used through a pointer before
   its definition, its first field an anonymous enum of a constant of its own
   (SEQ_ERROR): the unit's own record, its field's enum its own too; main.
   Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
   software under the GNU General Public License, version 3; no warranty.  */
#include <stdio.h>
struct worker { struct lzma_stream_coder *coder; int id; };
struct lzma_stream_coder {
  enum { SEQ_STREAM_HEADER, SEQ_BLOCK_INIT, SEQ_BLOCK_HEADER, SEQ_ERROR } sequence;
  long pos;
};
extern int a_run (void);
static int b_run (struct worker *w)
{
  w->coder->sequence = SEQ_ERROR;
  return w->coder->sequence * 10 + (w->coder->sequence == SEQ_ERROR);
}
int main (void)
{
  struct lzma_stream_coder c = { SEQ_STREAM_HEADER, 0 };
  struct worker w = { &c, 1 };
  printf ("a: %d\nb: %d\n", a_run (), b_run (&w));
  return 0;
}
