/******************************************************************************/
// Keeper Endianness Utilities - for handling byte order conversions
/******************************************************************************/
/** @file keeper_endian.h
 *     Endianness utility functions and macros for byte order conversions.
 * @par Purpose:
 *     Provides consistent little-endian and big-endian byte reading functions
 *     across different platforms, particularly for Amiga/68k compatibility.
 * @par Comment:
 *     None.
 * @author   Various
 * @date     2024
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#ifndef KEEPER_ENDIAN_H
#define KEEPER_ENDIAN_H

#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

/******************************************************************************/
/* Little-Endian Read Functions */
/******************************************************************************/

/**
 * Read a 32-bit unsigned integer in little-endian format from memory.
 * @param p Pointer to the byte buffer
 * @return The 32-bit value
 */
#ifdef USE_BIG_ENDIAN
static inline uint32_t read_le32(const uint8_t *p)
{
    return ((uint32_t)p[3])
         | ((uint32_t)p[2] << 8)
         | ((uint32_t)p[1] << 16)
         | ((uint32_t)p[0] << 24);
}
#else
static inline uint32_t read_le32(const uint8_t *p)
{
    return *(const uint32_t *)p;
}
#endif

/**
 * Read a 16-bit unsigned integer in little-endian format from memory.
 * @param p Pointer to the byte buffer
 * @return The 16-bit value
 */
#ifdef USE_BIG_ENDIAN
static inline uint16_t read_le16(const uint8_t *p)
{
    return ((uint16_t)p[1])
         | ((uint16_t)p[0] << 8);
}
#else
static inline uint16_t read_le16(const uint8_t *p)
{
    return *(const uint16_t *)p;
}
#endif

/**
 * Read a 16-bit signed integer in little-endian format from memory.
 * @param p Pointer to the byte buffer
 * @return The signed 16-bit value
 */
static inline int16_t read_le16s(const uint8_t *p)
{
    return (int16_t)read_le16(p);
}

/**
 * Read an 8-bit unsigned integer.
 * @param p Pointer to the byte buffer
 * @return The 8-bit value
 */
static inline uint8_t read_le8(const uint8_t *p)
{
    return p[0];
}

/**
 * Read an 8-bit signed integer.
 * @param p Pointer to the byte buffer
 * @return The signed 8-bit value
 */
static inline int8_t read_le8s(const uint8_t *p)
{
    return (int8_t)p[0];
}

/******************************************************************************/
/* Big-Endian Read Functions */
/******************************************************************************/

/**
 * Read a 32-bit unsigned integer in big-endian format from memory.
 * @param p Pointer to the byte buffer
 * @return The 32-bit value
 */
#ifdef USE_BIG_ENDIAN
static inline uint32_t read_be32(const uint8_t *p)
{
    return *(const uint32_t *)p;
}
#else
static inline uint32_t read_be32(const uint8_t *p)
{
    return ((uint32_t)p[3])
         | ((uint32_t)p[2] << 8)
         | ((uint32_t)p[1] << 16)
         | ((uint32_t)p[0] << 24);
}
#endif

/**
 * Read a 16-bit unsigned integer in big-endian format from memory.
 * @param p Pointer to the byte buffer
 * @return The 16-bit value
 */
#ifdef USE_BIG_ENDIAN
static inline uint16_t read_be16(const uint8_t *p)
{
    return *(const uint16_t *)p;
}
#else
static inline uint16_t read_be16(const uint8_t *p)
{
    return ((uint16_t)p[1])
         | ((uint16_t)p[0] << 8);
}
#endif

/**
 * Read a 16-bit signed integer in big-endian format from memory.
 * @param p Pointer to the byte buffer
 * @return The signed 16-bit value
 */
static inline int16_t read_be16s(const uint8_t *p)
{
    return (int16_t)read_be16(p);
}

/******************************************************************************/
/* Little-Endian Write Functions */
/******************************************************************************/

/**
 * Write a 32-bit unsigned integer in little-endian format to memory.
 * @param p Pointer to the byte buffer
 * @param v The 32-bit value to write
 */
#ifdef USE_BIG_ENDIAN
static inline void write_le32(uint8_t *p, uint32_t v)
{
    p[3] = (uint8_t)(v & 0xFF);
    p[2] = (uint8_t)((v >> 8) & 0xFF);
    p[1] = (uint8_t)((v >> 16) & 0xFF);
    p[0] = (uint8_t)((v >> 24) & 0xFF);
}
#else
static inline void write_le32(uint8_t *p, uint32_t v)
{
    *(uint32_t *)p = v;
}
#endif

/**
 * Write a 16-bit unsigned integer in little-endian format to memory.
 * @param p Pointer to the byte buffer
 * @param v The 16-bit value to write
 */
#ifdef USE_BIG_ENDIAN
static inline void write_le16(uint8_t *p, uint16_t v)
{
    p[1] = (uint8_t)(v & 0xFF);
    p[0] = (uint8_t)((v >> 8) & 0xFF);
}
#else
static inline void write_le16(uint8_t *p, uint16_t v)
{
    *(uint16_t *)p = v;
}
#endif

/**
 * Write an 8-bit unsigned integer.
 * @param p Pointer to the byte buffer
 * @param v The 8-bit value to write
 */
static inline void write_le8(uint8_t *p, uint8_t v)
{
    p[0] = v;
}

/******************************************************************************/
/* Big-Endian Write Functions */
/******************************************************************************/

/**
 * Write a 32-bit unsigned integer in big-endian format to memory.
 * @param p Pointer to the byte buffer
 * @param v The 32-bit value to write
 */
#ifdef USE_BIG_ENDIAN
static inline void write_be32(uint8_t *p, uint32_t v)
{
    *(uint32_t *)p = v;
}
#else
static inline void write_be32(uint8_t *p, uint32_t v)
{
    p[3] = (uint8_t)(v & 0xFF);
    p[2] = (uint8_t)((v >> 8) & 0xFF);
    p[1] = (uint8_t)((v >> 16) & 0xFF);
    p[0] = (uint8_t)((v >> 24) & 0xFF);
}
#endif

/**
 * Write a 16-bit unsigned integer in big-endian format to memory.
 * @param p Pointer to the byte buffer
 * @param v The 16-bit value to write
 */
#ifdef USE_BIG_ENDIAN
static inline void write_be16(uint8_t *p, uint16_t v)
{
    *(uint16_t *)p = v;
}
#else
static inline void write_be16(uint8_t *p, uint16_t v)
{
    p[1] = (uint8_t)(v & 0xFF);
    p[0] = (uint8_t)((v >> 8) & 0xFF);
}
#endif

/******************************************************************************/
#ifdef __cplusplus
}
#endif

#endif /* KEEPER_ENDIAN_H */
