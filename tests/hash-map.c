#define __HASH_MAP_TEST_C__

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <arikkei/hash.h>
#include <az/az.h>
#include <az/base.h>
#include <az/value.h>
#include <az/interface.h>
#include <az/instance.h>
#include <az/packed-value.h>
#include <az/collections/collection.h>
#include <az/collections/map.h>
#include <az/collections/set.h>
#include <az/collections/hash-map.h>
#include <az/function.h>
#include <az/properties.h>
#include <az/signature.h>

#include "unity/unity.h"

#define NUM_ENTRIES 10000

static void test_map_new(void);
static void test_map_methods(void);

static uint64_t
int32_hash(const AZImplementation *key_impl, const void *key_inst, uint64_t seed)
{
    return arikkei_hash_bytes(key_inst, 4, seed);
}

static unsigned int
int32_equal(const AZImplementation *lhs_impl, const void *lhs_inst, const AZImplementation *rhs_impl, const void *rhs_inst)
{
    return *((const uint32_t *) lhs_inst) == *((const uint32_t *) rhs_inst);
}

static AZHashMap *
hash_map_setup(unsigned int root_size)
{
    AZHashMap *hmap = az_hash_map_new(int32_hash, int32_equal, AZ_TYPE_INT32, AZ_TYPE_INT32, root_size, 1234567890, 4, 4);
    TEST_ASSERT_NOT_NULL(hmap);
    return hmap;
}

static unsigned int
remove_odd_val(const AZImplementation *key_impl, const void *key, const AZImplementation *val_impl, const void *val, void *data)
{
    return *((const int32_t *) val) & 1;
}

static void
test_insert_remove(int32_t *keys, int32_t *vals, unsigned int n_entries)
{
    AZHashMap *hmap = hash_map_setup(31);

    void *coll_inst;
    AZCollectionImplementation *coll_impl = (AZCollectionImplementation *) az_instance_get_interface(AZ_IMPL_FROM_TYPE(AZ_TYPE_HASH_MAP), hmap, AZ_TYPE_COLLECTION, &coll_inst);
    TEST_ASSERT_EQUAL_UINT(az_collection_get_element_type(coll_impl, coll_inst), AZ_TYPE_INT32);

    for (unsigned int i = 0; i < n_entries; i++) {
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_insert(hmap, &AZInt32Klass.impl, &keys[i], &AZInt32Klass.impl, &vals[i]));
    }

    TEST_ASSERT_EQUAL_UINT(n_entries, hmap->size);

    for (unsigned int i = 0; i < n_entries; i++) {
        TEST_ASSERT(az_hash_map_contains(hmap, &AZInt32Klass.impl, &keys[i]));
        const int32_t *found = (const int32_t *) az_hash_map_lookup(hmap, &AZInt32Klass.impl, &keys[i]);
        TEST_ASSERT_NOT_NULL(found);
        TEST_ASSERT_EQUAL_INT32(vals[i], *found);
    }

    for (unsigned int i = 0; i < n_entries; i += 2) {
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_remove(hmap, &AZInt32Klass.impl, &keys[i]));
        TEST_ASSERT(!az_hash_map_contains(hmap, &AZInt32Klass.impl, &keys[i]));
    }

    TEST_ASSERT_EQUAL_UINT(n_entries / 2, hmap->size);

    for (unsigned int i = 1; i < n_entries; i += 2) {
        TEST_ASSERT(az_hash_map_contains(hmap, &AZInt32Klass.impl, &keys[i]));
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_remove(hmap, &AZInt32Klass.impl, &keys[i]));
        TEST_ASSERT(!az_hash_map_contains(hmap, &AZInt32Klass.impl, &keys[i]));
    }

    TEST_ASSERT_EQUAL_UINT(0, hmap->size);

    az_hash_map_unref(hmap);
}

