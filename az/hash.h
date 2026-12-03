#ifndef __AZ_HASH_H__
#define __AZ_HASH_H__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016-2025
*
* Licensed under GNU General Public License version 3 or any later version
*/

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Hashing primitives (wyhash family).
 *
 * Contract: equal arguments give equal hashes. Hashes are deterministic for a
 * given build within a process, but are NOT stable across versions, builds or
 * architectures - never serialize them. The seed parameter exists so hash
 * tables can decorrelate (each table draws its own seed); pass any constant
 * for seed-independent hashing (e.g. a cached content hash).
 *
 * The mixing core is derived from wyhash by Wang Yi (public domain / MIT).
 */

/**
 * @brief Fold two words into one well-mixed word
 *
 * The combiner for composite values: chain component hashes as
 * h = az_hash_mix (h, component). Order-sensitive with good diffusion.
 *
 * wyhash's raw fold of the 128-bit product is commutative (fine inside its
 * streaming rounds, useless for combining - {a,b} would hash like {b,a});
 * the distinct constants de-symmetrize the operands (wyhash64 shape).
 */
static inline uint64_t
az_hash_mix (uint64_t a, uint64_t b)
{
	a ^= 0x9e3779b97f4a7c15ull;
	b ^= 0xd1b54a32d192ed03ull;
	/* 64x64 -> 128 product, xor-folded (portable 32-bit decomposition) */
	uint64_t ha = a >> 32, hb = b >> 32;
	uint64_t la = (uint32_t) a, lb = (uint32_t) b;
	uint64_t rh = ha * hb, rm0 = ha * lb, rm1 = hb * la, rl = la * lb;
	uint64_t t = rl + (rm0 << 32);
	uint64_t c = t < rl;
	uint64_t lo = t + (rm1 << 32);
	c += lo < t;
	uint64_t hi = rh + (rm0 >> 32) + (rm1 >> 32) + c;
	return lo ^ hi;
}

/**
 * @brief Hash a 64-bit word
 */
uint64_t az_hash_u64 (uint64_t x, uint64_t seed);

/**
 * @brief Hash a byte buffer
 */
uint64_t az_hash_bytes (const void *data, size_t len, uint64_t seed);

#ifdef __cplusplus
};
#endif

#endif
