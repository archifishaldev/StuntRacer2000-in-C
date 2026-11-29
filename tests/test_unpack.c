/* test_unpack.c -- tests of the ,154 unpacker */

/* Unpack Code/DashBd2 and compare with the bytes Arculator held in memory
 * (orig/dumps/dump00_log.bin at 0x68C44). Skips if the files are absent. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/unpack.h"

static uint8_t *slurp(const char *path, size_t *len)
{
  FILE    *f;
  uint8_t *buf;
  long     n;

  f = fopen(path, "rb");
  if (!f)
    return NULL;
  fseek(f, 0, SEEK_END);
  n = ftell(f);
  fseek(f, 0, SEEK_SET);
  buf = malloc((size_t)n);
  if (buf && fread(buf, 1, (size_t)n, f) != (size_t)n)
  {
    free(buf);
    buf = NULL;
  }
  fclose(f);
  *len = (size_t)n;
  return buf;
}

int main(void)
{
  size_t   src_len;
  size_t   dump_len;
  uint8_t *src;
  uint8_t *dump;
  uint32_t size;
  uint8_t *out;
  size_t   got;

  src = slurp("orig/SR2000-1998/Code/DashBd2,ffd", &src_len);
  dump = slurp("orig/dumps/dump00_log.bin", &dump_len);
  if (!src || !dump)
  {
    puts("test_unpack: SKIP (orig files missing)");
    return 0;
  }
  size = unpack_size(src, src_len);
  out = malloc(size);
  got = unpack(src, src_len, out, size);
  if (size != 13832 || got != size || 0x68C44 + size > dump_len ||
      memcmp(out, dump + 0x68C44, size) != 0)
  {
    printf("test_unpack: FAIL (size %u, got %zu)\n", size, got);
    return 1;
  }
  puts("test_unpack: OK");
  return 0;
}