static void
test_insert_remove_all(int32_t *keys, int32_t *vals, unsigned int n_entries)
{
    AZHashMap *hmap = hash_map_setup(31);

    for (unsigned int i = 0; i < n_entries; i++) {
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_insert(hmap, &AZInt32Klass.impl, &keys[i], &AZInt32Klass.impl, &vals[i]));
    }

    TEST_ASSERT_EQUAL_UINT(n_entries, hmap->size);

    int n_removed = az_hash_map_remove_all(hmap, remove_odd_val, NULL);
    TEST_ASSERT_TRUE(n_removed > 0);
    TEST_ASSERT_EQUAL_UINT(n_entries - n_removed, hmap->size);

    for (unsigned int i = 0; i < n_entries; i++) {
        if (vals[i] & 1) {
            TEST_ASSERT(!az_hash_map_contains(hmap, &AZInt32Klass.impl, &keys[i]));
        } else {
            TEST_ASSERT(az_hash_map_contains(hmap, &AZInt32Klass.impl, &keys[i]));
        }
    }

    TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_clear(hmap));
    TEST_ASSERT_EQUAL_UINT(0, hmap->size);

    for (unsigned int i = 0; i < NUM_ENTRIES; i++) {
        TEST_ASSERT(!az_hash_map_contains(hmap, &AZInt32Klass.impl, &keys[i]));
    }

    az_hash_map_unref(hmap);
}

static void
test_overwrite_remove_val(int32_t *keys, int32_t *vals, unsigned int n_entries)
{
    AZHashMap *hmap = hash_map_setup(31);

    for (unsigned int i = 0; i < NUM_ENTRIES; i++) {
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_insert(hmap, &AZInt32Klass.impl, &keys[i], &AZInt32Klass.impl, &vals[i]));
    }

    TEST_ASSERT_EQUAL_UINT(NUM_ENTRIES, hmap->size);

    for (unsigned int i = 0; i < NUM_ENTRIES; i++) {
        uint32_t new_val = vals[i] + 1000;
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_insert(hmap, &AZInt32Klass.impl, &keys[i], &AZInt32Klass.impl, &new_val));
    }

    TEST_ASSERT_EQUAL_UINT(NUM_ENTRIES, hmap->size);

    for (unsigned int i = 0; i < NUM_ENTRIES; i++) {
        const int32_t *found = (const int32_t *) az_hash_map_lookup(hmap, &AZInt32Klass.impl, &keys[i]);
        TEST_ASSERT_NOT_NULL(found);
        TEST_ASSERT_EQUAL_INT32(vals[i] + 1000, *found);
    }

    TEST_ASSERT_EQUAL_UINT(NUM_ENTRIES, hmap->size);

    for (unsigned int i = 0; i < NUM_ENTRIES; i++) {
        uint32_t new_val = vals[i] + 1000;
        TEST_ASSERT(az_hash_map_contains_val(hmap, &AZInt32Klass.impl, &new_val));
    }

    int32_t absent_val = -999999;
    TEST_ASSERT(!az_hash_map_contains_val(hmap, &AZInt32Klass.impl, &absent_val));

    TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_clear(hmap));
    uint32_t new_val_0 = vals[0] + 1000;
    TEST_ASSERT(!az_hash_map_contains_val(hmap, &AZInt32Klass.impl, &new_val_0));

    for (unsigned int i = 0; i < NUM_ENTRIES; i++) {
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_insert(hmap, &AZInt32Klass.impl, &keys[i], &AZInt32Klass.impl, &vals[i]));
    }

    for (unsigned int i = 0; i < NUM_ENTRIES; i++) {
        TEST_ASSERT(az_hash_map_contains_val(hmap, &AZInt32Klass.impl, &vals[i]));
    }

    TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_remove(hmap, &AZInt32Klass.impl, &keys[0]));
    TEST_ASSERT(!az_hash_map_contains_val(hmap, &AZInt32Klass.impl, &vals[0]));
    for (unsigned int i = 1; i < NUM_ENTRIES; i++) {
        TEST_ASSERT(az_hash_map_contains_val(hmap, &AZInt32Klass.impl, &vals[i]));
    }

    az_hash_map_unref(hmap);
}

typedef struct { unsigned int count; unsigned int stop_at; } ForallCtx;

