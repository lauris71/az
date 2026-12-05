#define __HASH_SET_TEST_C__

#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>

#include <arikkei/arikkei-dict.h>
#include <az/az.h>
#include <az/base.h>
#include <az/value.h>
#include <az/packed-value.h>
#include <az/interface.h>
#include <az/instance.h>
#include <az/collections/collection.h>
#include <az/collections/hash-set.h>

#include "unity/unity.h"
#include "test-types.h"

#define NUM_ENTRIES 10000

static uint64_t
any_hash(const AZImplementation *el_impl, const void *el_inst, uint64_t seed)
{
    return az_instance_hash(el_impl, el_inst, seed);
}

static unsigned int
any_equal(const AZImplementation *lhs_impl, const void *lhs, const AZImplementation *rhs_impl, const void *rhs)
{
    return az_instance_is_identical(lhs_impl, lhs, rhs_impl, rhs);
}

static uint64_t
int32_hash(const AZImplementation *el_impl, const void *el_inst, uint64_t seed)
{
    return arikkei_int32_hash(el_inst, seed);
}

static unsigned int
int32_equal(const AZImplementation *lhs_impl, const void *lhs, const AZImplementation *rhs_impl, const void *rhs)
{
    return *((const uint32_t *) lhs) == *((const uint32_t *) rhs);
}

static unsigned int
align16(unsigned int v)
{
    return (v + 15) & ~(unsigned int) 15;
}

static AZHashSet *
hash_set_setup()
{
    AZHashSet *hset = az_hash_set_new(int32_hash, int32_equal, AZ_TYPE_INT32, 31, 1234567890, 0);
    TEST_ASSERT_NOT_NULL(hset);
    return hset;
}

static unsigned int
remove_odd_elem(const AZImplementation *el_impl, const void *elem, void *data)
{
    return *((const int32_t *) elem) & 1;
}

static void
test_insert_remove(int32_t *elems, unsigned int n_entries)
{
    AZHashSet *hset = hash_set_setup();

    for (unsigned int i = 0; i < n_entries; i++) {
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_insert(hset, &AZInt32Klass.impl, &elems[i]));
    }

    TEST_ASSERT_EQUAL_UINT(n_entries, hset->size);

    for (unsigned int i = 0; i < n_entries; i++) {
        TEST_ASSERT(az_hash_set_contains(hset, &AZInt32Klass.impl, &elems[i]));
    }

    for (unsigned int i = 0; i < n_entries; i += 2) {
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_remove(hset, &AZInt32Klass.impl, &elems[i]));
        TEST_ASSERT(!az_hash_set_contains(hset, &AZInt32Klass.impl, &elems[i]));
        TEST_ASSERT_EQUAL_INT(AZ_NOT_FOUND, az_hash_set_remove(hset, &AZInt32Klass.impl, &elems[i]));
    }

    TEST_ASSERT_EQUAL_UINT(n_entries / 2, hset->size);

    for (unsigned int i = 1; i < n_entries; i += 2) {
        TEST_ASSERT(az_hash_set_contains(hset, &AZInt32Klass.impl, &elems[i]));
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_remove(hset, &AZInt32Klass.impl, &elems[i]));
        TEST_ASSERT(!az_hash_set_contains(hset, &AZInt32Klass.impl, &elems[i]));
        TEST_ASSERT_EQUAL_INT(AZ_NOT_FOUND, az_hash_set_remove(hset, &AZInt32Klass.impl, &elems[i]));
    }

    TEST_ASSERT_EQUAL_UINT(0, hset->size);

    az_hash_set_unref(hset);
}

static void
test_insert_duplicate(int32_t *elems, unsigned int n_entries)
{
    AZHashSet *hset = hash_set_setup();

    for (unsigned int i = 0; i < n_entries; i++) {
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_insert(hset, &AZInt32Klass.impl, &elems[i]));
    }

    TEST_ASSERT_EQUAL_UINT(n_entries, hset->size);

    for (unsigned int i = 0; i < n_entries; i++) {
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_insert(hset, &AZInt32Klass.impl, &elems[i]));
    }

    TEST_ASSERT_EQUAL_UINT(n_entries, hset->size);

    az_hash_set_unref(hset);
}

