#define __AZ_GENERICS_TEST_C__

/*
 * Generic type machinery tests: parameterized signature interning, mapped
 * parents (parent_param_map) and mapped interface routing (iface_maps).
 *
 * Toy generic types model the collections:
 *   gcoll<T>                  generic interface
 *   gmap<K,V> extends gcoll<V>   generic interface (parent_param_map = [1])
 *   gcont<K,V> implements gmap<K,V>   (iface map = [0,1])
 *   gsub<X,Y,Z> extends gcont<Y,Z>    (parent_param_map = [1,2], no own ifaces)
 *   gother<K,V> implements gmap<V,K>  (iface map = [1,0])
 */

#include <az/az.h>
#include <az/base.h>
#include <az/class.h>
#include <az/collections/collection.h>
#include <az/extend.h>
#include <az/interface.h>
#include <az/signature.h>
#include <az/types.h>

#include "unity/unity.h"

typedef struct { AZImplementation impl; } GCollImplementation;
typedef struct { AZImplementation impl; } GMapImplementation;

/* Interface class structs embed the parent class struct at offset 0 */
typedef struct { AZCollectionClass collection_class; } GCollClass;
typedef struct { GCollClass gcoll_class; } GMapClass;

typedef struct {
	AZClass klass;
	GMapImplementation gmap_impl;
} GContClass;

static unsigned int gcoll_type = 0, gmap_type = 0, gcont_type = 0, gsub_type = 0, gother_type = 0;
static unsigned int gcov_type = 0, gcontra_type = 0;

static const AZClassGenerics gcoll_generics = {
	.n_params = 1,
};

/* gcov<T> / gcontra<T>: variance is declaration-site (which stock worker the
 * class uses); gcoll<T> stays invariant for contrast */
static const AZClassGenerics gcov_generics = {
	.n_params = 1,
};

static const AZClassGenerics gcontra_generics = {
	.n_params = 1,
};

/* gmap<K,V> -> gcoll<V>: the parent's params as indices into own params */
static const uint8_t gmap_parent_map[1] = { 1 };
static const AZClassGenerics gmap_generics = {
	.n_params = 2,
	.parent_map_len = 1,
	.parent_param_map = gmap_parent_map,
};

/* gcont<K,V> implements gmap<K,V>: the interface's params as indices into own params */
static const uint8_t gcont_iface_maps[2] = { 0, 1 };
static const uint8_t gcont_iface_map_off[1] = { 0 };
static const AZClassGenerics gcont_generics = {
	.n_params = 2,
	.iface_maps = gcont_iface_maps,
	.iface_map_off = gcont_iface_map_off,
};

/* gsub<X,Y,Z> -> gcont<Y,Z> */
static const uint8_t gsub_parent_map[2] = { 1, 2 };
static const AZClassGenerics gsub_generics = {
	.n_params = 3,
	.parent_map_len = 2,
	.parent_param_map = gsub_parent_map,
};

/* gother<K,V> implements gmap<V,K> (reordered) */
static const uint8_t gother_iface_maps[2] = { 1, 0 };
static const uint8_t gother_iface_map_off[1] = { 0 };
static const AZClassGenerics gother_generics = {
	.n_params = 2,
	.iface_maps = gother_iface_maps,
	.iface_map_off = gother_iface_map_off,
};

static void
gcoll_class_init (AZClass *klass)
{
	klass->generic_idx = (uint16_t) az_register_generics (&gcoll_generics);
}

static void
gmap_class_init (AZClass *klass)
{
	klass->generic_idx = (uint16_t) az_register_generics (&gmap_generics);
}

static void
gcont_class_init (AZClass *klass)
{
	az_class_declare_interface (klass, 0, gmap_type, ARIKKEI_OFFSET (GContClass, gmap_impl), 0);
	klass->generic_idx = (uint16_t) az_register_generics (&gcont_generics);
}

static void
gsub_class_init (AZClass *klass)
{
	klass->generic_idx = (uint16_t) az_register_generics (&gsub_generics);
}

static void
gother_class_init (AZClass *klass)
{
	az_class_declare_interface (klass, 0, gmap_type, ARIKKEI_OFFSET (GContClass, gmap_impl), 0);
	klass->generic_idx = (uint16_t) az_register_generics (&gother_generics);
}

