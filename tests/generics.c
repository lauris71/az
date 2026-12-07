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
#include <az/instance.h>
#include <az/interface.h>
#include <az/signature.h>
#include <az/types.h>
#include <az/extend.h>
#include <az/collections/collection.h>
#include <az/collections/array-list.h>
#include <az/collections/hash-map.h>
#include <az/collections/hash-set.h>
#include <az/collections/map.h>
#include <az/classes/value-array.h>
#include <az/field.h>
#include <az/function.h>
#include <az/string.h>
#include <az/reference-of.h>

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
/* Declaration validation toys (Phase 4.2) */
static unsigned int gprops_type = 0, gplain_type = 0;
static uint32_t gprop_ok_type = 0, gprop_bad_type = 0;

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
	/* item : T (Phase 4 declaration) */
	az_class_define_property_value (klass, 0, (const uint8_t *) "item", AZ_TYPE_VAR (0), 0, AZ_FIELD_INSTANCE, AZ_FIELD_WRITE_VALUE, 0);
}

/* The hidden-receiver target: args[0] is the bound receiver typecode */
static int
gmap_make (unsigned int n_args, AZStoreElement *args, AZValue *data,
	const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	if (n_args != 2 || !args[0].impl || !args[1].impl) return AZ_INVALID_VALUE;
	*ret_impl = AZ_IMPL_FROM_TYPE (AZ_TYPE_INT32);
	ret_val->int32_v = (int32_t) args[0].uint32_v;
	return AZ_OK;
}