static void
test_insert_remove_all(int32_t *elems, unsigned int n_entries)
{
    AZHashSet *hset = hash_set_setup();

    for (unsigned int i = 0; i < n_entries; i++) {
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_insert(hset, &AZInt32Klass.impl, &elems[i]));
    }

    TEST_ASSERT_EQUAL_UINT(n_entries, hset->size);

    int n_removed = az_hash_set_remove_all(hset, remove_odd_elem, NULL);
    TEST_ASSERT_TRUE(n_removed > 0);
    TEST_ASSERT_EQUAL_UINT(n_entries - n_removed, hset->size);

    for (unsigned int i = 0; i < n_entries; i++) {
        if (elems[i] & 1) {
            TEST_ASSERT(!az_hash_set_contains(hset, &AZInt32Klass.impl, &elems[i]));
        } else {
            TEST_ASSERT(az_hash_set_contains(hset, &AZInt32Klass.impl, &elems[i]));
        }
    }

    TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_clear(hset));
    TEST_ASSERT_EQUAL_UINT(0, hset->size);

    for (unsigned int i = 0; i < NUM_ENTRIES; i++) {
        TEST_ASSERT(!az_hash_set_contains(hset, &AZInt32Klass.impl, &elems[i]));
    }

    az_hash_set_unref(hset);
}

typedef struct { unsigned int count; unsigned int stop_at; } ForallCtx;

static int
count_elems (const AZImplementation *el_impl, const void *elem, void *data)
{
    ForallCtx *ctx = (ForallCtx *) data;
    ctx->count += 1;
    if (ctx->stop_at && (ctx->count >= ctx->stop_at)) return AZ_ITERATION_STOP;
    return AZ_OK;
}

static int
fail_elems (const AZImplementation *el_impl, const void *elem, void *data)
{
    ((ForallCtx *) data)->count += 1;
    return AZ_NOT_FOUND;
}

static void
test_forall(int32_t *elems, unsigned int n_entries)
{
    AZHashSet *hset = hash_set_setup();
    for (unsigned int i = 0; i < n_entries; i++) {
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_insert(hset, &AZInt32Klass.impl, &elems[i]));
    }
    /* Full iteration returns AZ_OK */
    ForallCtx ctx = { 0, 0 };
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_forall(hset, count_elems, &ctx));
    TEST_ASSERT_EQUAL_UINT(n_entries, ctx.count);
    /* Early stop echoes the token */
    ctx.count = 0;
    ctx.stop_at = 3;
    TEST_ASSERT_EQUAL_INT(AZ_ITERATION_STOP, az_hash_set_forall(hset, count_elems, &ctx));
    TEST_ASSERT_EQUAL_UINT(3, ctx.count);
    /* Errors are propagated */
    ctx.count = 0;
    TEST_ASSERT_EQUAL_INT(AZ_NOT_FOUND, az_hash_set_forall(hset, fail_elems, &ctx));
    TEST_ASSERT_EQUAL_UINT(1, ctx.count);
    az_hash_set_unref(hset);
}

static void
test_iterator(int32_t *elems, unsigned int n_entries)
{
    AZHashSet *hset = hash_set_setup();

    for (unsigned int i = 0; i < n_entries; i++) {
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_insert(hset, &AZInt32Klass.impl, &elems[i]));
    }

    void *hset_inst;
    const AZCollectionImplementation *coll = (const AZCollectionImplementation *) az_instance_get_interface(AZ_IMPL_FROM_TYPE(AZ_TYPE_HASH_SET), hset, AZ_TYPE_COLLECTION, &hset_inst);
    TEST_ASSERT_NOT_NULL(coll);
    TEST_ASSERT_EQUAL_PTR(hset, hset_inst);

    unsigned int count = 0;
    AZValue iter;
    const AZImplementation *iter_impl = az_collection_get_iterator(coll, (AZCollection *) hset, &iter);
    while (iter_impl) {
        AZValue val;
        const AZImplementation *elem_impl = az_collection_get_element(coll, (AZCollection *) hset, &iter, &val, sizeof(AZValue));
        TEST_ASSERT_NOT_NULL(elem_impl);

        TEST_ASSERT(az_hash_set_contains(hset, &AZInt32Klass.impl, &val.int32_v));

        count++;
        iter_impl = az_collection_iterator_next(coll, (AZCollection *) hset, &iter);
    }

    TEST_ASSERT_EQUAL_UINT(n_entries, count);

    TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_clear(hset));
    TEST_ASSERT_EQUAL_UINT(0, hset->size);

    iter_impl = az_collection_get_iterator(coll, (AZCollection *) hset, &iter);
    TEST_ASSERT_NULL(iter_impl);

    az_hash_set_unref(hset);
}

