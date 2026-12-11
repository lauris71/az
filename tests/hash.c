#define __AZ_TESTS_HASH_C__

/*
 * Hashing: the wyhash primitives, the identity-parallel az_instance_hash
 * default and the value-equality layer (az_instance_is_equal +
 * AZClass::equals/::hash).
 *
 * The contract under test: az_instance_is_identical (a, b) implies
 * az_instance_hash (a, seed) == az_instance_hash (b, seed), and
 * az_instance_is_equal (a, b, flags) implies the same - the defaults can key
 * a hash table on value equality without user code, and a class ::equals/
 * ::hash pair overrides the identity fallback.
 */

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include <az/az.h>
#include <az/base.h>
#include <az/boxed-interface.h>
#include <az/extend.h>
#include <az/hash.h>
#include <az/instance.h>
#include <az/interface.h>
#include <az/primitives.h>
#include <az/private.h>
#include <az/reference.h>
#include <az/string.h>
#include <az/types.h>

#include "unity/unity.h"

/* A minimal interface + value/reference containers with one embedded view
 * (mirrors the tests/interface.c construction) */
typedef struct {
	unsigned int val;
} HIface;

typedef struct {
	AZImplementation impl;
	unsigned int val;
} HIfaceImpl;

static void
h_iface_impl_init (HIfaceImpl *impl)
{
	impl->val = 7001;
}

static unsigned int
h_iface_get_type (void)
{
	static unsigned int type = 0;
	if (!type) {
		az_register_interface_type (&type, (const unsigned char *) "H_IFACE", AZ_TYPE_INTERFACE,
			sizeof (AZInterfaceClass), sizeof (HIfaceImpl), sizeof (HIface),
			0, 0, 0,
			NULL, (void (*) (AZImplementation *)) h_iface_impl_init, NULL, NULL);
	}
	return type;
}

typedef struct {
	unsigned int val;
	HIface hif;
} HVal;

typedef struct {
	AZClass klass;
	HIfaceImpl hif_impl;
} HValClass;

static void
h_val_class_init (AZClass *klass)
{
	az_class_declare_interface (klass, 0, h_iface_get_type (), offsetof (HValClass, hif_impl), offsetof (HVal, hif));
}

static unsigned int
h_val_get_type (void)
{
	static unsigned int type = 0;
	if (!type) {
		az_register_type (&type, (const unsigned char *) "H_VAL", AZ_TYPE_STRUCT, sizeof (HValClass), sizeof (HVal),
			0, 1, 0,
			(void (*) (AZClass *)) h_val_class_init, NULL, NULL);
	}
	return type;
}

typedef struct {
	AZReference reference;
	unsigned int val;
	HIface hif;
} HRef;

typedef struct {
	AZClass klass;
	HIfaceImpl hif_impl;
} HRefClass;

static void
h_ref_class_init (AZClass *klass)
{
	az_class_declare_interface (klass, 0, h_iface_get_type (), offsetof (HRefClass, hif_impl), offsetof (HRef, hif));
}

static unsigned int
h_ref_get_type (void)
{
	static unsigned int type = 0;
	if (!type) {
		az_register_type (&type, (const unsigned char *) "H_REF", AZ_TYPE_REFERENCE, sizeof (HRefClass), sizeof (HRef),
			0, 1, 0,
			(void (*) (AZClass *)) h_ref_class_init, NULL, NULL);
	}
	return type;
}

/* Zero-instance-size interface and value container (the empty-value edge) */
typedef struct {
	AZImplementation impl;
} HEmptyImpl;

static void
h_empty_impl_init (HEmptyImpl *impl)
{
	(void) impl;
}

static unsigned int
h_empty_iface_get_type (void)
{
	static unsigned int type = 0;
	if (!type) {
		az_register_interface_type (&type, (const unsigned char *) "H_EMPTY_IFACE", AZ_TYPE_INTERFACE,
			sizeof (AZInterfaceClass), sizeof (HEmptyImpl), 0,
			0, 0, 0,
			NULL, (void (*) (AZImplementation *)) h_empty_impl_init, NULL, NULL);
	}
	return type;
}

typedef struct {
	AZClass klass;
	HEmptyImpl hif_impl;
} HEmptyClass;

