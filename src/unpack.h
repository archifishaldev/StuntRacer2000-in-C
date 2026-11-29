/* unpack.h -- ,154 file unpacker */

#ifndef UNPACK_H
#define UNPACK_H

#include <stddef.h>
#include <stdint.h>

/* Unpacked size from a ,154 file header, or 0 if src is too short. */
uint32_t unpack_size(const uint8_t *src, size_t src_len);

/* Unpack a ,154 file into dst (dst_len >= unpack_size()).
 * Returns bytes written; less than unpack_size() if the stream ends early. */
size_t unpack(const uint8_t *src,
              size_t         src_len,
              uint8_t       *dst,
              size_t         dst_len);

#endif