static void
gcov_class_init (AZClass *klass)
{
	klass->generic_idx = (uint16_t) az_register_generics (&gcov_generics);
	klass->assignable = az_assignable_covariant;
}

static void
gcontra_class_init (AZClass *klass)
{
	klass->generic_idx = (uint16_t) az_register_generics (&gcontra_generics);
	klass->assignable = az_assignable_contravariant;
}

void
test_generics (void)
{
	az_init ();
	TEST_ASSERT_NOT_NULL (az_register_interface_type (&gcoll_type, (const unsigned char *) "gcoll", AZ_TYPE_COLLECTION,
		sizeof (GCollClass), sizeof (GCollImplementation), 0, AZ_FLAG_ABSTRACT, 0, 0,
		(void (*) (AZClass *)) gcoll_class_init, NULL, NULL, NULL));
	TEST_ASSERT_NOT_NULL (az_register_interface_type (&gmap_type, (const unsigned char *) "gmap", gcoll_type,
		sizeof (GMapClass), sizeof (GMapImplementation), 0, AZ_FLAG_ABSTRACT, 0, 0,
		(void (*) (AZClass *)) gmap_class_init, NULL, NULL, NULL));
	TEST_ASSERT_NOT_NULL (az_register_type (&gcont_type, (const unsigned char *) "gcont", AZ_TYPE_STRUCT,
		sizeof (GContClass), 2 * sizeof (uint32_t), 0, 1, 0, gcont_class_init, NULL, NULL));
	/* The parent class struct is embedded at offset 0 (construction memcpy) */
	TEST_ASSERT_NOT_NULL (az_register_type (&gsub_type, (const unsigned char *) "gsub", gcont_type,
		sizeof (GContClass), 3 * sizeof (uint32_t), AZ_FLAG_FINAL, 0, 0, gsub_class_init, NULL, NULL));
	TEST_ASSERT_NOT_NULL (az_register_type (&gother_type, (const unsigned char *) "gother", AZ_TYPE_STRUCT,
		sizeof (GContClass), 2 * sizeof (uint32_t), AZ_FLAG_FINAL, 1, 0, gother_class_init, NULL, NULL));
	TEST_ASSERT_NOT_NULL (az_register_type (&gcov_type, (const unsigned char *) "gcov", AZ_TYPE_STRUCT,
		sizeof (AZClass), sizeof (uint32_t), AZ_FLAG_FINAL, 0, 0, gcov_class_init, NULL, NULL));
	TEST_ASSERT_NOT_NULL (az_register_type (&gcontra_type, (const unsigned char *) "gcontra", AZ_TYPE_STRUCT,
		sizeof (AZClass), sizeof (uint32_t), AZ_FLAG_FINAL, 0, 0, gcontra_class_init, NULL, NULL));

	/* Signature interning: structural, per-head */
	uint32_t gcoll_i32 = az_signature_get_type (gcoll_type, 1, (const uint32_t[]) { AZ_TYPE_INT32 }, 0);
	uint32_t gcoll_str = az_signature_get_type (gcoll_type, 1, (const uint32_t[]) { AZ_TYPE_STRING }, 0);
	uint32_t gcoll_d = az_signature_get_type (gcoll_type, 1, (const uint32_t[]) { AZ_TYPE_DOUBLE }, 0);
	uint32_t gmap_si = az_signature_get_type (gmap_type, 2, (const uint32_t[]) { AZ_TYPE_STRING, AZ_TYPE_INT32 }, 0);
	uint32_t gmap_is = az_signature_get_type (gmap_type, 2, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_STRING }, 0);
	uint32_t gmap_i32_d = az_signature_get_type (gmap_type, 2, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_DOUBLE }, 0);
	uint32_t gcont_si = az_signature_get_type (gcont_type, 2, (const uint32_t[]) { AZ_TYPE_STRING, AZ_TYPE_INT32 }, 0);
	uint32_t gcont_id = az_signature_get_type (gcont_type, 2, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_DOUBLE }, 0);
	uint32_t gsub_s_i32_d = az_signature_get_type (gsub_type, 3, (const uint32_t[]) { AZ_TYPE_STRING, AZ_TYPE_INT32, AZ_TYPE_DOUBLE }, 0);
	uint32_t gother_si = az_signature_get_type (gother_type, 2, (const uint32_t[]) { AZ_TYPE_STRING, AZ_TYPE_INT32 }, 0);
	TEST_ASSERT_TRUE (gcoll_i32 && gcoll_str && gcoll_d && gmap_si && gmap_is && gmap_i32_d && gcont_si && gcont_id && gsub_s_i32_d && gother_si);
	/* Interning is structural: identical (head, params) is the same typecode */
	TEST_ASSERT_EQUAL_UINT (gmap_si, az_signature_get_type (gmap_type, 2, (const uint32_t[]) { AZ_TYPE_STRING, AZ_TYPE_INT32 }, 0));
	/* Fixed arity: the head's declared parameter count is enforced at interning */
	TEST_ASSERT_EQUAL_UINT (0, az_signature_get_type (gmap_type, 1, (const uint32_t[]) { AZ_TYPE_INT32 }, 0));
	TEST_ASSERT_EQUAL_UINT (0, az_signature_get_type (gmap_type, 3, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_INT32, AZ_TYPE_INT32 }, 0));
	TEST_ASSERT_EQUAL_UINT (0, az_signature_get_type (gcoll_type, 2, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_INT32 }, 0));
	TEST_ASSERT_EQUAL_UINT (0, az_signature_get_type (gcoll_type, 0, NULL, 0));
	/* Non-parameterizable heads take no parameters */
	TEST_ASSERT_EQUAL_UINT (0, az_signature_get_type (AZ_TYPE_STRUCT, 1, (const uint32_t[]) { AZ_TYPE_INT32 }, 0));
	/* The function head is the variable-arity unchecked path */
	TEST_ASSERT_NOT_NULL (az_function_signature_new (0, AZ_TYPE_INT32, 2, (const unsigned int[]) { AZ_TYPE_INT32, AZ_TYPE_STRING }));
	TEST_ASSERT_NOT_NULL (az_function_signature_new (0, 0, 0, (const unsigned int[]) { AZ_TYPE_INT32 }));

	/* Chain data: heads and mapped parents */
	TEST_ASSERT_EQUAL_UINT (gmap_type, az_type_get_head_type (gmap_si));
	TEST_ASSERT_EQUAL_UINT (gcont_type, az_type_get_head_type (gcont_si));
	TEST_ASSERT_EQUAL_UINT (gcoll_i32, az_type_get_parent_type (gmap_si));
	TEST_ASSERT_EQUAL_UINT (gcont_id, az_type_get_parent_type (gsub_s_i32_d));
	TEST_ASSERT_EQUAL_UINT (AZ_TYPE_STRUCT, az_type_get_parent_type (gcont_si));

	/* The interface lattice: gmap<K,V> is-a gcoll<V> */
	TEST_ASSERT_TRUE (az_type_is_a (gmap_si, gcoll_i32));
	TEST_ASSERT_FALSE (az_type_is_a (gmap_si, gcoll_str));
	TEST_ASSERT_TRUE (az_type_is_a (gmap_si, gcoll_type));

	/* Mapped interface routing (iface_maps) */
	TEST_ASSERT_TRUE (az_type_implements (gcont_si, gmap_si));
	TEST_ASSERT_TRUE (az_type_implements (gcont_si, gmap_type));
	/* The parameterized super-interface reaches through the entry's lattice */
	TEST_ASSERT_TRUE (az_type_implements (gcont_si, gcoll_i32));
	TEST_ASSERT_FALSE (az_type_implements (gcont_si, gcoll_str));
	/* Plain class, plain interface: the unparameterized path */
	TEST_ASSERT_TRUE (az_type_implements (gcont_type, gmap_type));
	TEST_ASSERT_TRUE (az_type_implements (gcont_type, gcoll_type));
	/* A plain class has no parameters to match a parameterized target */
	TEST_ASSERT_FALSE (az_type_implements (gcont_type, gmap_si));
	TEST_ASSERT_FALSE (az_type_implements (gcont_type, gcoll_i32));
	/* Interface-to-interface goes through the head lattice */
	TEST_ASSERT_TRUE (az_type_implements (gmap_si, gcoll_i32));
	TEST_ASSERT_TRUE (az_type_implements (gmap_si, gcoll_type));
	/* Inherited interface entries compose through parent_param_map:
	 * gsub<string,int32,double> -> gcont<int32,double> -> gmap<int32,double> -> gcoll<double> */
	TEST_ASSERT_TRUE (az_type_implements (gsub_s_i32_d, gmap_i32_d));
	TEST_ASSERT_TRUE (az_type_implements (gsub_s_i32_d, gcoll_d));
	TEST_ASSERT_FALSE (az_type_implements (gsub_s_i32_d, gcoll_i32));
	TEST_ASSERT_FALSE (az_type_implements (gsub_s_i32_d, gmap_si));
	TEST_ASSERT_FALSE (az_type_implements (gsub_s_i32_d, gmap_is));
	/* Reordered interface maps: gother<K,V> implements gmap<V,K> */
	TEST_ASSERT_TRUE (az_type_implements (gother_si, gmap_is));
	TEST_ASSERT_FALSE (az_type_implements (gother_si, gmap_si));
	/* Unrelated types implement nothing parameterized */
	TEST_ASSERT_FALSE (az_type_implements (AZ_TYPE_INT32, gcoll_i32));
	TEST_ASSERT_FALSE (az_type_implements (AZ_TYPE_INT32, gmap_type));

	/* Assignability fixtures */
	uint32_t gcoll_u32 = az_signature_get_type (gcoll_type, 1, (const uint32_t[]) { AZ_TYPE_UINT32 }, 0);
	uint32_t gcoll_any = az_signature_get_type (gcoll_type, 1, (const uint32_t[]) { AZ_TYPE_ANY }, 0);
	uint32_t gcov_u32 = az_signature_get_type (gcov_type, 1, (const uint32_t[]) { AZ_TYPE_UINT32 }, 0);
	uint32_t gcov_any = az_signature_get_type (gcov_type, 1, (const uint32_t[]) { AZ_TYPE_ANY }, 0);
	uint32_t gcov_gcov_u32 = az_signature_get_type (gcov_type, 1, (const uint32_t[]) { gcov_u32 }, 0);
	uint32_t gcov_gcov_any = az_signature_get_type (gcov_type, 1, (const uint32_t[]) { gcov_any }, 0);
	uint32_t gcontra_u32 = az_signature_get_type (gcontra_type, 1, (const uint32_t[]) { AZ_TYPE_UINT32 }, 0);
	uint32_t gcontra_any = az_signature_get_type (gcontra_type, 1, (const uint32_t[]) { AZ_TYPE_ANY }, 0);
	TEST_ASSERT_TRUE (gcoll_u32 && gcoll_any && gcov_u32 && gcov_any && gcov_gcov_u32 && gcov_gcov_any && gcontra_u32 && gcontra_any);

	/* Assignability: dispatch on the target's class, structural default */
	TEST_ASSERT_TRUE (az_type_is_assignable_to (gmap_si, gmap_si));
	TEST_ASSERT_TRUE (az_type_is_assignable_to (gmap_si, gmap_type));
	TEST_ASSERT_TRUE (az_type_is_assignable_to (gmap_si, AZ_TYPE_ANY));
	TEST_ASSERT_FALSE (az_type_is_assignable_to (gmap_is, gmap_si));
	/* The mapped-parent chain view at the target's head */
	TEST_ASSERT_TRUE (az_type_is_assignable_to (gmap_si, gcoll_i32));
	TEST_ASSERT_FALSE (az_type_is_assignable_to (gmap_si, gcoll_str));
	/* Invariant components reject cross-parameterization */
	TEST_ASSERT_FALSE (az_type_is_assignable_to (gcoll_u32, gcoll_any));
	TEST_ASSERT_FALSE (az_type_is_assignable_to (gcoll_u32, gcoll_str));
	/* A plain type has no parameters to match a parameterized target */
	TEST_ASSERT_FALSE (az_type_is_assignable_to (gcont_type, gmap_si));
	/* Interface targets accept implementers (entries and the plain path) */
	TEST_ASSERT_TRUE (az_type_is_assignable_to (gcont_si, gmap_si));
	TEST_ASSERT_TRUE (az_type_is_assignable_to (gcont_si, gcoll_i32));
	TEST_ASSERT_TRUE (az_type_is_assignable_to (gcont_type, gmap_type));
	/* Variance is declaration-site: gcov<T> covariant, gcoll<T> invariant */
	TEST_ASSERT_TRUE (az_type_is_assignable_to (gcov_u32, gcov_any));
	TEST_ASSERT_FALSE (az_type_is_assignable_to (gcov_any, gcov_u32));
	/* Nested components recurse through the public entry (nested rules apply) */
	TEST_ASSERT_TRUE (az_type_is_assignable_to (gcov_gcov_u32, gcov_gcov_any));
	TEST_ASSERT_FALSE (az_type_is_assignable_to (gcov_gcov_any, gcov_gcov_u32));
	/* Contravariant: reversed */
	TEST_ASSERT_FALSE (az_type_is_assignable_to (gcontra_u32, gcontra_any));
	TEST_ASSERT_TRUE (az_type_is_assignable_to (gcontra_any, gcontra_u32));
	/* None rules preserved */
	TEST_ASSERT_TRUE (az_type_is_assignable_to (0, AZ_TYPE_ANY));
	TEST_ASSERT_TRUE (az_type_is_assignable_to (0, gmap_type));
	TEST_ASSERT_FALSE (az_type_is_assignable_to (0, AZ_TYPE_UINT32));

	/* to_string: the generic shape is recursive, the function shape arrowless */
	uint8_t buf[256];
	TEST_ASSERT_TRUE (az_signature_to_string (az_signature_from_type (gmap_si), buf, sizeof (buf)) > 0);
	TEST_ASSERT_EQUAL_STRING ("gmap<string, int32>", (const char *) buf);
	/* Nested parameterization prints recursively */
	uint32_t gmap_nested = az_signature_get_type (gmap_type, 2, (const uint32_t[]) { AZ_TYPE_STRING, gcoll_i32 }, 0);
	TEST_ASSERT_TRUE (gmap_nested != 0);
	az_signature_to_string (az_signature_from_type (gmap_nested), buf, sizeof (buf));
	TEST_ASSERT_EQUAL_STRING ("gmap<string, gcoll<int32>>", (const char *) buf);
	/* Function shape: name prefix, arguments parenthesized, return after
	 * them, varargs dots on the last argument */
	const AZFunctionSignature *fsig = az_function_signature_new (0, AZ_TYPE_INT32, 2, (const unsigned int[]) { AZ_TYPE_INT32, AZ_TYPE_STRING });
	TEST_ASSERT_NOT_NULL (fsig);
	az_signature_to_string (fsig, buf, sizeof (buf));
	TEST_ASSERT_EQUAL_STRING ("function(int32, string) int32", (const char *) buf);
	const AZFunctionSignature *vsig = az_function_signature_new (AZ_SIGNATURE_FLAG_VA_ARGS, AZ_TYPE_INT32, 3, (const unsigned int[]) { AZ_TYPE_INT32, AZ_TYPE_ANY, AZ_TYPE_FLOAT });
	TEST_ASSERT_NOT_NULL (vsig);
	az_signature_to_string (vsig, buf, sizeof (buf));
	TEST_ASSERT_EQUAL_STRING ("function(int32, any, float...) int32", (const char *) buf);
	/* The required length is reported for NULL destinations too */
	TEST_ASSERT_EQUAL_INT64 (az_signature_to_string (fsig, buf, sizeof (buf)), az_signature_to_string (fsig, NULL, 128));

	/* Table-size stats counters (Phase 1 remainder) */
	unsigned int n_types = az_type_get_count ();
	unsigned int n_sigs = az_signature_get_count ();
	TEST_ASSERT (n_types > 0);
	uint32_t stat_probe = az_signature_get_type (gcov_type, 1, (const uint32_t[]) { AZ_TYPE_INT64 }, 0);
	TEST_ASSERT (stat_probe != 0);
	/* One new interned node, no new classes */
	TEST_ASSERT_EQUAL_UINT (n_sigs + 1, az_signature_get_count ());
	TEST_ASSERT_EQUAL_UINT (n_types, az_type_get_count ());
}
