/******************************************************************************/
// Keeper Endianness Utilities - for handling byte order conversions
/******************************************************************************/
/** @file bflib_endian.h
 *     Endianness utility functions and macros for byte order conversions.
 * @par Purpose:
 *     Provides consistent little-endian and big-endian byte reading functions
 *     across different platforms.
 * @par Comment:
 *     None.
 * @author   Various
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#ifndef BFLIB_ENDIAN_H
#define BFLIB_ENDIAN_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/******************************************************************************/

static inline uint32_t u32swap(uint32_t v)
{
    return v >> 24 | (v >> 8 & 0xFF00) | (v << 8 & 0xFF0000) | v << 24;
}

static inline uint16_t u16swap(uint16_t v)
{
    return v >> 8 | v << 8;
}

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    static inline uint32_t read_le32(const uint8_t *p)
    {
        return ((uint32_t)p[0])
            | ((uint32_t)p[1] << 8)
            | ((uint32_t)p[2] << 16)
            | ((uint32_t)p[3] << 24);
    }

    static inline uint16_t read_le16(const uint8_t *p)
    {
        return ((uint16_t)p[0])
            | ((uint16_t)p[1] << 8);
    }

    static inline uint32_t u32be(uint32_t v) { return v; }
    static inline uint32_t u32le(uint32_t v) { return u32swap(v); }
    static inline uint16_t u16be(uint16_t v) { return v; }
    static inline uint16_t u16le(uint16_t v) { return u16swap(v); }

#else
    static inline uint32_t read_le32(const uint8_t *p)
    {
        return ((uint32_t)p[0])
            | ((uint32_t)p[1] << 8)
            | ((uint32_t)p[2] << 16)
            | ((uint32_t)p[3] << 24);
    }

    static inline uint16_t read_le16(const uint8_t *p)
    {
        return ((uint16_t)p[0])
            | ((uint16_t)p[1] << 8);
    }

    static inline uint32_t u32be(uint32_t v) { return u32swap(v); }
    static inline uint32_t u32le(uint32_t v) { return v; }
    static inline uint16_t u16be(uint16_t v) { return u16swap(v); }
    static inline uint16_t u16le(uint16_t v) { return v; }
#endif

static inline int16_t read_le16s(const uint8_t *p)
{
    return (int16_t)read_le16(p);
}

/******************************************************************************/
#ifdef __cplusplus
}
#endif

#endif /* BFLIB_ENDIAN_H */