static void
test_collection_interface(int32_t *elems, unsigned int n_entries)
{
    AZHashSet *hset = hash_set_setup();

    for (unsigned int i = 0; i < n_entries; i++) {
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_insert(hset, &AZInt32Klass.impl, &elems[i]));
    }

    void *hset_inst;
    const AZCollectionImplementation *coll = (const AZCollectionImplementation *) az_instance_get_interface(AZ_IMPL_FROM_TYPE(AZ_TYPE_HASH_SET), hset, AZ_TYPE_COLLECTION, &hset_inst);
    TEST_ASSERT_NOT_NULL(coll);
    TEST_ASSERT_EQUAL_PTR(hset, hset_inst);

    TEST_ASSERT_EQUAL_UINT(AZ_TYPE_INT32, az_collection_get_element_type(coll, (AZCollection *) hset));
    TEST_ASSERT_EQUAL_UINT(n_entries, az_collection_get_size(coll, (AZCollection *) hset));
    TEST_ASSERT(az_collection_contains(coll, (AZCollection *) hset, &AZInt32Klass.impl, &elems[0]));
    TEST_ASSERT(!az_collection_contains(coll, (AZCollection *) hset, &AZInt32Klass.impl, &(int32_t){-999999}));

    az_hash_set_unref(hset);
}

static void
test_mixed_objects(void)
{
    enum { N_OBJS = 50 };
    AZHashSet *hset;
    /* Default hash/equal over mixed value and reference elements */
    hset = az_hash_set_new(NULL, NULL, AZ_TYPE_ANY, 17, 1234567890, 0);
    TEST_ASSERT_NOT_NULL(hset);

    int32_t vals[N_OBJS];
    TestObject *objs[N_OBJS];

    /* Mix plain values and reference objects into one set */
    for (unsigned int i = 0; i < N_OBJS; i++) {
        vals[i] = (int32_t) i;
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_insert(hset, &AZInt32Klass.impl, &vals[i]));
        objs[i] = test_object_new(i);
        TEST_ASSERT_NOT_NULL(objs[i]);
        TEST_ASSERT_EQUAL_UINT(1, objs[i]->object.reference.refcount);
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_insert(hset, AZ_IMPL_FROM_TYPE(TEST_TYPE_OBJECT), objs[i]));
        /* The set holds its own reference */
        TEST_ASSERT_EQUAL_UINT(2, objs[i]->object.reference.refcount);
    }
    TEST_ASSERT_EQUAL_UINT(2 * N_OBJS, hset->size);

    /* contains sees both kinds */
    for (unsigned int i = 0; i < N_OBJS; i++) {
        TEST_ASSERT_TRUE(az_hash_set_contains(hset, &AZInt32Klass.impl, &vals[i]));
        TEST_ASSERT_TRUE(az_hash_set_contains(hset, AZ_IMPL_FROM_TYPE(TEST_TYPE_OBJECT), objs[i]));
    }

    /* remove releases the set's reference of the removed object */
    for (unsigned int i = 0; i < N_OBJS; i += 2) {
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_remove(hset, AZ_IMPL_FROM_TYPE(TEST_TYPE_OBJECT), objs[i]));
        TEST_ASSERT_FALSE(az_hash_set_contains(hset, AZ_IMPL_FROM_TYPE(TEST_TYPE_OBJECT), objs[i]));
        TEST_ASSERT_EQUAL_UINT(1, objs[i]->object.reference.refcount);
    }
    TEST_ASSERT_EQUAL_UINT(N_OBJS + N_OBJS / 2, hset->size);

    /* clear releases the set's references of all remaining objects */
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_clear(hset));
    TEST_ASSERT_EQUAL_UINT(0, hset->size);
    for (unsigned int i = 1; i < N_OBJS; i += 2) {
        TEST_ASSERT_FALSE(az_hash_set_contains(hset, AZ_IMPL_FROM_TYPE(TEST_TYPE_OBJECT), objs[i]));
        TEST_ASSERT_EQUAL_UINT(1, objs[i]->object.reference.refcount);
    }

    /* Drop our own references */
    for (unsigned int i = 0; i < N_OBJS; i++) {
        az_object_unref(&objs[i]->object);
    }
    az_hash_set_unref(hset);
}

/* The null admission rule (az_value_fits_type): untyped null (impl == NULL)
 * is a value only in ANY-typed slots; typed null (impl != NULL, inst == NULL)
 * is block-only */
static void
test_null_admission(void)
{
    AZHashSet *any_set = az_hash_set_new(NULL, NULL, AZ_TYPE_ANY, 8, 0, 0);
    TEST_ASSERT_NOT_NULL(any_set);
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_insert(any_set, NULL, NULL));
    TEST_ASSERT(az_hash_set_contains(any_set, NULL, NULL));
    TEST_ASSERT_EQUAL_UINT(1, any_set->size);
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_remove(any_set, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(AZ_NOT_FOUND, az_hash_set_remove(any_set, NULL, NULL));
    az_hash_set_unref(any_set);

    AZHashSet *i32_set = az_hash_set_new(NULL, NULL, AZ_TYPE_INT32, 8, 0, 0);
    TEST_ASSERT_NOT_NULL(i32_set);
    TEST_ASSERT_EQUAL_INT(AZ_NULL_VALUE, az_hash_set_insert(i32_set, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(AZ_NULL_VALUE, az_hash_set_insert(i32_set, &AZInt32Klass.impl, NULL));
    TEST_ASSERT(!az_hash_set_contains(i32_set, NULL, NULL));
    int32_t v = 1;
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_insert(i32_set, &AZInt32Klass.impl, &v));
    az_hash_set_unref(i32_set);

    /* Typed null is admitted for block types */
    AZHashSet *str_set = az_hash_set_new(NULL, NULL, AZ_TYPE_STRING, 8, 0, 0);
    TEST_ASSERT_NOT_NULL(str_set);
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_insert(str_set, AZ_IMPL_FROM_TYPE(AZ_TYPE_STRING), NULL));
    TEST_ASSERT(az_hash_set_contains(str_set, AZ_IMPL_FROM_TYPE(AZ_TYPE_STRING), NULL));
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_remove(str_set, AZ_IMPL_FROM_TYPE(AZ_TYPE_STRING), NULL));
    az_hash_set_unref(str_set);
}