static void
gmap_class_init (AZClass *klass)
{
	klass->generic_idx = (uint16_t) az_register_generics (&gmap_generics);
	/* slot : V (Phase 4 declaration) */
	az_class_define_property_value (klass, 0, (const uint8_t *) "slot", AZ_TYPE_VAR (1), 0, AZ_FIELD_INSTANCE, AZ_FIELD_WRITE_VALUE, 0);
	/* get : function (K) V (specialized method declaration) */
	const AZFunctionSignature *get_sig = az_function_signature_new (0, AZ_TYPE_VAR (1), 1, (const unsigned int[]) { AZ_TYPE_VAR (0) });
	az_class_define_method (klass, 1, (const uint8_t *) "get", get_sig, NULL);
	/* make : hidden-receiver slot - the declared signature is (type, K) -> V,
	 * the call shape is (K) -> V */
	const AZFunctionSignature *make_sig = az_function_signature_new (0, AZ_TYPE_VAR (1), 2, (const unsigned int[]) { AZ_TYPE_UINT32, AZ_TYPE_VAR (0) });
	az_class_define_specialized_method (klass, 2, (const uint8_t *) "make", make_sig, gmap_make);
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

static void
gprops_class_init (AZClass *klass)
{
	/* Generics first: property declarations validate against them */
	klass->generic_idx = (uint16_t) az_register_generics (&gmap_generics);
	az_class_define_property_value (klass, 0, (const uint8_t *) "ok", gprop_ok_type, 1, AZ_FIELD_INSTANCE, AZ_FIELD_WRITE_NONE, 0);
	az_class_define_property_value (klass, 1, (const uint8_t *) "bad", gprop_bad_type, 1, AZ_FIELD_INSTANCE, AZ_FIELD_WRITE_NONE, 0);
}

static void
gplain_class_init (AZClass *klass)
{
	/* Rejected: a generic declaration needs a generic class */
	az_class_define_property_value (klass, 0, (const uint8_t *) "bad", gprop_ok_type, 1, AZ_FIELD_INSTANCE, AZ_FIELD_WRITE_NONE, 0);
}

static void
generic_toys_init (void)
{
	if (gcoll_type) return;
	TEST_ASSERT_NOT_NULL (az_register_interface_type (&gcoll_type, (const unsigned char *) "gcoll", AZ_TYPE_COLLECTION,
		sizeof (GCollClass), sizeof (GCollImplementation), 0, AZ_FLAG_ABSTRACT, 0, 1,
		(void (*) (AZClass *)) gcoll_class_init, NULL, NULL, NULL));
	TEST_ASSERT_NOT_NULL (az_register_interface_type (&gmap_type, (const unsigned char *) "gmap", gcoll_type,
		sizeof (GMapClass), sizeof (GMapImplementation), 0, AZ_FLAG_ABSTRACT, 0, 3,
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
	/* Declaration validation toys (Phase 4.2) */
	gprop_ok_type = az_signature_get_type (gmap_type, 0, 2, (const uint32_t[]) { AZ_TYPE_VAR (0), AZ_TYPE_VAR (1) });
	gprop_bad_type = az_signature_get_type (gmap_type, 0, 2, (const uint32_t[]) { AZ_TYPE_VAR (5), AZ_TYPE_VAR (1) });
	TEST_ASSERT_NOT_NULL (az_register_type (&gprops_type, (const unsigned char *) "gprops", AZ_TYPE_STRUCT,
		sizeof (AZClass), sizeof (uint32_t), AZ_FLAG_FINAL, 0, 2, gprops_class_init, NULL, NULL));
	TEST_ASSERT_NOT_NULL (az_register_type (&gplain_type, (const unsigned char *) "gplain", AZ_TYPE_STRUCT,
		sizeof (AZClass), sizeof (uint32_t), AZ_FLAG_FINAL, 0, 1, gplain_class_init, NULL, NULL));
}

void
test_generics (void)
{
	az_init ();
	generic_toys_init ();

	/* Declaration validation (Phase 4.2): variables index the class's own
	 * parameters; out-of-range variables and generic declarations on
	 * non-generic classes are rejected (the field slot stays empty) */
	AZClass *gprops_klass = AZ_CLASS_FROM_TYPE (gprops_type);
	TEST_ASSERT_EQUAL_UINT (gprop_ok_type, gprops_klass->props_self[0].type);
	TEST_ASSERT_TRUE (AZ_FIELD_IS_GENERIC (&gprops_klass->props_self[0]));
	TEST_ASSERT_EQUAL_UINT (0, gprops_klass->props_self[1].type);
	TEST_ASSERT_EQUAL_UINT (0, AZ_CLASS_FROM_TYPE (gplain_type)->props_self[0].type);

	/* Instantiation (Phase 4.3): VAR substitution through the node tree,
	 * re-interned; concrete typecodes pass through untouched */
	const uint32_t iargs[2] = { AZ_TYPE_STRING, AZ_TYPE_INT32 };
	uint32_t tmpl = az_signature_get_type (gmap_type, 0, 2, (const uint32_t[]) { AZ_TYPE_VAR (0), AZ_TYPE_VAR (1) });
	TEST_ASSERT_TRUE (az_type_is_generic (tmpl));
	TEST_ASSERT_EQUAL_UINT (az_signature_get_type (gmap_type, 0, 2, iargs), az_signature_instantiate (tmpl, 2, iargs));
	/* Substitution follows the declaration order */
	uint32_t swapt = az_signature_get_type (gmap_type, 0, 2, (const uint32_t[]) { AZ_TYPE_VAR (1), AZ_TYPE_VAR (0) });
	TEST_ASSERT_EQUAL_UINT (az_signature_get_type (gmap_type, 0, 2, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_STRING }), az_signature_instantiate (swapt, 2, iargs));
	/* Nested nodes substitute recursively */
	uint32_t nest = az_signature_get_type (gcoll_type, 0, 1, (const uint32_t[]) { tmpl });
	TEST_ASSERT_EQUAL_UINT (az_signature_get_type (gcoll_type, 0, 1, (const uint32_t[]) { az_signature_get_type (gmap_type, 0, 2, iargs) }),
		az_signature_instantiate (nest, 2, iargs));
	/* Partial instantiation leaves a template */
	uint32_t part = az_signature_instantiate (tmpl, 2, (const uint32_t[]) { AZ_TYPE_VAR (2), AZ_TYPE_INT32 });
	TEST_ASSERT_TRUE (az_type_is_generic (part));
	TEST_ASSERT_EQUAL_UINT (az_signature_get_type (gmap_type, 0, 2, (const uint32_t[]) { AZ_TYPE_VAR (2), AZ_TYPE_INT32 }), part);
	/* Concrete input is its own instantiation (same typecode) */
	uint32_t concrete = az_signature_get_type (gmap_type, 0, 2, iargs);
	TEST_ASSERT_EQUAL_UINT (concrete, az_signature_instantiate (concrete, 2, iargs));
	TEST_ASSERT_EQUAL_UINT (AZ_TYPE_INT32, az_signature_instantiate (AZ_TYPE_INT32, 2, iargs));
	TEST_ASSERT_EQUAL_UINT (AZ_TYPE_INT32, az_signature_instantiate (AZ_TYPE_VAR (1), 2, iargs));
	/* Out-of-range variable index is rejected (expected assertion noise) */
	TEST_ASSERT_EQUAL_UINT (0, az_signature_instantiate (AZ_TYPE_VAR (2), 2, iargs));
	/* Function signatures instantiate too (ret + args over VARs) */
	const uint32_t fargs[3] = { AZ_TYPE_STRING, AZ_TYPE_INT32, AZ_TYPE_DOUBLE };
	uint32_t ftmpl = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 3, (const uint32_t[]) { AZ_TYPE_VAR (0), AZ_TYPE_VAR (1), AZ_TYPE_VAR (2) });
	TEST_ASSERT_EQUAL_UINT (az_signature_get_type (AZ_TYPE_FUNCTION, 0, 3, (const uint32_t[]) { AZ_TYPE_STRING, AZ_TYPE_INT32, AZ_TYPE_DOUBLE }),
		az_signature_instantiate (ftmpl, 3, fargs));

	/* Lookup reports the defining class as parameterized by the query
	 * (Phase 4.4): a gcoll property of a gcont<string,int32> query is
	 * defined at gcoll<int32>, a gmap one at gmap<string,int32> */
	uint32_t q_si = az_signature_get_type (gcont_type, 0, 2, (const uint32_t[]) { AZ_TYPE_STRING, AZ_TYPE_INT32 });
	unsigned int def_type;
	const AZImplementation *sub_impl;
	void *sub_inst;
	AZString *pkey = az_string_new ((const uint8_t *) "item");
	int pidx = az_lookup_property (q_si, AZ_IMPL_FROM_TYPE (gcont_type), NULL, pkey, &def_type, &sub_impl, &sub_inst);
	TEST_ASSERT_TRUE (pidx >= 0);
	TEST_ASSERT_EQUAL_UINT (az_signature_get_type (gcoll_type, 0, 1, (const uint32_t[]) { AZ_TYPE_INT32 }), def_type);
	az_string_unref (pkey);
	pkey = az_string_new ((const uint8_t *) "slot");
	pidx = az_lookup_property (q_si, AZ_IMPL_FROM_TYPE (gcont_type), NULL, pkey, &def_type, &sub_impl, &sub_inst);
	TEST_ASSERT_TRUE (pidx >= 0);
	TEST_ASSERT_EQUAL_UINT (az_signature_get_type (gmap_type, 0, 2, (const uint32_t[]) { AZ_TYPE_STRING, AZ_TYPE_INT32 }), def_type);
	az_string_unref (pkey);
	/* Writable parameterized property: the store check runs against the
	 * instantiated type (the Phase 4 soundness gate) */
	void *cinst = az_instance_new (gcont_type);
	TEST_ASSERT_NOT_NULL (cinst);
	int32_t iv = 7;
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_set_property_by_key (q_si, AZ_IMPL_FROM_TYPE (gcont_type), cinst, (const uint8_t *) "slot", AZ_IMPL_FROM_TYPE (AZ_TYPE_INT32), &iv));
	double dv = 3.5;
	/* Expected assertion noise: a double does not fit slot : int32 */
	TEST_ASSERT_EQUAL_INT (AZ_INVALID_VALUE, az_set_property_by_key (q_si, AZ_IMPL_FROM_TYPE (gcont_type), cinst, (const uint8_t *) "slot", AZ_IMPL_FROM_TYPE (AZ_TYPE_DOUBLE), &dv));
	/* The same field follows the query's parameters */
	uint32_t q_fd = az_signature_get_type (gcont_type, 0, 2, (const uint32_t[]) { AZ_TYPE_FLOAT, AZ_TYPE_DOUBLE });
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_set_property_by_key (q_fd, AZ_IMPL_FROM_TYPE (gcont_type), cinst, (const uint8_t *) "slot", AZ_IMPL_FROM_TYPE (AZ_TYPE_DOUBLE), &dv));
	az_instance_delete (gcont_type, cinst);
	/* Function matching runs against the specialized signature:
	 * get : function(K) V is function(string) int32 for gmap<string,int32> */
	uint32_t req_ok = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 2, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_STRING });
	uint32_t req_bad = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 2, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_DOUBLE });
	AZString *gkey = az_string_new ((const uint8_t *) "get");
	int fidx = az_lookup_function (q_si, AZ_IMPL_FROM_TYPE (gcont_type), NULL, gkey, req_ok, &def_type, NULL, NULL);
	TEST_ASSERT_TRUE (fidx >= 0);
	TEST_ASSERT_EQUAL_UINT (az_signature_get_type (gmap_type, 0, 2, (const uint32_t[]) { AZ_TYPE_STRING, AZ_TYPE_INT32 }), def_type);
	TEST_ASSERT_TRUE (az_lookup_function (q_si, AZ_IMPL_FROM_TYPE (gcont_type), NULL, gkey, req_bad, &def_type, NULL, NULL) < 0);
	az_string_unref (gkey);

	/* AZSpecializedMethod (Phase 4.5): a hidden-receiver slot fetch returns
	 * the bound adapter - the call shape elides the receiver and invoke
	 * prepends the receiver typecode as the target's first argument */
	uint32_t make_req = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 2, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_STRING });
	const AZImplementation *bimpl;
	AZValue bval;
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_get_function_by_key (q_si, AZ_IMPL_FROM_TYPE (gcont_type), NULL, (const uint8_t *) "make", make_req, &bimpl, &bval, sizeof (bval)));
	const AZImplementation *vimpl;
	void *vinst = az_value_get_inst (bimpl, &bval, &vimpl);
	AZFunctionInstance *bfn_inst = NULL;
	const AZFunctionImplementation *bfn = (const AZFunctionImplementation *) az_instance_get_interface (vimpl, vinst, AZ_TYPE_FUNCTION, (void **) &bfn_inst);
	TEST_ASSERT_NOT_NULL (bfn);
	/* The adapter presents the call shape */
	TEST_ASSERT_EQUAL_UINT (make_req, az_function_get_signature (bfn, bfn_inst)->sig_type);
	AZString *mstr = az_string_new ((const uint8_t *) "x");
	AZStoreElement margs[1] = { { .impl = AZ_IMPL_FROM_TYPE (AZ_TYPE_STRING), .string = mstr } };
	AZValue mdata[1] = { 0 };
	AZValue mret;
	const AZImplementation *mret_impl = NULL;
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (bfn, bfn_inst, 1, margs, mdata, &mret_impl, &mret, sizeof (mret), NULL));
	/* The target received the query typecode as the hidden first argument */
	TEST_ASSERT_EQUAL_INT ((int32_t) q_si, mret.int32_v);
	az_string_unref (mstr);
	/* The wrong call shape does not resolve */
	uint32_t make_bad = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 2, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_DOUBLE });
	TEST_ASSERT_TRUE (az_get_function_by_key (q_si, AZ_IMPL_FROM_TYPE (gcont_type), NULL, (const uint8_t *) "make", make_bad, &bimpl, &bval, sizeof (bval)) < 0);

	/* Signature interning: structural, per-head */
	uint32_t gcoll_i32 = az_signature_get_type (gcoll_type, 0, 1, (const uint32_t[]) { AZ_TYPE_INT32 });
	uint32_t gcoll_str = az_signature_get_type (gcoll_type, 0, 1, (const uint32_t[]) { AZ_TYPE_STRING });
	uint32_t gcoll_d = az_signature_get_type (gcoll_type, 0, 1, (const uint32_t[]) { AZ_TYPE_DOUBLE });
	uint32_t gmap_si = az_signature_get_type (gmap_type, 0, 2, (const uint32_t[]) { AZ_TYPE_STRING, AZ_TYPE_INT32 });
	uint32_t gmap_is = az_signature_get_type (gmap_type, 0, 2, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_STRING });
	uint32_t gmap_i32_d = az_signature_get_type (gmap_type, 0, 2, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_DOUBLE });
	uint32_t gcont_si = az_signature_get_type (gcont_type, 0, 2, (const uint32_t[]) { AZ_TYPE_STRING, AZ_TYPE_INT32 });
	uint32_t gcont_id = az_signature_get_type (gcont_type, 0, 2, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_DOUBLE });
	uint32_t gsub_s_i32_d = az_signature_get_type (gsub_type, 0, 3, (const uint32_t[]) { AZ_TYPE_STRING, AZ_TYPE_INT32, AZ_TYPE_DOUBLE });
	uint32_t gother_si = az_signature_get_type (gother_type, 0, 2, (const uint32_t[]) { AZ_TYPE_STRING, AZ_TYPE_INT32 });
	TEST_ASSERT_TRUE (gcoll_i32 && gcoll_str && gcoll_d && gmap_si && gmap_is && gmap_i32_d && gcont_si && gcont_id && gsub_s_i32_d && gother_si);
	/* Interning is structural: identical (head, params) is the same typecode */
	TEST_ASSERT_EQUAL_UINT (gmap_si, az_signature_get_type (gmap_type, 0, 2, (const uint32_t[]) { AZ_TYPE_STRING, AZ_TYPE_INT32 }));
	/* The varargs form is identical up to the params */
	TEST_ASSERT_EQUAL_UINT (gmap_si, az_signature_get_type_va (gmap_type, 0, 2, AZ_TYPE_STRING, AZ_TYPE_INT32));
	TEST_ASSERT_EQUAL_UINT (gcoll_i32, az_signature_get_type_va (gcoll_type, 0, 1, AZ_TYPE_INT32));
	/* Fixed arity: the head's declared parameter count is enforced at interning */
	TEST_ASSERT_EQUAL_UINT (0, az_signature_get_type (gmap_type, 0, 1, (const uint32_t[]) { AZ_TYPE_INT32 }));
	TEST_ASSERT_EQUAL_UINT (0, az_signature_get_type (gmap_type, 0, 3, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_INT32, AZ_TYPE_INT32 }));
	TEST_ASSERT_EQUAL_UINT (0, az_signature_get_type (gcoll_type, 0, 2, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_INT32 }));
	TEST_ASSERT_EQUAL_UINT (0, az_signature_get_type (gcoll_type, 0, 0, NULL));
	/* Non-parameterizable heads take no parameters */
	TEST_ASSERT_EQUAL_UINT (0, az_signature_get_type (AZ_TYPE_STRUCT, 0, 1, (const uint32_t[]) { AZ_TYPE_INT32 }));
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
	uint32_t gcoll_u32 = az_signature_get_type (gcoll_type, 0, 1, (const uint32_t[]) { AZ_TYPE_UINT32 });
	uint32_t gcoll_any = az_signature_get_type (gcoll_type, 0, 1, (const uint32_t[]) { AZ_TYPE_ANY });
	uint32_t gcov_u32 = az_signature_get_type (gcov_type, 0, 1, (const uint32_t[]) { AZ_TYPE_UINT32 });
	uint32_t gcov_any = az_signature_get_type (gcov_type, 0, 1, (const uint32_t[]) { AZ_TYPE_ANY });
	uint32_t gcov_gcov_u32 = az_signature_get_type (gcov_type, 0, 1, (const uint32_t[]) { gcov_u32 });
	uint32_t gcov_gcov_any = az_signature_get_type (gcov_type, 0, 1, (const uint32_t[]) { gcov_any });
	uint32_t gcontra_u32 = az_signature_get_type (gcontra_type, 0, 1, (const uint32_t[]) { AZ_TYPE_UINT32 });
	uint32_t gcontra_any = az_signature_get_type (gcontra_type, 0, 1, (const uint32_t[]) { AZ_TYPE_ANY });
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
	uint32_t gmap_nested = az_signature_get_type (gmap_type, 0, 2, (const uint32_t[]) { AZ_TYPE_STRING, gcoll_i32 });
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
	uint32_t stat_probe = az_signature_get_type (gcov_type, 0, 1, (const uint32_t[]) { AZ_TYPE_INT64 });
	TEST_ASSERT (stat_probe != 0);
	/* One new interned node, no new classes */
	TEST_ASSERT_EQUAL_UINT (n_sigs + 1, az_signature_get_count ());
	TEST_ASSERT_EQUAL_UINT (n_types, az_type_get_count ());
}