static int
count_pairs (const AZImplementation *key_impl, const void *key, const AZImplementation *val_impl, const void *val, void *data)
{
    ForallCtx *ctx = (ForallCtx *) data;
    ctx->count += 1;
    if (ctx->stop_at && (ctx->count >= ctx->stop_at)) return AZ_ITERATION_STOP;
    return AZ_OK;
}

static int
fail_pairs (const AZImplementation *key_impl, const void *key, const AZImplementation *val_impl, const void *val, void *data)
{
    ((ForallCtx *) data)->count += 1;
    return AZ_NOT_FOUND;
}

static void
test_forall(int32_t *keys, int32_t *vals, unsigned int n_entries)
{
    AZHashMap *hmap = hash_map_setup(31);
    for (unsigned int i = 0; i < n_entries; i++) {
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_insert(hmap, &AZInt32Klass.impl, &keys[i], &AZInt32Klass.impl, &vals[i]));
    }
    /* Full iteration returns AZ_OK */
    ForallCtx ctx = { 0, 0 };
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_forall(hmap, count_pairs, &ctx));
    TEST_ASSERT_EQUAL_UINT(n_entries, ctx.count);
    /* Early stop echoes the token */
    ctx.count = 0;
    ctx.stop_at = 3;
    TEST_ASSERT_EQUAL_INT(AZ_ITERATION_STOP, az_hash_map_forall(hmap, count_pairs, &ctx));
    TEST_ASSERT_EQUAL_UINT(3, ctx.count);
    /* Errors are propagated */
    ctx.count = 0;
    TEST_ASSERT_EQUAL_INT(AZ_NOT_FOUND, az_hash_map_forall(hmap, fail_pairs, &ctx));
    TEST_ASSERT_EQUAL_UINT(1, ctx.count);
    az_hash_map_unref(hmap);
}

static void
test_iterator(int32_t *keys, int32_t *vals, unsigned int n_entries)
{
    AZHashMap *hmap = hash_map_setup(31);
    for (unsigned int i = 0; i < n_entries; i++) {
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_insert(hmap, &AZInt32Klass.impl, &keys[i], &AZInt32Klass.impl, &vals[i]));
    }

    void *map_inst;
    AZMapImplementation *map_impl = (AZMapImplementation *) az_instance_get_interface(AZ_IMPL_FROM_TYPE(AZ_TYPE_HASH_MAP), hmap, AZ_TYPE_MAP, &map_inst);
    void *coll_inst = map_inst;
    AZCollectionImplementation *coll_impl = (AZCollectionImplementation *) map_impl;

    unsigned int count = 0;
    AZValue iter;
    const AZImplementation *iter_impl = az_collection_get_iterator(coll_impl, coll_inst, &iter);
    while (iter_impl) {
        AZValue val;
        const AZImplementation *elem_impl = az_collection_get_element(coll_impl, coll_inst, &iter, &val, sizeof(AZValue));
        TEST_ASSERT_NOT_NULL(elem_impl);

        AZValue kval;
        const AZImplementation *key_ret = az_map_get_key(map_impl, map_inst, &iter, &kval, sizeof(AZValue));
        TEST_ASSERT_NOT_NULL(key_ret);

        const int32_t *lookup_val = (const int32_t *) az_hash_map_lookup(hmap, &AZInt32Klass.impl, &kval.int32_v);
        TEST_ASSERT_NOT_NULL(lookup_val);
        TEST_ASSERT_EQUAL_INT32(val.int32_v, *lookup_val);

        count++;
        iter_impl = az_collection_iterator_next(coll_impl, coll_inst, &iter);
    }

    TEST_ASSERT_EQUAL_UINT(n_entries, count);

    TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_clear(hmap));
    TEST_ASSERT_EQUAL_UINT(0, hmap->size);

    iter_impl = az_collection_get_iterator(coll_impl, coll_inst, &iter);
    TEST_ASSERT_NULL(iter_impl);

    az_hash_map_unref(hmap);
}

