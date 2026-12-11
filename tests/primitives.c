/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2026
*/

#include <math.h>
#include <stdint.h>

#include "unity/unity.h"

#include <az/az.h>
#include <az/class.h>
#include <az/complex.h>
#include <az/primitives.h>

void
test_primitives (void)
{
	az_init ();
	/* Boolean: equal by truthiness - all nonzero values are true */
	uint32_t b0 = 0, b3 = 3, b5 = 5;
	TEST_ASSERT_TRUE (az_primitive_is_equal (AZ_TYPE_BOOLEAN, &b0, AZ_TYPE_BOOLEAN, &b0, 0));
	TEST_ASSERT_TRUE (az_primitive_is_equal (AZ_TYPE_BOOLEAN, &b3, AZ_TYPE_BOOLEAN, &b5, 0));
	TEST_ASSERT_FALSE (az_primitive_is_equal (AZ_TYPE_BOOLEAN, &b0, AZ_TYPE_BOOLEAN, &b5, 0));
	/* Boolean is equal to a boolean only */
	void *p5 = (void *) (uintptr_t) 5;
	uint32_t u5 = 5;
	TEST_ASSERT_FALSE (az_primitive_is_equal (AZ_TYPE_BOOLEAN, &b5, AZ_TYPE_UINT32, &u5, 0));
	TEST_ASSERT_FALSE (az_primitive_is_equal (AZ_TYPE_UINT32, &u5, AZ_TYPE_BOOLEAN, &b5, 0));
	TEST_ASSERT_FALSE (az_primitive_is_equal (AZ_TYPE_BOOLEAN, &b5, AZ_TYPE_POINTER, &p5, 0));
	TEST_ASSERT_FALSE (az_primitive_is_equal (AZ_TYPE_POINTER, &p5, AZ_TYPE_BOOLEAN, &b5, 0));
	/* Pointer: equal by address, only to another pointer */
	int32_t x = 0, y = 0;
	void *px = &x, *px2 = &x, *py = &y;
	TEST_ASSERT_TRUE (az_primitive_is_equal (AZ_TYPE_POINTER, &px, AZ_TYPE_POINTER, &px2, 0));
	TEST_ASSERT_FALSE (az_primitive_is_equal (AZ_TYPE_POINTER, &px, AZ_TYPE_POINTER, &py, 0));
	uint64_t uaddr = (uint64_t) (uintptr_t) &x;
	TEST_ASSERT_FALSE (az_primitive_is_equal (AZ_TYPE_POINTER, &px, AZ_TYPE_UINT64, &uaddr, 0));
	/* Arithmetic: compared by actual value (5 == 5.0 == 5+0i) */
	int8_t i8 = 5;
	int64_t i64 = 5;
	float f5 = 5.0f;
	double d5 = 5.0;
	AZComplexFloat cf5, cfi;
	AZComplexDouble cd5, cd51;
	cf5.r = 5; cf5.i = 0;
	cfi.r = 5; cfi.i = 1;
	cd5.r = 5; cd5.i = 0;
	cd51.r = 5; cd51.i = 1;
	TEST_ASSERT_TRUE (az_primitive_is_equal (AZ_TYPE_INT8, &i8, AZ_TYPE_INT64, &i64, 0));
	TEST_ASSERT_TRUE (az_primitive_is_equal (AZ_TYPE_INT64, &i64, AZ_TYPE_DOUBLE, &d5, 0));
	TEST_ASSERT_TRUE (az_primitive_is_equal (AZ_TYPE_DOUBLE, &d5, AZ_TYPE_FLOAT, &f5, 0));
	TEST_ASSERT_TRUE (az_primitive_is_equal (AZ_TYPE_COMPLEX_FLOAT, &cf5, AZ_TYPE_INT64, &i64, 0));
	TEST_ASSERT_TRUE (az_primitive_is_equal (AZ_TYPE_COMPLEX_DOUBLE, &cd5, AZ_TYPE_COMPLEX_FLOAT, &cf5, 0));
	TEST_ASSERT_TRUE (az_primitive_is_equal (AZ_TYPE_INT8, &i8, AZ_TYPE_DOUBLE, &d5, 0));
	/* Imaginary parts have to match */
	TEST_ASSERT_FALSE (az_primitive_is_equal (AZ_TYPE_COMPLEX_DOUBLE, &cd51, AZ_TYPE_DOUBLE, &d5, 0));
	TEST_ASSERT_FALSE (az_primitive_is_equal (AZ_TYPE_COMPLEX_DOUBLE, &cd51, AZ_TYPE_COMPLEX_FLOAT, &cf5, 0));
	TEST_ASSERT_TRUE (az_primitive_is_equal (AZ_TYPE_COMPLEX_DOUBLE, &cd51, AZ_TYPE_COMPLEX_FLOAT, &cfi, 0));
	/* Integer-to-floating comparison is exact */
	int64_t big = 9007199254740993LL; /* 2^53 + 1 */
	double d2_53 = 9007199254740992.0;
	TEST_ASSERT_FALSE (az_primitive_is_equal (AZ_TYPE_INT64, &big, AZ_TYPE_DOUBLE, &d2_53, 0));
	double d51 = 5.5;
	TEST_ASSERT_FALSE (az_primitive_is_equal (AZ_TYPE_INT64, &i64, AZ_TYPE_DOUBLE, &d51, 0));
	/* A negative signed value equals no unsigned value */
	int32_t minus1 = -1;
	uint64_t umax = 0xFFFFFFFFFFFFFFFFULL;
	TEST_ASSERT_FALSE (az_primitive_is_equal (AZ_TYPE_INT32, &minus1, AZ_TYPE_UINT64, &umax, 0));
	uint32_t u32 = 5;
	TEST_ASSERT_TRUE (az_primitive_is_equal (AZ_TYPE_UINT32, &u32, AZ_TYPE_INT8, &i8, 0));
	/* IEEE semantics: NaN equals nothing, +0 == -0 */
	double nan_v = nan ("");
	TEST_ASSERT_FALSE (az_primitive_is_equal (AZ_TYPE_DOUBLE, &nan_v, AZ_TYPE_DOUBLE, &nan_v, 0));
	double mzero = -0.0, zero = 0.0;
	TEST_ASSERT_TRUE (az_primitive_is_equal (AZ_TYPE_DOUBLE, &mzero, AZ_TYPE_DOUBLE, &zero, 0));
	/* Map mode: all NaN values form one equality class */
	TEST_ASSERT_TRUE (az_primitive_is_equal (AZ_TYPE_DOUBLE, &nan_v, AZ_TYPE_DOUBLE, &nan_v, AZ_PRIM_EQ_NAN_EQUAL));
	double nan2 = nan ("2");
	TEST_ASSERT_TRUE (az_primitive_is_equal (AZ_TYPE_DOUBLE, &nan_v, AZ_TYPE_DOUBLE, &nan2, AZ_PRIM_EQ_NAN_EQUAL));
	float nanf_v = nanf ("");
	TEST_ASSERT_TRUE (az_primitive_is_equal (AZ_TYPE_FLOAT, &nanf_v, AZ_TYPE_FLOAT, &nanf_v, AZ_PRIM_EQ_NAN_EQUAL));
	/* NaN in a complex component follows the same rule */
	AZComplexDouble cnan; cnan.r = 5; cnan.i = nan_v;
	TEST_ASSERT_FALSE (az_primitive_is_equal (AZ_TYPE_COMPLEX_DOUBLE, &cnan, AZ_TYPE_COMPLEX_DOUBLE, &cnan, 0));
	TEST_ASSERT_TRUE (az_primitive_is_equal (AZ_TYPE_COMPLEX_DOUBLE, &cnan, AZ_TYPE_COMPLEX_DOUBLE, &cnan, AZ_PRIM_EQ_NAN_EQUAL));
	TEST_ASSERT_FALSE (az_primitive_is_equal (AZ_TYPE_COMPLEX_DOUBLE, &cnan, AZ_TYPE_COMPLEX_DOUBLE, &cd5, AZ_PRIM_EQ_NAN_EQUAL));
	TEST_ASSERT_FALSE (az_primitive_is_equal (AZ_TYPE_DOUBLE, &nan_v, AZ_TYPE_DOUBLE, &d5, AZ_PRIM_EQ_NAN_EQUAL));

	/* Hash: a function of the equality class - equal values hash equal */
	uint8_t u8_5 = 5;
	uint64_t h_i8 = az_primitive_hash (&AZInt8Klass.impl, &i8, 0);
	uint64_t h_u8 = az_primitive_hash (&AZUint8Klass.impl, &u8_5, 0);
	uint64_t h_i64 = az_primitive_hash (&AZInt64Klass.impl, &i64, 0);
	uint64_t h_f = az_primitive_hash (&AZFloatKlass.impl, &f5, 0);
	uint64_t h_d = az_primitive_hash (&AZDoubleKlass.impl, &d5, 0);
	uint64_t h_cf = az_primitive_hash (&AZComplexFloatKlass.impl, &cf5, 0);
	uint64_t h_cd = az_primitive_hash (&AZComplexDoubleKlass.impl, &cd5, 0);
	TEST_ASSERT_EQUAL_UINT64 (h_i8, h_u8);
	TEST_ASSERT_EQUAL_UINT64 (h_i8, h_i64);
	TEST_ASSERT_EQUAL_UINT64 (h_i8, h_f);
	TEST_ASSERT_EQUAL_UINT64 (h_i8, h_d);
	TEST_ASSERT_EQUAL_UINT64 (h_i8, h_cf);
	TEST_ASSERT_EQUAL_UINT64 (h_i8, h_cd);
	/* +0 and -0 hash alike; 2^53+1 keeps its own bucket (not equal to 2^53) */
	TEST_ASSERT_EQUAL_UINT64 (az_primitive_hash (&AZDoubleKlass.impl, &mzero, 0), az_primitive_hash (&AZDoubleKlass.impl, &zero, 0));
	TEST_ASSERT_NOT_EQUAL_UINT64 (az_primitive_hash (&AZInt64Klass.impl, &big, 0), az_primitive_hash (&AZDoubleKlass.impl, &d2_53, 0));
	/* Boolean hashes by truth value, not bits */
	TEST_ASSERT_EQUAL_UINT64 (az_primitive_hash (&AZBooleanKlass.impl, &b3, 0), az_primitive_hash (&AZBooleanKlass.impl, &b5, 0));
	/* NaN folds to one hash (map mode) */
	TEST_ASSERT_EQUAL_UINT64 (az_primitive_hash (&AZDoubleKlass.impl, &nan_v, 0), az_primitive_hash (&AZDoubleKlass.impl, &nan2, 0));
	/* Pointer hashes by address */
	TEST_ASSERT_EQUAL_UINT64 (az_primitive_hash (&AZPointerKlass.impl, &px, 0), az_primitive_hash (&AZPointerKlass.impl, &px2, 0));
	/* A complex value with nonzero imaginary part is a distinct class */
	TEST_ASSERT_NOT_EQUAL_UINT64 (az_primitive_hash (&AZComplexDoubleKlass.impl, &cd51, 0), az_primitive_hash (&AZComplexDoubleKlass.impl, &cd5, 0));
	/* Complex with different NaN payloads in the imaginary part folds alike */
	AZComplexDouble cnan2; cnan2.r = 5; cnan2.i = nan2;
	TEST_ASSERT_EQUAL_UINT64 (az_primitive_hash (&AZComplexDoubleKlass.impl, &cnan, 0), az_primitive_hash (&AZComplexDoubleKlass.impl, &cnan2, 0));
	TEST_ASSERT_TRUE (az_primitive_is_equal (AZ_TYPE_COMPLEX_DOUBLE, &cnan, AZ_TYPE_COMPLEX_DOUBLE, &cnan2, AZ_PRIM_EQ_NAN_EQUAL));

	/* Compare: ordering by value across types, exact int/real, IEEE +0 == -0 */
	int8_t i7 = 7;
	TEST_ASSERT_EQUAL_INT (AZ_PRIM_LESS_THAN, az_primitive_compare (AZ_TYPE_INT8, &i8, AZ_TYPE_INT8, &i7));
	TEST_ASSERT_EQUAL_INT (AZ_PRIM_GREATER_THAN, az_primitive_compare (AZ_TYPE_INT8, &i7, AZ_TYPE_INT8, &i8));
	TEST_ASSERT_EQUAL_INT (AZ_PRIM_EQUAL, az_primitive_compare (AZ_TYPE_INT8, &i7, AZ_TYPE_INT8, &i7));
	TEST_ASSERT_EQUAL_INT (AZ_PRIM_EQUAL, az_primitive_compare (AZ_TYPE_INT64, &i64, AZ_TYPE_INT8, &i8));
	TEST_ASSERT_EQUAL_INT (AZ_PRIM_LESS_THAN, az_primitive_compare (AZ_TYPE_INT64, &i64, AZ_TYPE_DOUBLE, &d51));
	TEST_ASSERT_EQUAL_INT (AZ_PRIM_GREATER_THAN, az_primitive_compare (AZ_TYPE_DOUBLE, &d51, AZ_TYPE_INT64, &i64));
	TEST_ASSERT_EQUAL_INT (AZ_PRIM_EQUAL, az_primitive_compare (AZ_TYPE_INT64, &i64, AZ_TYPE_DOUBLE, &d5));
	TEST_ASSERT_EQUAL_INT (AZ_PRIM_EQUAL, az_primitive_compare (AZ_TYPE_FLOAT, &f5, AZ_TYPE_INT8, &i8));
	/* Exact integer-to-floating comparison */
	TEST_ASSERT_EQUAL_INT (AZ_PRIM_GREATER_THAN, az_primitive_compare (AZ_TYPE_INT64, &big, AZ_TYPE_DOUBLE, &d2_53));
	TEST_ASSERT_EQUAL_INT (AZ_PRIM_LESS_THAN, az_primitive_compare (AZ_TYPE_DOUBLE, &d2_53, AZ_TYPE_INT64, &big));
	/* A negative signed value sorts below any unsigned value */
	TEST_ASSERT_EQUAL_INT (AZ_PRIM_LESS_THAN, az_primitive_compare (AZ_TYPE_INT32, &minus1, AZ_TYPE_UINT64, &umax));
	TEST_ASSERT_EQUAL_INT (AZ_PRIM_GREATER_THAN, az_primitive_compare (AZ_TYPE_UINT64, &umax, AZ_TYPE_INT32, &minus1));
	TEST_ASSERT_EQUAL_INT (AZ_PRIM_EQUAL, az_primitive_compare (AZ_TYPE_UINT32, &u32, AZ_TYPE_INT8, &i8));
	/* IEEE: +0 == -0 */
	TEST_ASSERT_EQUAL_INT (AZ_PRIM_EQUAL, az_primitive_compare (AZ_TYPE_DOUBLE, &mzero, AZ_TYPE_DOUBLE, &zero));
	/* NaN is never comparable */
	TEST_ASSERT_EQUAL_INT (AZ_NON_COMPARABLE, az_primitive_compare (AZ_TYPE_DOUBLE, &nan_v, AZ_TYPE_DOUBLE, &nan_v));
	TEST_ASSERT_EQUAL_INT (AZ_NON_COMPARABLE, az_primitive_compare (AZ_TYPE_DOUBLE, &nan_v, AZ_TYPE_DOUBLE, &d5));
	TEST_ASSERT_EQUAL_INT (AZ_NON_COMPARABLE, az_primitive_compare (AZ_TYPE_DOUBLE, &d5, AZ_TYPE_DOUBLE, &nan_v));
	TEST_ASSERT_EQUAL_INT (AZ_NON_COMPARABLE, az_primitive_compare (AZ_TYPE_INT64, &i64, AZ_TYPE_DOUBLE, &nan_v));
	TEST_ASSERT_EQUAL_INT (AZ_NON_COMPARABLE, az_primitive_compare (AZ_TYPE_FLOAT, &nanf_v, AZ_TYPE_FLOAT, &nanf_v));
	TEST_ASSERT_TRUE (az_primitive_compare (AZ_TYPE_INT8, &i8, AZ_TYPE_DOUBLE, &d5) >= 0);
}