/* Dummy key/element functions for the collection instances (no entries are
 * stored, the tests only query signatures) */
static uint64_t
coll_test_hash (const AZImplementation *impl, const void *inst, uint64_t seed)
{
	return 0;
}

static unsigned int
coll_test_equal (const AZImplementation *lhs_impl, const void *lhs_inst, const AZImplementation *rhs_impl, const void *rhs_inst)
{
	return 0;
}

/*
 * The basic collections wired to the generics framework: the interface heads
 * (collection/set/map/list) are parameterized and the concrete classes
 * (hash-set/hash-map/array-list) route to them through iface_maps; instances
 * answer their instantiation from the runtime element types.
 */
void
test_collections (void)
{
	az_init ();
	/* The generic heads intern parameterized signatures with fixed arity */
	uint32_t coll_i32 = az_signature_get_type (AZ_TYPE_COLLECTION, 0, 1, (const uint32_t[]) { AZ_TYPE_INT32 });
	uint32_t coll_str = az_signature_get_type (AZ_TYPE_COLLECTION, 0, 1, (const uint32_t[]) { AZ_TYPE_STRING });
	uint32_t set_str = az_signature_get_type (AZ_TYPE_SET, 0, 1, (const uint32_t[]) { AZ_TYPE_STRING });
	uint32_t list_i32 = az_signature_get_type (AZ_TYPE_LIST, 0, 1, (const uint32_t[]) { AZ_TYPE_INT32 });
	uint32_t map_si = az_signature_get_type (AZ_TYPE_MAP, 0, 2, (const uint32_t[]) { AZ_TYPE_STRING, AZ_TYPE_INT32 });
	uint32_t map_is = az_signature_get_type (AZ_TYPE_MAP, 0, 2, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_STRING });
	uint32_t hset_str = az_signature_get_type (AZ_TYPE_HASH_SET, 0, 1, (const uint32_t[]) { AZ_TYPE_STRING });
	uint32_t hmap_si = az_signature_get_type (AZ_TYPE_HASH_MAP, 0, 2, (const uint32_t[]) { AZ_TYPE_STRING, AZ_TYPE_INT32 });
	uint32_t alist_i32 = az_signature_get_type (AZ_TYPE_ARRAY_LIST, 0, 1, (const uint32_t[]) { AZ_TYPE_INT32 });
	TEST_ASSERT_TRUE (coll_i32 && coll_str && set_str && list_i32 && map_si && map_is && hset_str && hmap_si && alist_i32);
	/* Fixed arity is the heads' declared parameter count */
	TEST_ASSERT_EQUAL_UINT (0, az_signature_get_type (AZ_TYPE_MAP, 0, 1, (const uint32_t[]) { AZ_TYPE_INT32 }));
	TEST_ASSERT_EQUAL_UINT (0, az_signature_get_type (AZ_TYPE_HASH_MAP, 0, 3, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_INT32, AZ_TYPE_INT32 }));
	TEST_ASSERT_EQUAL_UINT (0, az_signature_get_type (AZ_TYPE_HASH_SET, 0, 2, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_INT32 }));
	TEST_ASSERT_EQUAL_UINT (0, az_signature_get_type (AZ_TYPE_COLLECTION, 0, 0, NULL));

	/* Interface-parent lattice: map<K,V> is-a collection<V> */
	TEST_ASSERT_TRUE (az_type_is_a (map_si, coll_i32));
	TEST_ASSERT_FALSE (az_type_is_a (map_si, coll_str));
	TEST_ASSERT_TRUE (az_type_is_a (set_str, coll_str));
	TEST_ASSERT_TRUE (az_type_is_a (list_i32, coll_i32));

	/* Concrete heads reach their parameterized interfaces (iface_maps);
	 * super-interfaces compose through the interface's parent mapping */
	TEST_ASSERT_TRUE (az_type_implements (hmap_si, map_si));
	TEST_ASSERT_FALSE (az_type_implements (hmap_si, map_is));
	TEST_ASSERT_TRUE (az_type_implements (hmap_si, coll_i32));
	TEST_ASSERT_FALSE (az_type_implements (hmap_si, coll_str));
	TEST_ASSERT_TRUE (az_type_implements (hset_str, set_str));
	TEST_ASSERT_TRUE (az_type_implements (hset_str, coll_str));
	TEST_ASSERT_FALSE (az_type_implements (hset_str, list_i32));
	TEST_ASSERT_TRUE (az_type_implements (alist_i32, list_i32));
	TEST_ASSERT_TRUE (az_type_implements (alist_i32, coll_i32));

	/* Assignability unifies the parent and interface routes */
	TEST_ASSERT_TRUE (az_type_is_assignable_to (hmap_si, map_si));
	TEST_ASSERT_TRUE (az_type_is_assignable_to (hmap_si, coll_i32));
	TEST_ASSERT_FALSE (az_type_is_assignable_to (hmap_si, coll_str));
	TEST_ASSERT_TRUE (az_type_is_assignable_to (map_si, coll_i32));
	TEST_ASSERT_FALSE (az_type_is_assignable_to (map_si, coll_str));
	TEST_ASSERT_TRUE (az_type_is_assignable_to (hset_str, coll_str));
	TEST_ASSERT_TRUE (az_type_is_assignable_to (alist_i32, coll_i32));
	TEST_ASSERT_FALSE (az_type_is_assignable_to (alist_i32, map_si));

	/* Instance signatures: class-tied hooks answer each implementation view's
	 * own parameterization (the instance-side mirror of the type-level views) */
	AZHashMap *hmap = az_hash_map_new (coll_test_hash, coll_test_equal, AZ_TYPE_STRING, AZ_TYPE_INT32, 8, 0, 0, 0);
	TEST_ASSERT_NOT_NULL (hmap);
	TEST_ASSERT_EQUAL_UINT (hmap_si, az_instance_get_signature (AZ_IMPL_FROM_TYPE (AZ_TYPE_HASH_MAP), hmap));
	/* The map interface view answers map<K,V> */
	void *map_inst = NULL;
	const AZImplementation *map_view = az_instance_get_interface (AZ_IMPL_FROM_TYPE (AZ_TYPE_HASH_MAP), hmap, AZ_TYPE_MAP, &map_inst);
	TEST_ASSERT_NOT_NULL (map_view);
	TEST_ASSERT_EQUAL_UINT (map_si, az_instance_get_signature (map_view, map_inst));
	/* The keyset sub-view answers set<K> */
	AZSet *keys_inst = NULL;
	const AZSetImplementation *keys_view = az_map_get_keys ((const AZMapImplementation *) map_view, (AZMap *) map_inst, &keys_inst);
	TEST_ASSERT_NOT_NULL (keys_view);
	TEST_ASSERT_EQUAL_UINT (set_str, az_instance_get_signature ((const AZImplementation *) keys_view, keys_inst));
	uint8_t buf[128];
	TEST_ASSERT_TRUE (az_signature_to_string (az_signature_from_type (hmap_si), buf, sizeof (buf)) > 0);
	TEST_ASSERT_EQUAL_STRING ("AZHashMap<string, int32>", (const char *) buf);
	az_hash_map_unref (hmap);

	AZHashSet *hset = az_hash_set_new (coll_test_hash, coll_test_equal, AZ_TYPE_STRING, 8, 0, 0);
	TEST_ASSERT_NOT_NULL (hset);
	TEST_ASSERT_EQUAL_UINT (hset_str, az_instance_get_signature (AZ_IMPL_FROM_TYPE (AZ_TYPE_HASH_SET), hset));
	/* The set interface view answers set<E> */
	void *set_inst = NULL;
	const AZImplementation *set_view = az_instance_get_interface (AZ_IMPL_FROM_TYPE (AZ_TYPE_HASH_SET), hset, AZ_TYPE_SET, &set_inst);
	TEST_ASSERT_NOT_NULL (set_view);
	TEST_ASSERT_EQUAL_UINT (set_str, az_instance_get_signature (set_view, set_inst));
	az_signature_to_string (az_signature_from_type (hset_str), buf, sizeof (buf));
	TEST_ASSERT_EQUAL_STRING ("AZHashSet<string>", (const char *) buf);
	az_hash_set_unref (hset);

	AZArrayList *alist = az_array_list_new (AZ_TYPE_INT32, 0);
	TEST_ASSERT_NOT_NULL (alist);
	TEST_ASSERT_EQUAL_UINT (alist_i32, az_instance_get_signature (AZ_IMPL_FROM_TYPE (AZ_TYPE_ARRAY_LIST), alist));
	/* The list interface view answers list<E> */
	void *list_inst = NULL;
	const AZImplementation *list_view = az_instance_get_interface (AZ_IMPL_FROM_TYPE (AZ_TYPE_ARRAY_LIST), alist, AZ_TYPE_LIST, &list_inst);
	TEST_ASSERT_NOT_NULL (list_view);
	TEST_ASSERT_EQUAL_UINT (list_i32, az_instance_get_signature (list_view, list_inst));
	az_signature_to_string (az_signature_from_type (alist_i32), buf, sizeof (buf));
	TEST_ASSERT_EQUAL_STRING ("AZArrayList<int32>", (const char *) buf);
	az_array_list_unref (alist);

	/* Uninitialized instances answer no signature */
	AZHashMap *fresh = (AZHashMap *) az_instance_new (AZ_TYPE_HASH_MAP);
	TEST_ASSERT_NOT_NULL (fresh);
	TEST_ASSERT_EQUAL_UINT (0, az_instance_get_signature (AZ_IMPL_FROM_TYPE (AZ_TYPE_HASH_MAP), fresh));
	az_hash_map_unref (fresh);

	/* Instance-level queries resolve the inherent signature: an instance
	 * answers its instantiation, not just the family class */
	AZHashMap *qmap = az_hash_map_new (coll_test_hash, coll_test_equal, AZ_TYPE_STRING, AZ_TYPE_INT32, 8, 0, 0, 0);
	TEST_ASSERT_NOT_NULL (qmap);
	const AZImplementation *qmap_impl = AZ_IMPL_FROM_TYPE (AZ_TYPE_HASH_MAP);
	/* The family class alone does not answer for the instantiation ... */
	TEST_ASSERT_FALSE (az_type_is_a (AZ_TYPE_HASH_MAP, hmap_si));
	/* ... but the instance does */
	TEST_ASSERT_TRUE (az_instance_is_a (qmap_impl, qmap, hmap_si));
	TEST_ASSERT_TRUE (az_instance_implements (qmap_impl, qmap, map_si));
	TEST_ASSERT_TRUE (az_instance_implements (qmap_impl, qmap, coll_i32));
	TEST_ASSERT_FALSE (az_instance_implements (qmap_impl, qmap, coll_str));
	TEST_ASSERT_FALSE (az_instance_implements (qmap_impl, qmap, map_is));
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_value_fits_type (qmap_impl, qmap, map_si));
	TEST_ASSERT_EQUAL_INT (AZ_INVALID_TYPE, az_value_fits_type (qmap_impl, qmap, coll_str));
	/* A typed null answers for the type itself only (a null box does not dig) */
	TEST_ASSERT_TRUE (az_instance_is_a (qmap_impl, NULL, AZ_TYPE_HASH_MAP));
	TEST_ASSERT_FALSE (az_instance_is_a (qmap_impl, NULL, hmap_si));
	az_hash_map_unref (qmap);

	/* Mutation through the interface virtuals; the verbs follow the slot
	 * handle (set: add/remove on the element, map: set/remove on the key,
	 * list: set_element/remove_element on the index) */
	AZHashSet *mset = az_hash_set_new (NULL, NULL, AZ_TYPE_INT32, 8, 0, 0);
	TEST_ASSERT_NOT_NULL (mset);
	void *mset_inst = NULL;
	const AZSetImplementation *mset_view = (const AZSetImplementation *) az_instance_get_interface (AZ_IMPL_FROM_TYPE (AZ_TYPE_HASH_SET), mset, AZ_TYPE_SET, &mset_inst);
	TEST_ASSERT_NOT_NULL (mset_view);
	int32_t ev = 7;
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_set_add (mset_view, (AZSet *) mset_inst, &AZInt32Klass.impl, &ev));
	TEST_ASSERT_EQUAL_UINT (1, az_collection_get_size (&mset_view->collection_impl, (AZCollection *) mset_inst));
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_set_remove (mset_view, (AZSet *) mset_inst, &AZInt32Klass.impl, &ev));
	TEST_ASSERT_EQUAL_INT (AZ_NOT_FOUND, az_set_remove (mset_view, (AZSet *) mset_inst, &AZInt32Klass.impl, &ev));
	az_hash_set_unref (mset);

	AZHashMap *mmap = az_hash_map_new (NULL, NULL, AZ_TYPE_INT32, AZ_TYPE_INT32, 8, 0, 0, 0);
	TEST_ASSERT_NOT_NULL (mmap);
	void *mmap_inst = NULL;
	const AZMapImplementation *mmap_view = (const AZMapImplementation *) az_instance_get_interface (AZ_IMPL_FROM_TYPE (AZ_TYPE_HASH_MAP), mmap, AZ_TYPE_MAP, &mmap_inst);
	TEST_ASSERT_NOT_NULL (mmap_view);
	int32_t k = 1, v = 2;
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_map_set (mmap_view, (AZMap *) mmap_inst, &AZInt32Klass.impl, &k, &AZInt32Klass.impl, &v));
	TEST_ASSERT_EQUAL_UINT (1, az_collection_get_size (&mmap_view->collection_impl, (AZCollection *) mmap_inst));
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_map_remove (mmap_view, (AZMap *) mmap_inst, &AZInt32Klass.impl, &k));
	TEST_ASSERT_EQUAL_INT (AZ_NOT_FOUND, az_map_remove (mmap_view, (AZMap *) mmap_inst, &AZInt32Klass.impl, &k));
	az_hash_map_unref (mmap);

	AZArrayList *malist = az_array_list_new (AZ_TYPE_INT32, 0);
	TEST_ASSERT_NOT_NULL (malist);
	void *malist_inst = NULL;
	const AZListImplementation *malist_view = (const AZListImplementation *) az_instance_get_interface (AZ_IMPL_FROM_TYPE (AZ_TYPE_ARRAY_LIST), malist, AZ_TYPE_LIST, &malist_inst);
	TEST_ASSERT_NOT_NULL (malist_view);
	int32_t lv = 5;
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_list_insert_element (malist_view, malist_inst, 0, &AZInt32Klass.impl, &lv));
	/* append == insert at size */
	lv = 6;
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_list_insert_element (malist_view, malist_inst, az_collection_get_size (&malist_view->collection_impl, (AZCollection *) malist_inst), &AZInt32Klass.impl, &lv));
	/* set replaces in place (no growth) */
	lv = 9;
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_list_set_element (malist_view, malist_inst, 1, &AZInt32Klass.impl, &lv));
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_list_remove_element (malist_view, malist_inst, 0));
	TEST_ASSERT_EQUAL_UINT (1, az_collection_get_size (&malist_view->collection_impl, (AZCollection *) malist_inst));
	AZValue lval;
	TEST_ASSERT (az_list_get_element (malist_view, malist_inst, 0, &lval, sizeof (lval)) == AZ_IMPL_FROM_TYPE (AZ_TYPE_INT32));
	TEST_ASSERT_EQUAL_INT32 (9, lval.int32_v);
	az_array_list_unref (malist);

	/* Read-only implementations: missing mutation virtuals answer
	 * AZ_NOT_IMPLEMENTED (the established missing-virtual code) */
	AZSetImplementation ro_set = { 0 };
	TEST_ASSERT_EQUAL_INT (AZ_NOT_IMPLEMENTED, az_set_add (&ro_set, NULL, &AZInt32Klass.impl, &ev));
	TEST_ASSERT_EQUAL_INT (AZ_NOT_IMPLEMENTED, az_set_remove (&ro_set, NULL, &AZInt32Klass.impl, &ev));
	AZMapImplementation ro_map = { 0 };
	TEST_ASSERT_EQUAL_INT (AZ_NOT_IMPLEMENTED, az_map_set (&ro_map, NULL, &AZInt32Klass.impl, &k, &AZInt32Klass.impl, &v));
	TEST_ASSERT_EQUAL_INT (AZ_NOT_IMPLEMENTED, az_map_remove (&ro_map, NULL, &AZInt32Klass.impl, &k));
	AZListImplementation ro_list = { 0 };
	TEST_ASSERT_EQUAL_INT (AZ_NOT_IMPLEMENTED, az_list_set_element (&ro_list, NULL, 0, &AZInt32Klass.impl, &lv));
	TEST_ASSERT_EQUAL_INT (AZ_NOT_IMPLEMENTED, az_list_insert_element (&ro_list, NULL, 0, &AZInt32Klass.impl, &lv));
	TEST_ASSERT_EQUAL_INT (AZ_NOT_IMPLEMENTED, az_list_remove_element (&ro_list, NULL, 0));

	/* ValueArray is a list conformer: value-array<E> provides list<E> and
	 * collection<E>, and each view answers its own parameterization */
	AZValueArray *varray = az_value_array_new (AZ_TYPE_INT32, 2);
	TEST_ASSERT_NOT_NULL (varray);
	uint32_t va_si = az_instance_get_signature (AZ_IMPL_FROM_TYPE (AZ_TYPE_VALUE_ARRAY), varray);
	TEST_ASSERT_TRUE (va_si != 0);
	TEST_ASSERT_TRUE (az_type_implements (va_si, list_i32));
	TEST_ASSERT_TRUE (az_type_implements (va_si, coll_i32));
	TEST_ASSERT_FALSE (az_type_implements (va_si, coll_str));
	TEST_ASSERT_TRUE (az_type_is_assignable_to (va_si, list_i32));
	/* The list interface view answers list<E> */
	void *va_list_inst = NULL;
	const AZImplementation *va_list_view = az_instance_get_interface (AZ_IMPL_FROM_TYPE (AZ_TYPE_VALUE_ARRAY), varray, AZ_TYPE_LIST, &va_list_inst);
	TEST_ASSERT_NOT_NULL (va_list_view);
	TEST_ASSERT_EQUAL_UINT (list_i32, az_instance_get_signature (va_list_view, va_list_inst));
	uint8_t vbuf[128];
	TEST_ASSERT_TRUE (az_signature_to_string (az_signature_from_type (va_si), vbuf, sizeof (vbuf)) > 0);
	TEST_ASSERT_EQUAL_STRING ("AZValueArray<int32>", (const char *) vbuf);
	az_reference_unref ((AZReferenceClass *) AZ_CLASS_FROM_TYPE (AZ_TYPE_VALUE_ARRAY), (AZReference *) varray);
}