static void
test_keyset(int32_t *keys, int32_t *vals, unsigned int n_entries)
{
    AZHashMap *hmap = hash_map_setup(31);

    for (unsigned int i = 0; i < n_entries; i++) {
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_insert(hmap, &AZInt32Klass.impl, &keys[i], &AZInt32Klass.impl, &vals[i]));
    }

    void *map_inst;
    AZMapImplementation *map_impl = (AZMapImplementation *) az_instance_get_interface(AZ_IMPL_FROM_TYPE(AZ_TYPE_HASH_MAP), hmap, AZ_TYPE_MAP, &map_inst);

    AZSet *keyset_inst;
    const AZSetImplementation *keyset = az_map_get_keys(map_impl, map_inst, &keyset_inst);
    TEST_ASSERT_NOT_NULL(keyset);

    const AZCollectionImplementation *keyset_coll = &keyset->collection_impl;
    TEST_ASSERT_EQUAL_UINT(n_entries, az_collection_get_size(keyset_coll, (AZCollection *) keyset_inst));
    TEST_ASSERT_EQUAL_UINT(AZ_TYPE_INT32, az_collection_get_element_type(keyset_coll, (AZCollection *) keyset_inst));

    unsigned int count = 0;
    AZValue iter;
    const AZImplementation *iter_impl = az_collection_get_iterator(keyset_coll, (AZCollection *) keyset_inst, &iter);
    while (iter_impl) {
        AZValue kval;
        const AZImplementation *elem_impl = az_collection_get_element(keyset_coll, (AZCollection *) keyset_inst, &iter, &kval, sizeof(AZValue));
        TEST_ASSERT_NOT_NULL(elem_impl);

        TEST_ASSERT(az_hash_map_contains(hmap, &AZInt32Klass.impl, &kval.int32_v));

        count++;
        iter_impl = az_collection_iterator_next(keyset_coll, (AZCollection *) keyset_inst, &iter);
    }

    TEST_ASSERT_EQUAL_UINT(n_entries, count);

    for (unsigned int i = 0; i < n_entries; i++) {
        TEST_ASSERT(az_collection_contains(keyset_coll, (AZCollection *) keyset_inst, &AZInt32Klass.impl, &keys[i]));
    }

    int32_t absent_key = -999999;
    TEST_ASSERT(!az_collection_contains(keyset_coll, (AZCollection *) keyset_inst, &AZInt32Klass.impl, &absent_key));

    az_hash_map_unref(hmap);
}

static void
test_type_rejection(void)
{
    AZHashMap *hmap = hash_map_setup(31);
    int32_t key = 1, val = 2;
    double wrong = 1.0;
    /* Wrong key/value types are rejected */
    TEST_ASSERT_EQUAL_INT(AZ_INVALID_TYPE, az_hash_map_insert(hmap, &AZDoubleKlass.impl, &wrong, &AZInt32Klass.impl, &val));
    TEST_ASSERT_EQUAL_INT(AZ_INVALID_TYPE, az_hash_map_insert(hmap, &AZInt32Klass.impl, &key, &AZDoubleKlass.impl, &wrong));
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_insert(hmap, &AZInt32Klass.impl, &key, &AZInt32Klass.impl, &val));
    TEST_ASSERT_EQUAL_INT(AZ_INVALID_TYPE, az_hash_map_remove(hmap, &AZDoubleKlass.impl, &wrong));
    TEST_ASSERT(!az_hash_map_contains(hmap, &AZDoubleKlass.impl, &wrong));
    TEST_ASSERT(NULL == az_hash_map_lookup(hmap, &AZDoubleKlass.impl, &wrong));
    TEST_ASSERT(!az_hash_map_contains_val(hmap, &AZDoubleKlass.impl, &wrong));
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_remove(hmap, &AZInt32Klass.impl, &key));
    TEST_ASSERT_EQUAL_INT(AZ_NOT_FOUND, az_hash_map_remove(hmap, &AZInt32Klass.impl, &key));
    az_hash_map_unref(hmap);
}

/* The null admission rule (az_value_fits_type): untyped null (impl == NULL)
 * is a value only in ANY-typed slots; typed null (impl != NULL, inst == NULL)
 * is block-only */
