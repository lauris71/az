#ifndef __AZ_PRIMITIVES_H__
#define __AZ_PRIMITIVES_H__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2017
*/

#include <az/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Conversion table, from (rows), to (columns), (AZ_TYPE_POINTER + 1) rows/cols */
extern const unsigned char az_primitive_conversion_table[];

ARIKKEI_INLINE
AZConversionType az_primitive_can_convert (unsigned int to, unsigned int from)
{
	return az_primitive_conversion_table[AZ_TYPE_SLOT(from) * (AZ_TYPE_IDX_POINTER + 1) + AZ_TYPE_SLOT(to)];
}

/**
 * @brief Equality modes for az_primitive_is_equal
 *
 * The default (eq_flags == 0) follows IEEE semantics: NaN compares equal to
 * nothing, not even itself. AZ_PRIM_EQ_NAN_EQUAL collapses all NaN values into
 * one equality class - the mode for equality-based maps, so a NaN key is
 * findable instead of growing the table on every probe.
 *
 * +0 and -0 compare equal under both modes (IEEE already says so).
 */
#define AZ_PRIM_EQ_NAN_EQUAL 0x1

/**
 * @brief The result of a primitive comparison
 *
 * All ordering results are non-negative, so a negative return (AZ_NON_COMPARABLE)
 * is unambiguously an error under the library's 0/negative error convention.
 */
typedef enum AZPrimitiveOrder {
	AZ_PRIM_LESS_THAN = 0,
	AZ_PRIM_EQUAL = 1,
	AZ_PRIM_GREATER_THAN = 2
} AZPrimitiveOrder;

/**
 * @brief Compare two primitive instances by value
 *
 * - boolean is equal to a boolean only and pointer to a pointer only -
 *   neither is ever equal to an arithmetic value
 * - boolean values compare by truthiness (all nonzero values are true),
 *   pointer values by the stored address
 * - arithmetic types compare by actual value across types
 *   (5 == 5.0 == 5+0i); integer-to-floating comparisons are exact, so
 *   int64(2^53+1) != double(2^53)
 * - NaN follows eq_flags (see AZ_PRIM_EQ_NAN_EQUAL); NaN in a complex
 *   component is handled the same way (component-wise)
 *
 * @param lhs_type the left operand typecode (a primitive)
 * @param lhs_inst the left operand instance (never NULL - a cell of the
 *        type's instance_size holding the value)
 * @param rhs_type the right operand typecode (a primitive)
 * @param rhs_inst the right operand instance (never NULL)
 * @param eq_flags equality mode flags (0 for IEEE, AZ_PRIM_EQ_NAN_EQUAL to
 *        let NaN values compare equal)
 * @return nonzero when the values are equal
 */
unsigned int az_primitive_is_equal (unsigned int lhs_type, const void *lhs_inst, unsigned int rhs_type, const void *rhs_inst, unsigned int eq_flags);

/**
 * @brief Hash a primitive instance consistently with az_primitive_is_equal
 *
 * The hash is a function of the equality class, so values that compare equal
 * always hash equal:
 * - boolean hashes by truth value (1 and 2 hash alike - both are true)
 * - pointer hashes by the stored address
 * - arithmetic values hash by their canonical value across types
 *   (5, 5.0 and 5+0i hash alike); integral values hash as integers, so
 *   int64(2^53+1) and double(2^53) do not collide unnecessarily
 * - +0 and -0 hash alike; all NaN values fold to one constant, which keeps
 *   the hash valid for both equality modes (non-equal values may collide)
 *
 * @param impl the primitive implementation (e.g. an AZTypeTable entry)
 * @param inst the instance cell (never NULL)
 * @param seed the table seed (pass any constant for seed-independent hashing)
 * @return the 64-bit hash
 */
uint64_t az_primitive_hash (const AZImplementation *impl, const void *inst, uint64_t seed);

/**
 * @brief Compare two arithmetic primitive instances
 *
 * Only the real-valued arithmetic types (int8 through double) are valid;
 * boolean, complex and pointer are not comparable. Values are compared by
 * actual value across types (5 < 5.5, int64(2^53+1) > double(2^53) - exact
 * integer-to-floating comparison), with IEEE semantics: +0 and -0 compare
 * equal, and NaN is never comparable - comparing a NaN reports
 * AZ_NON_COMPARABLE (negative), distinct from every ordering result.
 *
 * @param lhs_type the left operand typecode (int8 through double)
 * @param lhs_inst the left operand instance (never NULL)
 * @param rhs_type the right operand typecode (int8 through double)
 * @param rhs_inst the right operand instance (never NULL)
 * @return an AZPrimitiveOrder value, or AZ_NON_COMPARABLE when either
 *         operand is a NaN
 */
int az_primitive_compare (unsigned int lhs_type, const void *lhs_inst, unsigned int rhs_type, const void *rhs_inst);

#ifdef __cplusplus
};
#endif

#endif