static void
h_empty_class_init (AZClass *klass)
{
	az_class_declare_interface (klass, 0, h_empty_iface_get_type (), offsetof (HEmptyClass, hif_impl), 0);
}

static unsigned int
h_empty_get_type (void)
{
	static unsigned int type = 0;
	if (!type) {
		az_register_type (&type, (const unsigned char *) "H_EMPTY_VAL", AZ_TYPE_STRUCT, sizeof (HEmptyClass), 0,
			0, 1, 0,
			(void (*) (AZClass *)) h_empty_class_init, NULL, NULL);
	}
	return type;
}

/* A class with a custom value rule: equality (and the matching hash) use the
 * payload modulo 10 - 7 and 17 are equal, identity would keep them apart */
typedef struct {
	unsigned int val;
} HMod;

typedef struct {
	AZClass klass;
} HModClass;

static unsigned int
h_mod_equals (const AZImplementation *lhs_impl, const void *lhs, const AZImplementation *rhs_impl, const void *rhs, unsigned int flags)
{
	(void) lhs_impl; (void) rhs_impl; (void) flags;
	return (((const HMod *) lhs)->val % 10) == (((const HMod *) rhs)->val % 10);
}

static uint64_t
h_mod_hash (const AZImplementation *impl, const void *inst, uint64_t seed)
{
	(void) impl;
	return az_hash_u64 (((const HMod *) inst)->val % 10, seed);
}

static void
h_mod_class_init (AZClass *klass)
{
	klass->equals = h_mod_equals;
	klass->hash = h_mod_hash;
}

static unsigned int
h_mod_get_type (void)
{
	static unsigned int type = 0;
	if (!type) {
		az_register_type (&type, (const unsigned char *) "H_MOD", AZ_TYPE_STRUCT, sizeof (HModClass), sizeof (HMod),
			0, 0, 0,
			(void (*) (AZClass *)) h_mod_class_init, NULL, NULL);
	}
	return type;
}

/* A BigInt-like class: establishes equality with integer primitives in either
 * operand order, hashing like the equivalent primitive */
typedef struct {
	int64_t val;
} HBig;

typedef struct {
	AZClass klass;
} HBigClass;

static int64_t
h_big_primitive_value (const AZImplementation *impl, const void *inst)
{
	switch (AZ_TYPE_INDEX (AZ_IMPL_TYPE (impl))) {
		case AZ_TYPE_IDX_INT8: return *((const int8_t *) inst);
		case AZ_TYPE_IDX_UINT8: return *((const uint8_t *) inst);
		case AZ_TYPE_IDX_INT16: return *((const int16_t *) inst);
		case AZ_TYPE_IDX_UINT16: return *((const uint16_t *) inst);
		case AZ_TYPE_IDX_INT32: return *((const int32_t *) inst);
		case AZ_TYPE_IDX_UINT32: return *((const uint32_t *) inst);
		case AZ_TYPE_IDX_INT64: return *((const int64_t *) inst);
		case AZ_TYPE_IDX_UINT64: return (int64_t) *((const uint64_t *) inst);
		default: return 0; /* boolean, pointer, floats and complex do not match */
	}
}

static unsigned int
h_big_equals (const AZImplementation *lhs_impl, const void *lhs, const AZImplementation *rhs_impl, const void *rhs, unsigned int flags)
{
	(void) flags;
	int64_t v;
	if (AZ_TYPE_IS_PRIMITIVE (AZ_IMPL_TYPE (rhs_impl))) {
		v = h_big_primitive_value (rhs_impl, rhs);
	} else {
		v = ((const HBig *) rhs)->val;
	}
	return v == ((const HBig *) lhs)->val;
}

static uint64_t
h_big_hash (const AZImplementation *impl, const void *inst, uint64_t seed)
{
	(void) impl;
	return az_primitive_hash (&AZInt64Klass.impl, inst, seed);
}

static void
h_big_class_init (AZClass *klass)
{
	klass->equals = h_big_equals;
	klass->hash = h_big_hash;
}

static unsigned int
h_big_get_type (void)
{
	static unsigned int type = 0;
	if (!type) {
		az_register_type (&type, (const unsigned char *) "H_BIG", AZ_TYPE_STRUCT, sizeof (HBigClass), sizeof (HBig),
			0, 0, 0,
			(void (*) (AZClass *)) h_big_class_init, NULL, NULL);
	}
	return type;
}

