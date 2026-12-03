#define __AZ_LATTICE_TEST_C__

/*
 * Phase 2 lattice tests: the two-phase is_a closure walk over signature chains.
 *
 * Toy generic classes model the doc example:
 *   coll<T> (one parameter, plain parent)
 *   mapx<K,V> extends coll<V> (parent_param_map = [1])
 */

#include <az/az.h>
#include <az/base.h>
#include <az/class.h>
#include <az/extend.h>
#include <az/signature.h>
#include <az/types.h>

#include "unity/unity.h"

static const AZClassGenerics coll_generics = {
	.n_params = 1,
};

/* mapx<K,V> -> coll<V>: the parent's params as indices into own params */
static const uint8_t mapx_parent_map[1] = { 1 };
static const AZClassGenerics mapx_generics = {
	.n_params = 2,
	.parent_map_len = 1,
	.parent_param_map = mapx_parent_map,
};

static void
coll_class_init (AZClass *klass)
{
	klass->generic_idx = (uint16_t) az_register_generics (&coll_generics);
}

static void
mapx_class_init (AZClass *klass)
{
	klass->generic_idx = (uint16_t) az_register_generics (&mapx_generics);
}

void
test_lattice (void)
{
	az_init ();
	unsigned int coll_type = 0, mapx_type = 0;
	TEST_ASSERT_NOT_NULL (az_register_type (&coll_type, (const unsigned char *) "coll", AZ_TYPE_STRUCT,
		sizeof (AZClass), sizeof (uint32_t), 0, 0, 0, coll_class_init, NULL, NULL));
	TEST_ASSERT_NOT_NULL (az_register_type (&mapx_type, (const unsigned char *) "mapx", coll_type,
		sizeof (AZClass), sizeof (uint32_t), AZ_FLAG_FINAL, 0, 0, mapx_class_init, NULL, NULL));

	uint32_t int32v[1] = { AZ_TYPE_INT32 };
	uint32_t strv[1] = { AZ_TYPE_STRING };
	uint32_t coll_i32 = az_signature_get_type (coll_type, 1, int32v, 0);
	uint32_t coll_str = az_signature_get_type (coll_type, 1, strv, 0);
	uint32_t mapx_params_si[2] = { AZ_TYPE_STRING, AZ_TYPE_INT32 };
	uint32_t mapx_params_is[2] = { AZ_TYPE_INT32, AZ_TYPE_STRING };
	uint32_t mapx_si = az_signature_get_type (mapx_type, 2, mapx_params_si, 0);
	uint32_t mapx_is = az_signature_get_type (mapx_type, 2, mapx_params_is, 0);
	uint32_t coll_coll_params[1] = { coll_i32 };
	uint32_t coll_coll_i32 = az_signature_get_type (coll_type, 1, coll_coll_params, 0);
	uint32_t mapx_nested_params[2] = { AZ_TYPE_STRING, coll_i32 };
	uint32_t mapx_s_coll_i32 = az_signature_get_type (mapx_type, 2, mapx_nested_params, 0);

	TEST_ASSERT_TRUE (coll_i32 && coll_str && mapx_si && mapx_is && coll_coll_i32 && mapx_s_coll_i32);

	/* Chain data: mapx<string,int32> -> coll<int32> -> struct -> any */
	TEST_ASSERT_EQUAL_UINT (coll_i32, az_type_get_parent_type (mapx_si));
	TEST_ASSERT_EQUAL_UINT (AZ_TYPE_STRUCT, az_type_get_parent_type (coll_i32));
	TEST_ASSERT_EQUAL_UINT (mapx_type, az_type_get_head_type (mapx_si));
	TEST_ASSERT_EQUAL_UINT (coll_type, az_type_get_head_type (coll_i32));

	/* The Phase 2 exit criterion: map<string,int32> IS-A collection<int32> */
	TEST_ASSERT_TRUE (az_type_is_a (mapx_si, coll_i32));
	/* Invariant components: not collection<string> */
	TEST_ASSERT_FALSE (az_type_is_a (mapx_si, coll_str));
	/* Raw-type rule (subsumed): map<string,int32> IS-A map, and IS-A collection */
	TEST_ASSERT_TRUE (az_type_is_a (mapx_si, mapx_type));
	TEST_ASSERT_TRUE (az_type_is_a (mapx_si, coll_type));
	/* The shared plain tail (the crossing member is tested exactly once) */
	TEST_ASSERT_TRUE (az_type_is_a (mapx_si, AZ_TYPE_STRUCT));
	TEST_ASSERT_TRUE (az_type_is_a (mapx_si, AZ_TYPE_ANY));
	TEST_ASSERT_TRUE (az_type_is_a (coll_i32, coll_type));
	TEST_ASSERT_TRUE (az_type_is_a (coll_i32, AZ_TYPE_ANY));
	/* A plain type is never a parameterized supertype */
	TEST_ASSERT_FALSE (az_type_is_a (mapx_type, mapx_si));
	TEST_ASSERT_FALSE (az_type_is_a (coll_type, coll_i32));
	/* Distinct parameterizations are unrelated */
	TEST_ASSERT_FALSE (az_type_is_a (mapx_is, mapx_si));
	TEST_ASSERT_FALSE (az_type_is_a (mapx_si, mapx_is));
	/* Nested components intern structurally */
	TEST_ASSERT_TRUE (az_type_is_a (mapx_s_coll_i32, coll_coll_i32));
	TEST_ASSERT_TRUE (az_type_is_a (mapx_s_coll_i32, mapx_type));
	TEST_ASSERT_FALSE (az_type_is_a (mapx_s_coll_i32, coll_i32));
	TEST_ASSERT_FALSE (az_type_is_a (coll_i32, coll_coll_i32));
	/* Plain chains unchanged */
	TEST_ASSERT_TRUE (az_type_is_a (mapx_type, coll_type));
	TEST_ASSERT_TRUE (az_type_is_a (mapx_type, AZ_TYPE_ANY));
	TEST_ASSERT_FALSE (az_type_is_a (coll_type, mapx_type));
	TEST_ASSERT_TRUE (az_type_is_a (AZ_TYPE_INT32, AZ_TYPE_ANY));
	TEST_ASSERT_FALSE (az_type_is_a (AZ_TYPE_ANY, AZ_TYPE_INT32));
	TEST_ASSERT_FALSE (az_type_is_a (AZ_TYPE_STRING, AZ_TYPE_INT32));
}