static void
test_null_admission(void)
{
    AZHashMap *any_map = az_hash_map_new(NULL, NULL, AZ_TYPE_ANY, AZ_TYPE_ANY, 8, 0, 0, 0);
    TEST_ASSERT_NOT_NULL(any_map);
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_insert(any_map, NULL, NULL, NULL, NULL));
    TEST_ASSERT(az_hash_map_contains(any_map, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_remove(any_map, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(AZ_NOT_FOUND, az_hash_map_remove(any_map, NULL, NULL));

    int32_t v = 3;
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_insert(any_map, NULL, NULL, &AZInt32Klass.impl, &v));
    const int32_t *found = (const int32_t *) az_hash_map_lookup(any_map, NULL, NULL);
    TEST_ASSERT_NOT_NULL(found);
    TEST_ASSERT_EQUAL_INT32(3, *found);
    az_hash_map_unref(any_map);

    AZHashMap *str_map = az_hash_map_new(NULL, NULL, AZ_TYPE_STRING, AZ_TYPE_INT32, 8, 0, 0, 0);
    TEST_ASSERT_NOT_NULL(str_map);
    TEST_ASSERT_EQUAL_INT(AZ_NULL_VALUE, az_hash_map_insert(str_map, NULL, NULL, &AZInt32Klass.impl, &v));
    TEST_ASSERT_EQUAL_INT(AZ_NULL_VALUE, az_hash_map_insert(str_map, AZ_IMPL_FROM_TYPE(AZ_TYPE_STRING), NULL, &AZInt32Klass.impl, NULL));
    /* Typed null keys are admitted for block key types */
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_map_insert(str_map, AZ_IMPL_FROM_TYPE(AZ_TYPE_STRING), NULL, &AZInt32Klass.impl, &v));
    TEST_ASSERT(az_hash_map_contains(str_map, AZ_IMPL_FROM_TYPE(AZ_TYPE_STRING), NULL));
    az_hash_map_unref(str_map);
}

void
test_hash_map(void)
{
    az_init();

    int32_t keys[NUM_ENTRIES];
    int32_t vals[NUM_ENTRIES];

    srand(42);
    for (unsigned int i = 0; i < NUM_ENTRIES; i++) {
        keys[i] = (int32_t) i;
        vals[i] = (int32_t) rand();
    }

    test_insert_remove(keys, vals, NUM_ENTRIES);

    test_type_rejection();
    test_iterator(keys, vals, NUM_ENTRIES);

    test_forall(keys, vals, NUM_ENTRIES);

    test_keyset(keys, vals, NUM_ENTRIES);

    test_insert_remove_all(keys, vals, NUM_ENTRIES);

    test_overwrite_remove_val(keys, vals, NUM_ENTRIES);

    test_null_admission();

    test_map_new();
    test_map_methods();
}

/* Hidden-receiver constructors: the slots declare (type) and (type, expected);
 * the fetch presents the call shapes and the adapter prepends the query
 * typecode at invoke. new(expected) never reallocates for up to expected
 * items. */