void
test_hash_set(void)
{
    az_init();

    int32_t elems[NUM_ENTRIES];

    srand(42);
    for (unsigned int i = 0; i < NUM_ENTRIES; i++) {
        elems[i] = (int32_t) i;
    }

    test_insert_remove(elems, NUM_ENTRIES);
    test_insert_duplicate(elems, NUM_ENTRIES);
    test_insert_remove_all(elems, NUM_ENTRIES);
    test_forall(elems, NUM_ENTRIES);
    test_iterator(elems, NUM_ENTRIES);
    test_collection_interface(elems, NUM_ENTRIES);
    test_mixed_objects();
    test_null_admission();

    AZHashSet *hset;
    hset = az_hash_set_new(any_hash, any_equal, AZ_TYPE_ANY, 31, 1234567890, 0);
    TEST_ASSERT_NOT_NULL(hset);

    static AZPackedValue vals[1000] = {0};

    for (unsigned int i = 0; i < 1000; i++) {
        /* Create random struct */
        uint8_t b[256];
        unsigned int size = 1u << (rand() & 7);
        unsigned int type = TEST_TYPE_STRUCT(size);
        az_instance_init_by_type(b, type);
        while (az_hash_set_contains(hset, AZ_IMPL_FROM_TYPE(type), b)) {
            size = 1u << (rand() & 7);
            type = TEST_TYPE_STRUCT(size);
            az_instance_init_by_type(b, type);
        }
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_packed_value_set(&vals[i], AZ_IMPL_FROM_TYPE(type), b));

        /* Pass the packed handle as-is: boxed values are unboxed by the API */
        const AZImplementation *impl = vals[i].impl;
        void *inst = az_value_get_inst_raw(vals[i].impl, &vals[i].v);
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_insert(hset, impl, inst));
        TEST_ASSERT_EQUAL_UINT32(1, az_hash_set_contains(hset, impl, inst));
    }
    TEST_ASSERT_EQUAL_UINT(1000, hset->size);
    for (unsigned int i = 500; i < 1000; i += 1) {
        /* Pass the packed handle as-is: boxed values are unboxed by the API */
        const AZImplementation *impl = vals[i].impl;
        void *inst = az_value_get_inst_raw(vals[i].impl, &vals[i].v);
        TEST_ASSERT_EQUAL_UINT32(1, az_hash_set_contains(hset, impl, inst));
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_remove(hset, impl, inst));
        TEST_ASSERT_EQUAL_UINT32(0, az_hash_set_contains(hset, impl, inst));
    }
    TEST_ASSERT_EQUAL_UINT(500, hset->size);
    for (unsigned int i = 500; i < 1000; i += 1) {
        /* Pass the packed handle as-is: boxed values are unboxed by the API */
        const AZImplementation *impl = vals[i].impl;
        void *inst = az_value_get_inst_raw(vals[i].impl, &vals[i].v);
        TEST_ASSERT_EQUAL_UINT32(0, az_hash_set_contains(hset, impl, inst));
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_insert(hset, impl, inst));
        TEST_ASSERT_EQUAL_UINT32(1, az_hash_set_contains(hset, impl, inst));
    }
    TEST_ASSERT_EQUAL_UINT(1000, hset->size);
    for (unsigned int i = 0; i < 1000; i += 1) {
        /* Pass the packed handle as-is: boxed values are unboxed by the API */
        const AZImplementation *impl = vals[i].impl;
        void *inst = az_value_get_inst_raw(vals[i].impl, &vals[i].v);
        TEST_ASSERT_EQUAL_UINT32(1, az_hash_set_contains(hset, impl, inst));
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_hash_set_remove(hset, impl, inst));
        TEST_ASSERT_EQUAL_UINT32(0, az_hash_set_contains(hset, impl, inst));
    }
    TEST_ASSERT_EQUAL_UINT(0, hset->size);
}
