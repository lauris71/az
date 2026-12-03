#define __AZ_TESTS_HASH_C__

/*
 * Hashing: the wyhash primitives and the identity-parallel az_instance_hash.
 *
 * The contract under test: az_instance_is_identical (a, b) implies
 * az_instance_hash (a, seed) == az_instance_hash (b, seed) - the defaults can
 * key a hash table on identity without any class virtuals.
 */

#include <stddef.h>
#include <stdint.h>

#include <az/az.h>
#include <az/base.h>
#include <az/boxed-interface.h>
#include <az/extend.h>
#include <az/hash.h>
#include <az/instance.h>
#include <az/interface.h>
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
}
