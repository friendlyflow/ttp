/* ownenum, unit a (liblzma's stream_encoder.c): a typedef of an anonymous struct
   named lzma_stream_coder, its first field an anonymous enum.
   Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
   software under the GNU General Public License, version 3; no warranty.  */
typedef struct {
  enum { SEQ_STREAM_HEADER, SEQ_BLOCK_INIT, SEQ_BLOCK_HEADER } sequence;
  int n;
} lzma_stream_coder;
int a_run (void)
{
  lzma_stream_coder c = { SEQ_BLOCK_HEADER, 0 };
  return c.sequence * 10 + SEQ_BLOCK_INIT;
}