void
test_hash (void)
{
	az_init ();
	uint64_t seed = 0x123456789abcdef0ull;

	/* Primitives: determinism across the length edges and seed decorrelation */
	uint8_t buf[100];
	for (unsigned int i = 0; i < sizeof (buf); i++) buf[i] = (uint8_t) (i * 7 + 1);
	for (unsigned int len = 0; len <= sizeof (buf); len++) {
		TEST_ASSERT_EQUAL_UINT64 (az_hash_bytes (buf, len, seed), az_hash_bytes (buf, len, seed));
	}
	TEST_ASSERT_TRUE (az_hash_bytes (buf, 20, 1) != az_hash_bytes (buf, 20, 2));
	TEST_ASSERT_TRUE (az_hash_bytes (buf, 20, seed) != az_hash_bytes (buf, 21, seed));
	TEST_ASSERT_EQUAL_UINT64 (az_hash_u64 (42, 7), az_hash_u64 (42, 7));
	TEST_ASSERT_TRUE (az_hash_u64 (42, 1) != az_hash_u64 (42, 2));
	TEST_ASSERT_TRUE (az_hash_u64 (42, seed) != az_hash_u64 (43, seed));
	/* The combiner is order-sensitive */
	TEST_ASSERT_EQUAL_UINT64 (az_hash_mix (3, 4), az_hash_mix (3, 4));
	TEST_ASSERT_TRUE (az_hash_mix (1, 2) != az_hash_mix (2, 1));

	const AZImplementation *i32_impl = (const AZImplementation *) AZ_CLASS_FROM_TYPE (AZ_TYPE_INT32);
	const AZImplementation *str_impl = (const AZImplementation *) AZ_CLASS_FROM_TYPE (AZ_TYPE_STRING);
	const AZImplementation *struct_impl = (const AZImplementation *) AZ_CLASS_FROM_TYPE (AZ_TYPE_STRUCT);
	const AZImplementation *box_impl = AZ_BOXED_INTERFACE_IMPL;

	/* Untyped nulls: one constant - the instance is not checked */
	TEST_ASSERT_TRUE (az_instance_is_identical (NULL, NULL, NULL, (void *) 0x1));
	TEST_ASSERT_EQUAL_UINT64 (az_instance_hash (NULL, NULL, seed), az_instance_hash (NULL, (void *) 0x1, seed));

	/* Typed nulls: identical iff the presented views match */
	TEST_ASSERT_TRUE (az_instance_is_identical (i32_impl, NULL, i32_impl, NULL));
	TEST_ASSERT_EQUAL_UINT64 (az_instance_hash (i32_impl, NULL, seed), az_instance_hash (i32_impl, NULL, seed));
	TEST_ASSERT_FALSE (az_instance_is_identical (i32_impl, NULL, str_impl, NULL));
	/* A typed null of boxed interface type is only identical to another one */
	TEST_ASSERT_TRUE (az_instance_is_identical (box_impl, NULL, box_impl, NULL));
	TEST_ASSERT_EQUAL_UINT64 (az_instance_hash (box_impl, NULL, seed), az_instance_hash (box_impl, NULL, seed));

	/* Value views: the data is the identity */
	int32_t a = 42, b = 42, c = 43;
	TEST_ASSERT_TRUE (az_instance_is_identical (i32_impl, &a, i32_impl, &b));
	TEST_ASSERT_EQUAL_UINT64 (az_instance_hash (i32_impl, &a, seed), az_instance_hash (i32_impl, &b, seed));
	TEST_ASSERT_FALSE (az_instance_is_identical (i32_impl, &a, i32_impl, &c));

	/* Zero-sized values: all instances identical, hash keyed by the view only */
	int d1, d2;
	TEST_ASSERT_TRUE (az_instance_is_identical (struct_impl, &d1, struct_impl, &d2));
	TEST_ASSERT_EQUAL_UINT64 (az_instance_hash (struct_impl, &d1, seed), az_instance_hash (struct_impl, &d2, seed));

	/* References: pointer identity (interned strings) */
	AZString *s1 = az_string_new((const unsigned char *) "hello");
	AZString *s2 = az_string_new((const unsigned char *) "hello");
	AZString *s3 = az_string_new((const unsigned char *) "world");
	TEST_ASSERT_TRUE (s1 == s2);
	TEST_ASSERT_TRUE (az_instance_is_identical (str_impl, s1, str_impl, s2));
	TEST_ASSERT_EQUAL_UINT64 (az_instance_hash (str_impl, s1, seed), az_instance_hash (str_impl, s2, seed));
	TEST_ASSERT_FALSE (az_instance_is_identical (str_impl, s1, str_impl, s3));

	/* Boxed value containers: content identity - the same iface impl and value
	 * impl plus equal data */
	unsigned int hval_type = h_val_get_type ();
	unsigned int hif_type = h_iface_get_type ();
	const AZImplementation *hval_impl = (const AZImplementation *) az_type_get_class (hval_type);
	HVal v1 = { 42, { 99 } }, v2 = { 42, { 99 } }, v3 = { 43, { 99 } };
	AZBoxedInterface *b1 = az_boxed_interface_new_from_impl_instance (hval_impl, &v1, hif_type);
	AZBoxedInterface *b2 = az_boxed_interface_new_from_impl_instance (hval_impl, &v2, hif_type);
	AZBoxedInterface *b3 = az_boxed_interface_new_from_impl_instance (hval_impl, &v3, hif_type);
	TEST_ASSERT_NOT_NULL (b1);
	TEST_ASSERT_NOT_NULL (b2);
	TEST_ASSERT_NOT_NULL (b3);
	TEST_ASSERT_TRUE (az_instance_is_identical (box_impl, b1, box_impl, b2));
	TEST_ASSERT_EQUAL_UINT64 (az_instance_hash (box_impl, b1, seed), az_instance_hash (box_impl, b2, seed));
	TEST_ASSERT_FALSE (az_instance_is_identical (box_impl, b1, box_impl, b3));

	/* The documented deviation: a naked presentation of a value container is
	 * a different identity class - even the iface part of the same box */
	const AZImplementation *u_impl = NULL;
	void *u_inst = b1;
	az_boxed_interface_unbox (&u_impl, &u_inst);
	TEST_ASSERT_FALSE (az_instance_is_identical (box_impl, b1, u_impl, u_inst));

	/* Naked views of a value container: pointer identity */
	void *n1_inst = NULL, *n2_inst = NULL;
	const AZImplementation *n1_impl = az_instance_get_interface (hval_impl, &v1, hif_type, &n1_inst);
	const AZImplementation *n2_impl = az_instance_get_interface (hval_impl, &v2, hif_type, &n2_inst);
	TEST_ASSERT_NOT_NULL (n1_impl);
	/* Resolving twice on one instance gives the same view */
	void *n1b_inst = NULL;
	const AZImplementation *n1b_impl = az_instance_get_interface (hval_impl, &v1, hif_type, &n1b_inst);
	TEST_ASSERT_TRUE (az_instance_is_identical (n1_impl, n1_inst, n1b_impl, n1b_inst));
	TEST_ASSERT_EQUAL_UINT64 (az_instance_hash (n1_impl, n1_inst, seed), az_instance_hash (n1b_impl, n1b_inst, seed));
	/* Distinct copies present distinct interface identities */
	TEST_ASSERT_FALSE (az_instance_is_identical (n1_impl, n1_inst, n2_impl, n2_inst));
	TEST_ASSERT_FALSE (az_instance_is_identical (box_impl, b1, n2_impl, n2_inst));
	TEST_ASSERT_FALSE (az_instance_is_identical (n1_impl, n1_inst, box_impl, b2));

	/* Empty value containers: no content - boxed identity collapses to the
	 * implementations (all such boxes trivially identical), while mixed
	 * presentations stay never-identical */
	unsigned int he_type = h_empty_get_type ();
	unsigned int heif_type = h_empty_iface_get_type ();
	const AZImplementation *he_impl = (const AZImplementation *) az_type_get_class (he_type);
	char dummy1, dummy2;
	AZBoxedInterface *e1 = az_boxed_interface_new_from_impl_instance (he_impl, &dummy1, heif_type);
	AZBoxedInterface *e2 = az_boxed_interface_new_from_impl_instance (he_impl, &dummy2, heif_type);
	TEST_ASSERT_NOT_NULL (e1);
	TEST_ASSERT_NOT_NULL (e2);
	TEST_ASSERT_TRUE (az_instance_is_identical (box_impl, e1, box_impl, e2));
	TEST_ASSERT_EQUAL_UINT64 (az_instance_hash (box_impl, e1, seed), az_instance_hash (box_impl, e2, seed));
	const AZImplementation *eu_impl = NULL;
	void *eu_inst = e1;
	az_boxed_interface_unbox (&eu_impl, &eu_inst);
	TEST_ASSERT_FALSE (az_instance_is_identical (box_impl, e1, eu_impl, eu_inst));

	/* Reference container: a box and a naked view of the same container are
	 * identical and must hash equal (both hash the presented pointer) */
	unsigned int href_type = h_ref_get_type ();
	const AZImplementation *href_impl = (const AZImplementation *) az_type_get_class (href_type);
	HRef *r1 = (HRef *) az_instance_new (href_type);
	TEST_ASSERT_NOT_NULL (r1);
	r1->val = 7;
	r1->hif.val = 8;
	AZBoxedInterface *rb = az_boxed_interface_new_from_impl_instance (href_impl, r1, hif_type);
	void *rn_inst = NULL;
	const AZImplementation *rn_impl = az_instance_get_interface (href_impl, r1, hif_type, &rn_inst);
	TEST_ASSERT_NOT_NULL (rb);
	TEST_ASSERT_NOT_NULL (rn_impl);
	TEST_ASSERT_TRUE (az_instance_is_identical (box_impl, rb, rn_impl, rn_inst));
	TEST_ASSERT_EQUAL_UINT64 (az_instance_hash (box_impl, rb, seed), az_instance_hash (rn_impl, rn_inst, seed));
	/* Two boxes of one reference container: same presented pointer */
	AZBoxedInterface *rb2 = az_boxed_interface_new_from_impl_instance (href_impl, r1, hif_type);
	TEST_ASSERT_TRUE (az_instance_is_identical (box_impl, rb, box_impl, rb2));
	TEST_ASSERT_EQUAL_UINT64 (az_instance_hash (box_impl, rb, seed), az_instance_hash (box_impl, rb2, seed));
	/* Reference containers: interfaces are identical only inside the same
	 * reference (block) - simple pointer comparison */
	HRef *r2 = (HRef *) az_instance_new (href_type);
	TEST_ASSERT_NOT_NULL (r2);
	r2->val = 7;
	r2->hif.val = 8;
	void *r2_inst = NULL;
	const AZImplementation *r2_impl = az_instance_get_interface (href_impl, r2, hif_type, &r2_inst);
	TEST_ASSERT_FALSE (az_instance_is_identical (rn_impl, rn_inst, r2_impl, r2_inst));
	AZBoxedInterface *r2b = az_boxed_interface_new_from_impl_instance (href_impl, r2, hif_type);
	TEST_ASSERT_FALSE (az_instance_is_identical (box_impl, rb, box_impl, r2b));

	/* Equality frontend: all nulls are equal (untyped and typed alike) */
	TEST_ASSERT_TRUE (az_instance_is_equal (NULL, NULL, NULL, (void *) 0x1, 0));
	TEST_ASSERT_TRUE (az_instance_is_equal (i32_impl, NULL, str_impl, NULL, 0));
	TEST_ASSERT_TRUE (az_instance_is_equal (i32_impl, NULL, NULL, NULL, 0));
	TEST_ASSERT_FALSE (az_instance_is_equal (i32_impl, NULL, i32_impl, &a, 0));

	/* Primitives compare by value across types; the hash follows */
	const AZImplementation *dbl_impl = (const AZImplementation *) AZ_CLASS_FROM_TYPE (AZ_TYPE_DOUBLE);
	int32_t i5 = 5;
	double d5 = 5.0;
	TEST_ASSERT_TRUE (az_instance_is_equal (i32_impl, &i5, dbl_impl, &d5, 0));
	TEST_ASSERT_EQUAL_UINT64 (az_instance_hash (i32_impl, &i5, seed), az_instance_hash (dbl_impl, &d5, seed));
	TEST_ASSERT_TRUE (az_instance_is_equal (i32_impl, &a, i32_impl, &b, 0));
	TEST_ASSERT_FALSE (az_instance_is_equal (i32_impl, &a, i32_impl, &c, 0));

	/* NaN: IEEE by default, one equality class with AZ_PRIM_EQ_NAN_EQUAL */
	double nan1 = nan (""), nan2 = nan ("2");
	TEST_ASSERT_FALSE (az_instance_is_equal (dbl_impl, &nan1, dbl_impl, &nan1, 0));
	TEST_ASSERT_TRUE (az_instance_is_equal (dbl_impl, &nan1, dbl_impl, &nan2, AZ_PRIM_EQ_NAN_EQUAL));
	TEST_ASSERT_EQUAL_UINT64 (az_instance_hash (dbl_impl, &nan1, seed), az_instance_hash (dbl_impl, &nan2, seed));

	/* Boxed vs naked views of a value container: never equal (identity rule) */
	TEST_ASSERT_FALSE (az_instance_is_equal (box_impl, b1, u_impl, u_inst, 0));
	TEST_ASSERT_TRUE (az_instance_is_equal (box_impl, b1, box_impl, b2, 0));

	/* A class ::equals/::hash pair overrides the identity fallback */
	unsigned int hmod_type = h_mod_get_type ();
	const AZImplementation *hmod_impl = (const AZImplementation *) az_type_get_class (hmod_type);
	HMod m7 = { 7 }, m17 = { 17 }, m8 = { 8 };
	TEST_ASSERT_TRUE (az_instance_is_equal (hmod_impl, &m7, hmod_impl, &m17, 0));
	TEST_ASSERT_FALSE (az_instance_is_equal (hmod_impl, &m7, hmod_impl, &m8, 0));
	TEST_ASSERT_EQUAL_UINT64 (az_instance_hash (hmod_impl, &m7, seed), az_instance_hash (hmod_impl, &m17, seed));
	TEST_ASSERT_TRUE (az_instance_hash (hmod_impl, &m7, seed) != az_instance_hash (hmod_impl, &m8, seed));

	/* Mixed primitive/non-primitive pairs dispatch to the non-primitive class
	 * ::equals in either operand order (BigInt-style), with a matching hash */
	unsigned int hbig_type = h_big_get_type ();
	const AZImplementation *hbig_impl = (const AZImplementation *) az_type_get_class (hbig_type);
	int32_t i7 = 7;
	HBig big5 = { 5 }, big7 = { 7 };
	TEST_ASSERT_TRUE (az_instance_is_equal (hbig_impl, &big5, i32_impl, &i5, 0));
	TEST_ASSERT_TRUE (az_instance_is_equal (i32_impl, &i5, hbig_impl, &big5, 0));
	TEST_ASSERT_TRUE (az_instance_is_equal (hbig_impl, &big7, i32_impl, &i7, 0));
	TEST_ASSERT_TRUE (az_instance_is_equal (i32_impl, &i7, hbig_impl, &big7, 0));
	TEST_ASSERT_FALSE (az_instance_is_equal (i32_impl, &i5, hbig_impl, &big7, 0));
	TEST_ASSERT_FALSE (az_instance_is_equal (hbig_impl, &big7, i32_impl, &i5, 0));
	TEST_ASSERT_EQUAL_UINT64 (az_instance_hash (hbig_impl, &big5, seed), az_instance_hash (i32_impl, &i5, seed));
	TEST_ASSERT_EQUAL_UINT64 (az_instance_hash (hbig_impl, &big7, seed), az_instance_hash (i32_impl, &i7, seed));
	/* A class without ::equals never equals a primitive (identity fallback) */
	TEST_ASSERT_FALSE (az_instance_is_equal (i32_impl, &i5, str_impl, s1, 0));
	TEST_ASSERT_FALSE (az_instance_is_equal (str_impl, s1, i32_impl, &i5, 0));
	/* HBig does not match non-integer primitives (its own stricter rule) */
	double d5d5 = 5.5;
	TEST_ASSERT_FALSE (az_instance_is_equal (hbig_impl, &big5, dbl_impl, &d5d5, 0));
	TEST_ASSERT_FALSE (az_instance_is_equal (dbl_impl, &d5d5, hbig_impl, &big5, 0));
}