static void
test_map_new(void)
{
	unsigned int mtype = AZ_TYPE_HASH_MAP;
	/* map-style query with distinct key/value types catches any parameter swap */
	uint32_t map_si = az_signature_get_type (mtype, 0, 2, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_INT64 });
	const AZImplementation *bimpl;
	AZValue bval;
	/* new(expected) */
	uint32_t call_sig = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 2, (const uint32_t[]) { map_si, AZ_TYPE_INT64 });
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_get_function_by_key (map_si, AZ_IMPL_FROM_TYPE (mtype), NULL,
		(const uint8_t *) "new", call_sig, &bimpl, &bval, sizeof (bval)));
	const AZImplementation *vimpl;
	void *vinst = az_value_get_inst (bimpl, &bval, &vimpl);
	AZFunctionInstance *fn_inst = NULL;
	const AZFunctionImplementation *fn = (const AZFunctionImplementation *) az_instance_get_interface (vimpl, vinst, AZ_TYPE_FUNCTION, (void **) &fn_inst);
	TEST_ASSERT_NOT_NULL (fn);
	AZStoreElement args[1] = { { .impl = AZ_IMPL_FROM_TYPE (AZ_TYPE_INT64), .int64_v = 9 } };
	AZValue data[1] = { 0 };
	AZValue ret;
	const AZImplementation *ret_impl = NULL;
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (fn, fn_inst, 1, args, data, &ret_impl, &ret, sizeof (ret), NULL));
	TEST_ASSERT_EQUAL_PTR (AZ_IMPL_FROM_TYPE (mtype), ret_impl);
	AZHashMap *hmap = (AZHashMap *) ret.reference;
	TEST_ASSERT_EQUAL_UINT (0, hmap->size);
	TEST_ASSERT_EQUAL_UINT (AZ_TYPE_INT32, hmap->key_type);
	TEST_ASSERT_EQUAL_UINT (AZ_TYPE_INT64, hmap->val_type);
	/* root_size = expected / 3; entries = root + expected - 1 */
	TEST_ASSERT_EQUAL_UINT (3, hmap->root_size);
	TEST_ASSERT_EQUAL_UINT (11, hmap->allocated_size);
	/* The guarantee: up to expected items, no reallocation */
	unsigned int allocated = hmap->allocated_size;
	for (int32_t i = 0; i < 9; i++) {
		int64_t v = i;
		TEST_ASSERT_EQUAL_INT (AZ_OK, az_hash_map_insert (hmap, AZ_IMPL_FROM_TYPE (AZ_TYPE_INT32), &i, AZ_IMPL_FROM_TYPE (AZ_TYPE_INT64), &v));
	}
	TEST_ASSERT_EQUAL_UINT (9, hmap->size);
	TEST_ASSERT_EQUAL_UINT (allocated, hmap->allocated_size);
	az_hash_map_unref (hmap);
	/* new(): reserves nothing beyond the minimum */
	uint32_t empty_sig = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 1, (const uint32_t[]) { map_si });
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_get_function_by_key (map_si, AZ_IMPL_FROM_TYPE (mtype), NULL,
		(const uint8_t *) "new", empty_sig, &bimpl, &bval, sizeof (bval)));
	vinst = az_value_get_inst (bimpl, &bval, &vimpl);
	fn = (const AZFunctionImplementation *) az_instance_get_interface (vimpl, vinst, AZ_TYPE_FUNCTION, (void **) &fn_inst);
	TEST_ASSERT_NOT_NULL (fn);
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (fn, fn_inst, 0, NULL, data, &ret_impl, &ret, sizeof (ret), NULL));
	hmap = (AZHashMap *) ret.reference;
	TEST_ASSERT_EQUAL_UINT (0, hmap->size);
	TEST_ASSERT_EQUAL_UINT (3, hmap->root_size);
	TEST_ASSERT_EQUAL_UINT (3, hmap->allocated_size);
	az_hash_map_unref (hmap);
	/* A wrong call shape does not resolve */
	uint32_t bad_sig = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 2, (const uint32_t[]) { map_si, AZ_TYPE_STRING });
	TEST_ASSERT_TRUE (az_get_function_by_key (map_si, AZ_IMPL_FROM_TYPE (mtype), NULL,
		(const uint8_t *) "new", bad_sig, &bimpl, &bval, sizeof (bval)) < 0);
}

/* Methods of the map<K,V> capability - defined on AZMap and dispatched
 * through the map frontends (receiver-as-arg-0 convention) */
static const AZFunctionImplementation *
fetch_method (AZFunctionInstance **fn_inst, AZValue *bval, uint32_t map_si, const char *key, uint32_t call_sig)
{
	const AZImplementation *bimpl;
	if (az_get_function_by_key (map_si, AZ_IMPL_FROM_TYPE (AZ_TYPE_HASH_MAP), NULL,
		(const uint8_t *) key, call_sig, &bimpl, bval, sizeof (*bval)) != AZ_OK) return NULL;
	const AZImplementation *vimpl;
	void *vinst = az_value_get_inst (bimpl, bval, &vimpl);
	return (const AZFunctionImplementation *) az_instance_get_interface (vimpl, vinst, AZ_TYPE_FUNCTION, (void **) fn_inst);
}

