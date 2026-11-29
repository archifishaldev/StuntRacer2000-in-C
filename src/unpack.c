/* unpack.c -- ,154 file unpacker */

/* ,154 file unpacker. Port of the DeComp module's *CLoad (RMA dump, code at
 * module offset 0x90). LZSS variant with a 512-byte window and an LSB-first
 * bit stream; see docs/formats.md. */
#include "unpack.h"

typedef struct
{
  const uint8_t *src;
  size_t len_bits;
  size_t pos;
} bitreader;

/* Read n bits LSB-first. Returns -1 at end of stream (DeComp stops on EOF). */
static int32_t get_bits(bitreader *br, int n)
{
  int32_t v;
  int     i;

  v = 0;
  for (i = 0; i < n; i++)
  {
    if (br->pos >= br->len_bits)
      return -1;
    v |= (int32_t)((br->src[br->pos >> 3] >> (br->pos & 7)) & 1) << i;
    br->pos++;
  }
  return v;
}

uint32_t unpack_size(const uint8_t *src, size_t src_len)
{
  if (src_len < 4)
    return 0;
  return (uint32_t)src[0] | (uint32_t)src[1] << 8 |
         (uint32_t)src[2] << 16 | (uint32_t)src[3] << 24;
}

size_t unpack(const uint8_t *src,
              size_t         src_len,
              uint8_t       *dst,
              size_t         dst_len)
{
  bitreader br;
  size_t    size;
  size_t    out;
  int32_t   flag;
  int32_t   v;
  int32_t   off;
  int32_t   n;
  long      from;
  int32_t   i;

  size = unpack_size(src, src_len);
  if (size > dst_len)
    size = dst_len;
  br.src = src;
  br.len_bits = src_len * 8;
  br.pos = 32;
  out = 0;
  while (out < size)
  {
    flag = get_bits(&br, 1);
    if (flag < 0)
      break;
    if (flag == 0)
    {
      v = get_bits(&br, 8);
      if (v < 0)
        break;
      dst[out++] = (uint8_t)v;
      continue;
    }
    off = get_bits(&br, 9);
    n = off >= 256 ? get_bits(&br, 8) : get_bits(&br, 9);
    if (off < 0 || n < 0)
      break;
    from = (long)out - 512 + off;
    for (i = 0; i < n && out < size; i++, from++)
      dst[out++] = from >= 0 ? dst[from] : 0;
  }
  return out;
}