/*
 * ReferenceOf is generics-aware: ReferenceOf<HashMap<string,int32>> provides
 * the interfaces map<string,int32> and collection<int32> (the marked
 * parameter's interface views propagate through the wrapper), while
 * instantiations are never implicit subtypes of each other - ReferenceOf<Dog>
 * is not ReferenceOf<Animal>, not as is_a and not as assignability (the
 * parameter is invariant; covariant relations would need declared mapped
 * parents, which this family deliberately does not declare).
 */
void
test_referenceof (void)
{
	az_init ();
	generic_toys_init ();
	/* Fixtures: gcont<K,V> is a value class implementing gmap<K,V> (which
	 * extends gcoll<V>), dog/animal a plain value subclass pair */
	uint32_t gcoll_i32 = az_signature_get_type (gcoll_type, 0, 1, (const uint32_t[]) { AZ_TYPE_INT32 });
	uint32_t gcoll_str = az_signature_get_type (gcoll_type, 0, 1, (const uint32_t[]) { AZ_TYPE_STRING });
	uint32_t gmap_si = az_signature_get_type (gmap_type, 0, 2, (const uint32_t[]) { AZ_TYPE_STRING, AZ_TYPE_INT32 });
	uint32_t gmap_is = az_signature_get_type (gmap_type, 0, 2, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_STRING });
	uint32_t gcont_si = az_signature_get_type (gcont_type, 0, 2, (const uint32_t[]) { AZ_TYPE_STRING, AZ_TYPE_INT32 });
	TEST_ASSERT_TRUE (gcoll_i32 && gcoll_str && gmap_si && gmap_is && gcont_si);

	/* The family head interns ReferenceOf<T> with fixed arity */
	uint32_t ref_gcont = az_signature_get_type (AZ_TYPE_ABSTRACT_REFERENCE_OF, 0, 1, (const uint32_t[]) { gcont_si });
	uint32_t ref_gmap_is = az_signature_get_type (AZ_TYPE_ABSTRACT_REFERENCE_OF, 0, 1, (const uint32_t[]) { gmap_is });
	TEST_ASSERT_TRUE (ref_gcont && ref_gmap_is && ref_gcont != ref_gmap_is);
	TEST_ASSERT_EQUAL_UINT (ref_gcont, az_signature_get_type_va (AZ_TYPE_ABSTRACT_REFERENCE_OF, 0, 1, gcont_si));
	TEST_ASSERT_EQUAL_UINT (0, az_signature_get_type (AZ_TYPE_ABSTRACT_REFERENCE_OF, 0, 2, (const uint32_t[]) { gcont_si, gcont_si }));
	TEST_ASSERT_EQUAL_UINT (0, az_signature_get_type (AZ_TYPE_ABSTRACT_REFERENCE_OF, 0, 0, NULL));

	/* Provision: ReferenceOf<gcont<string,int32>> provides gmap<string,int32>
	 * and (through the gmap lattice) gcoll<int32> */
	TEST_ASSERT_TRUE (az_type_implements (ref_gcont, gmap_si));
	TEST_ASSERT_TRUE (az_type_implements (ref_gcont, gcoll_i32));
	TEST_ASSERT_FALSE (az_type_implements (ref_gcont, gcoll_str));
	TEST_ASSERT_FALSE (az_type_implements (ref_gcont, gmap_is));
	/* The parameter itself does not propagate: the wrapper is not its content */
	TEST_ASSERT_FALSE (az_type_is_a (ref_gcont, gcont_si));
	TEST_ASSERT_FALSE (az_type_is_assignable_to (ref_gcont, gcont_si));

	/* The materialized class provides the same through its companion */
	unsigned int ref_cls = AZ_TYPE_REFERENCE_OF (gcont_si);
	TEST_ASSERT_EQUAL_UINT (ref_gcont, az_type_get_companion (ref_cls));
	TEST_ASSERT_TRUE (az_type_implements (ref_cls, gmap_si));
	TEST_ASSERT_TRUE (az_type_implements (ref_cls, gcoll_i32));
	TEST_ASSERT_FALSE (az_type_implements (ref_cls, gcoll_str));
	TEST_ASSERT_TRUE (az_type_is_a (ref_cls, ref_gcont));
	TEST_ASSERT_TRUE (az_type_is_a (ref_cls, AZ_TYPE_ABSTRACT_REFERENCE_OF));

	/* Assignability: interface targets accept the provider */
	TEST_ASSERT_TRUE (az_type_is_assignable_to (ref_gcont, gmap_si));
	TEST_ASSERT_TRUE (az_type_is_assignable_to (ref_gcont, gcoll_i32));
	TEST_ASSERT_FALSE (az_type_is_assignable_to (ref_gcont, gcoll_str));
	TEST_ASSERT_TRUE (az_type_is_assignable_to (ref_cls, gmap_si));
	TEST_ASSERT_TRUE (az_type_is_assignable_to (ref_cls, ref_gcont));

	/* The verdict: instantiations are never implicit subtypes of each other -
	 * no covariance in T, nominally or at the signature level */
	unsigned int animal_type = 0, dog_type = 0;
	TEST_ASSERT_NOT_NULL (az_register_type (&animal_type, (const unsigned char *) "testanimal", AZ_TYPE_STRUCT, sizeof (AZClass), sizeof (uint32_t), 0, 0, 0, NULL, NULL, NULL));
	TEST_ASSERT_NOT_NULL (az_register_type (&dog_type, (const unsigned char *) "testdog", animal_type, sizeof (AZClass), sizeof (uint32_t), AZ_FLAG_FINAL, 0, 0, NULL, NULL, NULL));
	TEST_ASSERT_TRUE (az_type_is_a (dog_type, animal_type));
	uint32_t ref_dog = az_signature_get_type (AZ_TYPE_ABSTRACT_REFERENCE_OF, 0, 1, (const uint32_t[]) { dog_type });
	uint32_t ref_animal = az_signature_get_type (AZ_TYPE_ABSTRACT_REFERENCE_OF, 0, 1, (const uint32_t[]) { animal_type });
	TEST_ASSERT_TRUE (ref_dog && ref_animal);
	TEST_ASSERT_FALSE (az_type_is_a (ref_dog, ref_animal));
	TEST_ASSERT_FALSE (az_type_is_assignable_to (ref_dog, ref_animal));
	unsigned int ref_dog_cls = AZ_TYPE_REFERENCE_OF (dog_type);
	unsigned int ref_animal_cls = AZ_TYPE_REFERENCE_OF (animal_type);
	TEST_ASSERT_FALSE (az_type_is_a (ref_dog_cls, ref_animal_cls));
	TEST_ASSERT_FALSE (az_type_is_assignable_to (ref_dog_cls, ref_animal_cls));
	TEST_ASSERT_TRUE (az_type_is_assignable_to (ref_dog_cls, ref_dog));

	/* Signature rendering */
	uint8_t buf[128];
	TEST_ASSERT_TRUE (az_signature_to_string (az_signature_from_type (ref_gcont), buf, sizeof (buf)) > 0);
	TEST_ASSERT_EQUAL_STRING ("ReferenceOf<gcont<string, int32>>", (const char *) buf);

	/* Instance side: the reference answers its own instantiation and the
	 * contained value's interfaces through delegation */
	AZReferenceOf *ref = (AZReferenceOf *) az_instance_new (ref_cls);
	TEST_ASSERT_NOT_NULL (ref);
	TEST_ASSERT_EQUAL_UINT (ref_gcont, az_instance_get_signature (AZ_IMPL_FROM_TYPE (ref_cls), ref));
	void *gmap_inst = NULL;
	const AZImplementation *gmap_view = az_instance_get_interface (AZ_IMPL_FROM_TYPE (ref_cls), ref, gmap_type, &gmap_inst);
	TEST_ASSERT_NOT_NULL (gmap_view);
	TEST_ASSERT_NOT_NULL (gmap_inst);
	/* Value-only: blocks and references are not wrapped */
	TEST_ASSERT_EQUAL_UINT (0, az_reference_of_get_type (AZ_TYPE_HASH_MAP));
	az_instance_delete (ref_cls, ref);
}