static void
test_map_methods(void)
{
	unsigned int mtype = AZ_TYPE_HASH_MAP;
	/* map<int32, int64> - distinct key/value types catch any parameter swap */
	uint32_t map_si = az_signature_get_type (mtype, 0, 2, (const uint32_t[]) { AZ_TYPE_INT32, AZ_TYPE_INT64 });
	/* set : (this, int32, int64) -> void; get : (this, int32) -> int64; remove : (this, int32) -> void */
	uint32_t set_sig = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 4, (const uint32_t[]) { AZ_TYPE_NONE, mtype, AZ_TYPE_INT32, AZ_TYPE_INT64 });
	uint32_t get_sig = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 3, (const uint32_t[]) { AZ_TYPE_INT64, mtype, AZ_TYPE_INT32 });
	uint32_t remove_sig = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 3, (const uint32_t[]) { AZ_TYPE_NONE, mtype, AZ_TYPE_INT32 });
	/* Each fetched value is its own function instance - keep them apart */
	AZValue set_val, get_val, remove_val;
	AZFunctionInstance *set_inst = NULL, *get_inst = NULL, *remove_inst = NULL;
	const AZFunctionImplementation *set_fn = fetch_method (&set_inst, &set_val, map_si, "set", set_sig);
	TEST_ASSERT_NOT_NULL (set_fn);
	const AZFunctionImplementation *get_fn = fetch_method (&get_inst, &get_val, map_si, "get", get_sig);
	TEST_ASSERT_NOT_NULL (get_fn);
	const AZFunctionImplementation *remove_fn = fetch_method (&remove_inst, &remove_val, map_si, "remove", remove_sig);
	TEST_ASSERT_NOT_NULL (remove_fn);
	AZHashMap *hmap = az_hash_map_new (int32_hash, int32_equal, AZ_TYPE_INT32, AZ_TYPE_INT64, 8, 1234567890, 4, 8);
	TEST_ASSERT_NOT_NULL (hmap);
	AZStoreElement args[3] = {
		{ .impl = AZ_IMPL_FROM_TYPE (mtype), .block = hmap },
		{ .impl = AZ_IMPL_FROM_TYPE (AZ_TYPE_INT32), .int32_v = 1 },
		{ .impl = AZ_IMPL_FROM_TYPE (AZ_TYPE_INT64), .int64_v = 42 },
	};
	AZValue data[3] = { 0 };
	AZValue ret;
	const AZImplementation *ret_impl = NULL;
	/* set(key, value) */
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (set_fn, set_inst, 3, args, data, &ret_impl, &ret, sizeof (ret), NULL));
	TEST_ASSERT_EQUAL_UINT (1, hmap->size);
	/* get(key) */
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (get_fn, get_inst, 2, args, data, &ret_impl, &ret, sizeof (ret), NULL));
	TEST_ASSERT_EQUAL_INT64 (42, ret.int64_v);
	/* get(missing key) */
	args[1].int32_v = 2;
	TEST_ASSERT_EQUAL_INT (AZ_NOT_FOUND, az_function_invoke (get_fn, get_inst, 2, args, data, &ret_impl, &ret, sizeof (ret), NULL));
	/* set replaces in place */
	args[1].int32_v = 1;
	args[2].int64_v = 43;
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (set_fn, set_inst, 3, args, data, &ret_impl, &ret, sizeof (ret), NULL));
	TEST_ASSERT_EQUAL_UINT (1, hmap->size);
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (get_fn, get_inst, 2, args, data, &ret_impl, &ret, sizeof (ret), NULL));
	TEST_ASSERT_EQUAL_INT64 (43, ret.int64_v);
	/* remove(key) */
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (remove_fn, remove_inst, 2, args, data, &ret_impl, &ret, sizeof (ret), NULL));
	TEST_ASSERT_EQUAL_UINT (0, hmap->size);
	/* remove(missing key) */
	TEST_ASSERT_EQUAL_INT (AZ_NOT_FOUND, az_function_invoke (remove_fn, remove_inst, 2, args, data, &ret_impl, &ret, sizeof (ret), NULL));
	az_hash_map_unref (hmap);
}
