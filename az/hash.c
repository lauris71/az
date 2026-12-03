#define __AZ_HASH_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016-2025
*
* Licensed under GNU General Public License version 3 or any later version
*/

#include <string.h>

#include <az/hash.h>

/*
 * The mixing core is wyhash (Wang Yi, public domain / MIT), final version 3
 * shape: the byte-buffer hash below is the wyhash main function with the
 * default secret words; az_hash_u64 applies wyhash's final chain shape to a
 * single word.
 */
#define AZ_HASH_P0 0xa0761d6478bd642full
#define AZ_HASH_P1 0xe7037ed1a0b428dbull
#define AZ_HASH_P2 0x8ebc6af09c88c6e3ull
#define AZ_HASH_P3 0x589965cc75374cc3ull

static inline uint64_t
wyr8 (const uint8_t *p)
{
	uint64_t v;
	memcpy (&v, p, 8);
	return v;
}

static inline uint64_t
wyr4 (const uint8_t *p)
{
	uint32_t v;
	memcpy (&v, p, 4);
	return v;
}

static inline uint64_t
wyr3 (const uint8_t *p, size_t k)
{
	return ((uint64_t) p[0] << 16) | ((uint64_t) p[k >> 1] << 8) | (uint64_t) p[k - 1];
}

uint64_t
az_hash_bytes (const void *data, size_t len, uint64_t seed)
{
	const uint8_t *p = (const uint8_t *) data;
	uint64_t a, b;
	if (len <= 16) {
		if (len >= 4) {
			a = (wyr4 (p) << 32) | wyr4 (p + ((len >> 3) << 2));
			b = (wyr4 (p + len - 4) << 32) | wyr4 (p + len - 4 - ((len >> 3) << 2));
		} else if (len > 0) {
			a = wyr3 (p, len);
			b = 0;
		} else {
			a = b = 0;
		}
	} else {
		size_t i = len;
		if (i > 48) {
			uint64_t see1 = seed, see2 = seed;
			do {
				seed = az_hash_mix (wyr8 (p) ^ AZ_HASH_P0, wyr8 (p + 8) ^ seed);
				see1 = az_hash_mix (wyr8 (p + 16) ^ AZ_HASH_P1, wyr8 (p + 24) ^ see1);
				see2 = az_hash_mix (wyr8 (p + 32) ^ AZ_HASH_P2, wyr8 (p + 40) ^ see2);
				p += 48;
				i -= 48;
			} while (i > 48);
			seed ^= see1 ^ see2;
		}
		while (i > 16) {
			seed = az_hash_mix (wyr8 (p) ^ AZ_HASH_P0, wyr8 (p + 8) ^ seed);
			i -= 16;
			p += 16;
		}
		/* The tail re-reads the last 16 bytes of the whole input */
		a = wyr8 (p + i - 16);
		b = wyr8 (p + i - 8);
	}
	return az_hash_mix (AZ_HASH_P0 ^ len, az_hash_mix (a ^ AZ_HASH_P1, b ^ seed));
}

uint64_t
az_hash_u64 (uint64_t x, uint64_t seed)
{
	return az_hash_mix (AZ_HASH_P0, az_hash_mix (x ^ AZ_HASH_P1, seed ^ AZ_HASH_P2));
}
