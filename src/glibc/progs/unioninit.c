/* A union in a struct's global item, set by two designators into one of
   its members, .u.range.min and .u.range.max (xz's string_conversion.c
   option_map: lzma_str_to_filters took lc's max as 0, test_filter_str):
   csema puts the union's member back in its own place when the second
   designator comes, the member designated last held.
   Copyright (C) 2026 Nico Verrijdt. This file is part of ttp. It is free
   software under the GNU General Public License, version 3; no warranty.  */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

typedef struct { char name[12]; uint32_t value; } name_value_map;
static const name_value_map mode_map[] = { { "fast", 1 }, { "normal", 2 }, { "", 0 } };
typedef struct {
  char name[12];
  uint8_t type;
  uint8_t flags;
  uint16_t offset;
  union {
    const name_value_map *map;
    struct { uint32_t min; uint32_t max; } range;
  } u;
} option_map;
typedef struct { uint32_t dict_size; uint32_t lc, lp, pb; int mode; } opts;
static const option_map optmap12[] = {
  { .name = "preset", .type = 3 },
  { .name = "dict", .flags = 2, .offset = __builtin_offsetof (opts, dict_size), .u.range.min = 4096, .u.range.max = (UINT32_C(1) << 30) + (UINT32_C(1) << 29) },
  { .name = "lc", .offset = __builtin_offsetof (opts, lc), .u.range.min = 0, .u.range.max = 4 },
  { .name = "lp", .offset = __builtin_offsetof (opts, lp), .u.range.min = 0, .u.range.max = 4 },
  { .name = "pb", .offset = __builtin_offsetof (opts, pb), .u.range.min = 0, .u.range.max = 4 },
  { .name = "mode", .type = 1, .flags = 1, .offset = __builtin_offsetof (opts, mode), .u.map = mode_map },
};
static int find (const char *s, size_t name_len, const option_map *const optmap, const size_t optmap_size)
{
  size_t i = 0;
  while (1) {
    if (i == optmap_size) return -1;
    if (memcmp (s, optmap[i].name, name_len) == 0 && optmap[i].name[name_len] == '\0') break;
    ++i;
  }
  printf ("%s: i %d type %u flags %u offset %u", s, (int) i, optmap[i].type, optmap[i].flags, optmap[i].offset);
  if (optmap[i].flags & 1) printf (" map %s\n", optmap[i].u.map[1].name);
  else printf (" min %u max %u\n", optmap[i].u.range.min, optmap[i].u.range.max);
  return (int) i;
}
int main (void)
{
  const char *names[] = { "preset", "dict", "lc", "lp", "pb", "mode" };
  int k, s = 0;
  for (k = 0; k < 6; k++) s += find (names[k], strlen (names[k]), optmap12, sizeof optmap12 / sizeof optmap12[0]);
  printf ("%d %d\n", s, (int) sizeof (option_map));
  return 0;
}
