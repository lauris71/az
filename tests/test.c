#define __TEST_C__

#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>

#include <arikkei/arikkei-threads.h>
#include <arikkei/arikkei-utils.h>

#include <az/az.h>
#include <az/properties.h>
#include <az/base.h>
#include <az/boxed-interface.h>
#include <az/private.h>
#include <az/boxed-value.h>
#include <az/extend.h>
#include <az/function.h>
#include <az/function-native.h>
#include <az/function-value.h>
#include <az/interface.h>
#include <az/packed-value.h>
#include <az/reference-of.h>
#include <az/string.h>
#include <az/types.h>
#include <az/value.h>
#include <az/convert.h>
#include <az/classes/active-object.h>
#include <az/classes/object-list.h>
#include <az/classes/weak-object-list.h>
#include <az/weak-reference.h>
#include <az/collections/array-list.h>
#include <az/collections/array.h>
#include <az/classes/array-object.h>
#include <az/collections/hash-map.h>
#include <az/io/buffer-output-stream.h>
#include <az/collections/hash-set.h>
#include <az/classes/value-array.h>
#include <az/classes/static-array-of.h>

#include "unity/unity.h"

static void test_compile();
static void test_types_mt();
static void test_refcount_mt();
static void test_to_string();
static void test_boxed_value();
static void test_array();
static void test_object_list();
static void test_masked_field();
static void test_masked_field_widths();
static void test_circular_reference();
static void test_strings_mt();
static void test_boxed_interface_conversion();
static void test_packed_value_conversion();
static void test_iteration();
static void test_value_array();
static void test_delegation();

void test_array_list();
void test_context();
void test_hash_map(void);
void test_hash_set(void);
void test_call_native();
void test_signature();
void test_lattice();
void test_generics();
void test_collections();
void test_referenceof();
void test_hash();
void test_io(void);
void test_interface();
void test_primitives();

void setUp(void) {
    // set stuff up here
}

void tearDown(void) {
    // clean stuff up here
}

int
main(int argc, const char *argv[])
{
    UNITY_BEGIN();
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "types")) {
            RUN_TEST(test_compile);
        } else if (!strcmp(argv[i], "types-mt")) {
            RUN_TEST(test_types_mt);
        } else if (!strcmp(argv[i], "refcount-mt")) {
            RUN_TEST(test_refcount_mt);
        } else if (!strcmp(argv[i], "to-string")) {
            RUN_TEST(test_to_string);
        } else if (!strcmp(argv[i], "boxed-value")) {
            RUN_TEST(test_boxed_value);
        } else if (!strcmp(argv[i], "array-list")) {
            RUN_TEST(test_array_list);
        } else if (!strcmp(argv[i], "context")) {
            RUN_TEST(test_context);
        } else if (!strcmp(argv[i], "array")) {
            RUN_TEST(test_array);
        } else if (!strcmp(argv[i], "call-native")) {
            RUN_TEST(test_call_native);
        } else if (!strcmp(argv[i], "signature")) {
            RUN_TEST(test_signature);
        } else if (!strcmp(argv[i], "lattice")) {
            RUN_TEST(test_lattice);
        } else if (!strcmp(argv[i], "generics")) {
            RUN_TEST(test_generics);
        } else if (!strcmp(argv[i], "collections")) {
            RUN_TEST(test_collections);
        } else if (!strcmp(argv[i], "referenceof")) {
            RUN_TEST(test_referenceof);
        } else if (!strcmp(argv[i], "hash")) {
            RUN_TEST(test_hash);
        } else if (!strcmp(argv[i], "object-list")) {
            RUN_TEST(test_object_list);
        } else if (!strcmp(argv[i], "masked-field")) {
            RUN_TEST(test_masked_field);
        } else if (!strcmp(argv[i], "masked-field-widths")) {
            RUN_TEST(test_masked_field_widths);
        } else if (!strcmp(argv[i], "circular-reference")) {
            RUN_TEST(test_circular_reference);
        } else if (!strcmp(argv[i], "strings-mt")) {
            RUN_TEST(test_strings_mt);
        } else if (!strcmp(argv[i], "interface")) {
            RUN_TEST(test_interface);
        } else if (!strcmp(argv[i], "boxed-interface-conversion")) {
            RUN_TEST(test_boxed_interface_conversion);
        } else if (!strcmp(argv[i], "packed-value-conversion")) {
            RUN_TEST(test_packed_value_conversion);
        } else if (!strcmp(argv[i], "iteration")) {
            RUN_TEST(test_iteration);
        } else if (!strcmp(argv[i], "value-array")) {
            RUN_TEST(test_value_array);
        } else if (!strcmp(argv[i], "delegation")) {
            RUN_TEST(test_delegation);
        } else if (!strcmp(argv[i], "hash-map")) {
            RUN_TEST(test_hash_map);
        } else if (!strcmp(argv[i], "hash-set")) {
            RUN_TEST(test_hash_set);
        } else if (!strcmp(argv[i], "primitives")) {
            RUN_TEST(test_primitives);
        } else if (!strcmp(argv[i], "io")) {
            RUN_TEST(test_io);
        }
    }
    return UNITY_END();
}

typedef struct {
    unsigned int parent;
    unsigned int base : 1;
    unsigned int primitive : 1;
    unsigned int arithmetic : 1;
    unsigned int integral : 1;
} TypeDef;

static const TypeDef defs[] = {
    // None
    {0},
    // Any
    {0,                 1, 0, 0, 0},
    // Boolean
    {AZ_TYPE_ANY,       1, 1, 0, 0},
    // int8, uint8
    {AZ_TYPE_ANY,       1, 1, 1, 1},
    {AZ_TYPE_ANY,       1, 1, 1, 1},
    // int16, uint16
    {AZ_TYPE_ANY,       1, 1, 1, 1},
    {AZ_TYPE_ANY,       1, 1, 1, 1},
    // int32, uint32
    {AZ_TYPE_ANY,       1, 1, 1, 1},
    {AZ_TYPE_ANY,       1, 1, 1, 1},
    // int64, uint64
    {AZ_TYPE_ANY,       1, 1, 1, 1},
    {AZ_TYPE_ANY,       1, 1, 1, 1},
    // float, double
    {AZ_TYPE_ANY,       1, 1, 1, 0},
    {AZ_TYPE_ANY,       1, 1, 1, 0},
    // complex float, complex double
    {AZ_TYPE_ANY,       1, 1, 1, 0},
    {AZ_TYPE_ANY,       1, 1, 1, 0},
    // pointer
    {AZ_TYPE_ANY,       1, 1, 0, 0},
    // struct
	{AZ_TYPE_ANY,       1, 0, 0, 0},
	// block
	{AZ_TYPE_ANY,       1, 0, 0, 0},
    // implementation, class, interface
	{AZ_TYPE_BLOCK,     1, 0, 0, 0},
	{AZ_TYPE_IMPLEMENTATION,     1, 0, 0, 0},
	{AZ_TYPE_BLOCK,     1, 0, 0, 0},
    // field
    {AZ_TYPE_BLOCK,     1, 0, 0, 0},
    // signature, function
	{AZ_TYPE_BLOCK,     1, 0, 0, 0},
	{AZ_TYPE_INTERFACE, 1, 0, 0, 0},
	// reference
	{AZ_TYPE_BLOCK,     1, 0, 0, 0},
    // string
	{AZ_TYPE_REFERENCE, 1, 0, 0, 0},
    // boxed value
	{AZ_TYPE_REFERENCE, 1, 0, 0, 0},
    // boxed interface
	{AZ_TYPE_REFERENCE, 1, 0, 0, 0},
    // packed value
    {AZ_TYPE_BLOCK,     1, 0, 0, 0},
    // object
	{AZ_TYPE_REFERENCE, 1, 0, 0, 0}
};
#define NUM_DEFS (sizeof(defs) / sizeof(defs[0]))

static void
test_compile()
{
    az_init();
    for (int i = 1; i < NUM_DEFS; i++) {
        fprintf(stderr, "%3d ", i);
        const AZClass *klass = AZ_CLASS_FROM_TYPE(i);
        TEST_ASSERT(klass);
        fprintf(stderr, "%20s", klass->name);
        TEST_ASSERT(AZ_TYPE_SLOT(klass->impl.type) == i);
        const AZClass *parent = (defs[i].parent) ? AZ_CLASS_FROM_TYPE(defs[i].parent) : NULL;
        TEST_ASSERT(klass->parent == parent);
        TEST_ASSERT(AZ_TYPE_IS_BASE(i) == defs[i].base);
        TEST_ASSERT(AZ_TYPE_IS_PRIMITIVE(i) == defs[i].primitive);
        TEST_ASSERT(AZ_TYPE_IS_ARITHMETIC(i) == defs[i].arithmetic);
        TEST_ASSERT(AZ_TYPE_IS_ARITHMETIC(i) == ((klass->impl.flags & AZ_FLAG_ARITHMETIC) != 0));
        TEST_ASSERT(AZ_TYPE_IS_INTEGRAL(i) == defs[i].integral);
        TEST_ASSERT(AZ_TYPE_IS_INTEGRAL(i) == ((klass->impl.flags & AZ_FLAG_INTEGRAL) != 0));
        const AZImplementation *impl;
        AZValue64 val;
        TEST_ASSERT(!az_get_property_by_key (0, &klass->impl, NULL, (const uint8_t *) "isArithmetic", &impl, &val.value, 64));
        TEST_ASSERT(val.value.boolean_v == AZ_TYPE_IS_ARITHMETIC(i));
        fprintf(stderr, " arithmetic %d", val.value.boolean_v);
        TEST_ASSERT(!az_get_property_by_key (0, &klass->impl, NULL, (const uint8_t *) "isIntegral", &impl, &val.value, 64));
        TEST_ASSERT(val.value.boolean_v == AZ_TYPE_IS_INTEGRAL(i));
        fprintf(stderr, " integral %d", val.value.boolean_v);
        TEST_ASSERT(!az_get_property_by_key (0, &klass->impl, NULL, (const uint8_t *) "isSigned", &impl, &val.value, 64));
        TEST_ASSERT(val.value.boolean_v == AZ_TYPE_IS_SIGNED(AZ_TYPE_FROM_INDEX(i)));
        fprintf(stderr, " signed %d\n", val.value.boolean_v);
    }
}

/*
 * Race lazy type registration from multiple threads.
 *
 * Every get_type call has to return the same typecode in all threads, whether the
 * type was registered by this or another thread. The reference-of calls force the
 * subtype array to grow (realloc) while other threads are registering.
 */
#define MT_NUM_THREADS 8
#define MT_NUM_RESULTS 8

typedef struct {
    unsigned int seed;
    unsigned int results[MT_NUM_RESULTS];
} MTData;

static int
get_type_thread (void *arg)
{
    MTData *d = (MTData *) arg;
    static const unsigned int vtypes[4] = {AZ_TYPE_INT32, AZ_TYPE_UINT64, AZ_TYPE_FLOAT, AZ_TYPE_DOUBLE};
    d->results[0] = az_array_get_type();
    d->results[1] = az_hash_map_get_type();
    d->results[2] = az_active_object_get_type();
    d->results[3] = az_array_object_get_type();
    /* Register all subtypes in thread-dependent order, store indexed by element type */
    for (unsigned int k = 0; k < 4; k++) {
        unsigned int idx = (k + d->seed) % 4;
        d->results[4 + idx] = az_reference_of_get_type(vtypes[idx]);
    }
    return 0;
}

static void
test_types_mt()
{
    az_init();
    thrd_t threads[MT_NUM_THREADS];
    MTData data[MT_NUM_THREADS];
    for (int i = 0; i < MT_NUM_THREADS; i++) {
        data[i].seed = (unsigned int) i;
        TEST_ASSERT(thrd_create(&threads[i], get_type_thread, &data[i]) == thrd_success);
    }
    for (int i = 0; i < MT_NUM_THREADS; i++) {
        TEST_ASSERT(thrd_join(threads[i], NULL) == thrd_success);
    }
    /* All threads have to agree on every typecode */
    for (int r = 0; r < MT_NUM_RESULTS; r++) {
        TEST_ASSERT(data[0].results[r] != 0);
        for (int i = 1; i < MT_NUM_THREADS; i++) {
            TEST_ASSERT_EQUAL_UINT(data[0].results[r], data[i].results[r]);
        }
    }
}

/*
 * R3: reference locking hardening tests (docs/mt-reference-locking.md)
 *
 * - churn: ref/unref storms on shared objects; the count must not corrupt
 * - deterministic promotion races, via freeze points in the drop virtual and
 *   in a dispose listener:
 *   - promote BEFORE the DEAD claim (frozen in drop): promotion wins, the
 *     revived unref releases its reference and the object survives
 *   - promote AFTER the DEAD claim (frozen in dispose): promotion fails
 *   - drop-claim revival: a cache claiming ownership in drop keeps the object
 * - revival-leak storm (regression for the fetch_sub==1 fix): a drop claims,
 *   a second thread releases the claim ref immediately; every object must end
 *   either alive (refcount >= 1) or disposed exactly once - never refcount 0
 *   and undisposed
 * - promotion storm: promoters hammer a weak ref while the anchor is dropped;
 *   all post-death acquires must fail, the object is disposed exactly once
 *
 * ST builds have no races by construction, so the whole test is MT-only.
 */
#ifdef AZ_MT_REFERENCES

#define RT_CHURN_THREADS 8
#define RT_CHURN_ITERS 20000
#define RT_STORM_PROMOTERS 4
#define RT_STORM_ITERS 100000
#define RT_LEAK_OBJECTS 1000

static unsigned int test_active_object_get_type (void);

static unsigned int rt_type = 0;

/* Freeze gate: lets a test stop a drop/dispose callback mid-death and release it */
typedef struct {
    mtx_t mtx;
    cnd_t cnd;
    unsigned int armed;          /* drop freezes when set */
    unsigned int claim;          /* drop claims (re-acquires) when set */
    unsigned int dispose_freeze; /* dispose listener freezes when set */
    unsigned int entered;
    unsigned int release;
    unsigned int drop_calls;
    unsigned int dispose_calls;
} RTGate;

static RTGate rt_gate;

static void
rt_gate_reset (RTGate *g)
{
    g->armed = 0;
    g->claim = 0;
    g->dispose_freeze = 0;
    g->entered = 0;
    g->release = 0;
    g->drop_calls = 0;
    g->dispose_calls = 0;
}

static void
rt_gate_init_once (RTGate *g)
{
    static unsigned int initialized = 0;
    if (!initialized) {
        mtx_init (&g->mtx, mtx_plain);
        cnd_init (&g->cnd);
        initialized = 1;
    }
}

/* Inside the virtual: mark entered, wait for release */
static void
rt_gate_freeze (RTGate *g)
{
    mtx_lock (&g->mtx);
    g->entered = 1;
    cnd_broadcast (&g->cnd);
    while (!g->release) cnd_wait (&g->cnd, &g->mtx);
    mtx_unlock (&g->mtx);
}

static void
rt_gate_wait_entered (RTGate *g)
{
    mtx_lock (&g->mtx);
    while (!g->entered) cnd_wait (&g->cnd, &g->mtx);
    mtx_unlock (&g->mtx);
}

static void
rt_gate_release (RTGate *g)
{
    mtx_lock (&g->mtx);
    g->release = 1;
    cnd_broadcast (&g->cnd);
    mtx_unlock (&g->mtx);
}

static unsigned int
rt_drop (AZReferenceClass *klass, AZReference *ref)
{
    if (rt_gate.claim) {
        /* Simulate a resource cache claiming ownership */
        az_reference_ref (ref);
        mtx_lock (&rt_gate.mtx);
        rt_gate.drop_calls += 1;
        mtx_unlock (&rt_gate.mtx);
        return 0;
    }
    if (rt_gate.armed) rt_gate_freeze (&rt_gate);
    mtx_lock (&rt_gate.mtx);
    rt_gate.drop_calls += 1;
    mtx_unlock (&rt_gate.mtx);
    return 1;
}

/* Counts disposals, optionally freezing mid-dispose (post-DEAD-claim) */
static void
rt_listener_dispose (AZActiveObject *object, void *data)
{
    RTGate *g = (RTGate *) data;
    mtx_lock (&g->mtx);
    g->dispose_calls += 1;
    mtx_unlock (&g->mtx);
    if (g->dispose_freeze) rt_gate_freeze (g);
}

static AZObjectEventVector rt_event_vec = { rt_listener_dispose };

static void
rt_class_init (AZClass *klass)
{
    ((AZReferenceClass *) klass)->drop = rt_drop;
}

static unsigned int
rt_get_type (void)
{
    if (!rt_type) {
        az_register_type (&rt_type, (const unsigned char *) "RTObject", test_active_object_get_type (), sizeof (AZActiveObjectClass), sizeof (AZActiveObject), 0, 0, 0, rt_class_init, NULL, NULL);
    }
    return rt_type;
}

/* Churn: ref/unref storms on shared objects; the count must not corrupt */

static int
rt_churn_thread (void *arg)
{
    AZObject *obj = (AZObject *) arg;
    for (unsigned int i = 0; i < RT_CHURN_ITERS; i++) {
        az_object_ref (obj);
        az_object_unref (obj);
    }
    return 0;
}

static int
rt_churn_string_thread (void *arg)
{
    AZString *str = (AZString *) arg;
    for (unsigned int i = 0; i < RT_CHURN_ITERS; i++) {
        az_string_ref (str);
        az_string_unref (str);
    }
    return 0;
}

/* Unref thread for the deterministic scenarios */
static int
rt_unref_thread (void *arg)
{
    az_object_unref ((AZObject *) arg);
    return 0;
}

/* Promotion storm */
typedef struct {
    AZWeakReference *weak;
    _Atomic unsigned int *first_success;
    unsigned int *got;
    unsigned int *nulls;
} RTStormThreadCtx;

static int
rt_promote_thread (void *arg)
{
    RTStormThreadCtx *ctx = (RTStormThreadCtx *) arg;
    unsigned int reported = 0;
    for (unsigned int i = 0; i < RT_STORM_ITERS && !*ctx->nulls; i++) {
        AZActiveObject *a = az_weak_reference_acquire (ctx->weak);
        if (a) {
            *ctx->got += 1;
            if (!reported) {
                reported = 1;
                atomic_fetch_add_explicit (ctx->first_success, 1, memory_order_relaxed);
            }
            az_object_unref ((AZObject *) a);
        } else {
            *ctx->nulls += 1;
        }
    }
    return 0;
}

/* Revival-leak storm: releases the claim reference as soon as it is visible */
static int
rt_leak_spinner (void *arg)
{
    AZObject *obj = (AZObject *) arg;
    unsigned int spins = 0;
    while (atomic_load_explicit (&obj->reference.refcount, memory_order_relaxed) != 2 && spins < 100000) spins += 1;
    az_object_unref (obj);
    return 0;
}

typedef struct {
    int disposed;
} RTLeakStatus;

static void
rt_leak_listener_dispose (AZActiveObject *object, void *data)
{
    ((RTLeakStatus *) data)->disposed = 1;
}

static AZObjectEventVector rt_leak_event_vec = { rt_leak_listener_dispose };

static AZActiveObject *rt_leak_objects[RT_LEAK_OBJECTS];
static RTLeakStatus rt_leak_status[RT_LEAK_OBJECTS];

static void
test_refcount_mt()
{
    az_init();
    rt_gate_init_once (&rt_gate);
    unsigned int type = rt_get_type ();
    thrd_t threads[RT_CHURN_THREADS];

    /* Churn: no count corruption under contention */
    {
        AZActiveObject *obj = (AZActiveObject *) az_object_new (type);
        for (unsigned int i = 0; i < RT_CHURN_THREADS; i++) {
            TEST_ASSERT (thrd_create (&threads[i], rt_churn_thread, obj) == thrd_success);
        }
        for (unsigned int i = 0; i < RT_CHURN_THREADS; i++) {
            TEST_ASSERT (thrd_join (threads[i], NULL) == thrd_success);
        }
        TEST_ASSERT_EQUAL_UINT (1, obj->object.reference.refcount);
        az_object_unref ((AZObject *) obj);
    }
    {
        AZString *str = az_string_new ((const unsigned char *) "churn");
        for (unsigned int i = 0; i < RT_CHURN_THREADS; i++) {
            TEST_ASSERT (thrd_create (&threads[i], rt_churn_string_thread, str) == thrd_success);
        }
        for (unsigned int i = 0; i < RT_CHURN_THREADS; i++) {
            TEST_ASSERT (thrd_join (threads[i], NULL) == thrd_success);
        }
        TEST_ASSERT_EQUAL_UINT (1, str->reference.refcount);
        az_string_unref (str);
    }

    /* Promotion BEFORE the DEAD claim wins; the revived unref releases its ref */
    {
        rt_gate_reset (&rt_gate);
        rt_gate.armed = 1;
        AZActiveObject *obj = (AZActiveObject *) az_object_new (type);
        az_active_object_add_listener (obj, &rt_event_vec, sizeof (AZObjectEventVector), &rt_gate);
        AZWeakReference weak = { NULL };
        az_weak_reference_set (&weak, obj);
        thrd_t t;
        TEST_ASSERT (thrd_create (&t, rt_unref_thread, obj) == thrd_success);
        rt_gate_wait_entered (&rt_gate);
        /* The final unref is frozen inside drop, before the DEAD claim */
        AZActiveObject *a = az_weak_reference_acquire (&weak);
        TEST_ASSERT (a == obj);
        TEST_ASSERT_EQUAL_UINT (2, obj->object.reference.refcount);
        rt_gate_release (&rt_gate);
        TEST_ASSERT (thrd_join (t, NULL) == thrd_success);
        /* Revival path: the unref released its reference, object survives on ours */
        TEST_ASSERT_EQUAL_UINT (1, obj->object.reference.refcount);
        TEST_ASSERT_EQUAL_UINT (0, rt_gate.dispose_calls);
        /* Final unref dies (drop is disarmed) */
        rt_gate.armed = 0;
        az_object_unref ((AZObject *) obj);
        TEST_ASSERT_EQUAL_UINT (1, rt_gate.dispose_calls);
        TEST_ASSERT (weak.ptr == NULL);
    }

    /* Promotion AFTER the DEAD claim fails */
    {
        rt_gate_reset (&rt_gate);
        rt_gate.dispose_freeze = 1;
        AZActiveObject *obj = (AZActiveObject *) az_object_new (type);
        az_active_object_add_listener (obj, &rt_event_vec, sizeof (AZObjectEventVector), &rt_gate);
        AZWeakReference weak = { NULL };
        az_weak_reference_set (&weak, obj);
        thrd_t t;
        TEST_ASSERT (thrd_create (&t, rt_unref_thread, obj) == thrd_success);
        rt_gate_wait_entered (&rt_gate);
        /* The object is DEAD, frozen mid-dispose */
        TEST_ASSERT (az_weak_reference_acquire (&weak) == NULL);
        rt_gate_release (&rt_gate);
        TEST_ASSERT (thrd_join (t, NULL) == thrd_success);
        TEST_ASSERT_EQUAL_UINT (1, rt_gate.dispose_calls);
        TEST_ASSERT (weak.ptr == NULL);
    }

    /* Clear racing with object death: clear promotes (fails on DEAD), so it
     * never touches the dying object's callback block */
    {
        rt_gate_reset (&rt_gate);
        rt_gate.dispose_freeze = 1;
        AZActiveObject *obj = (AZActiveObject *) az_object_new (type);
        /* Freeze listener registered BEFORE the weak reference's own listener,
         * so the weak pointer is still set when the clear happens mid-dispose */
        az_active_object_add_listener (obj, &rt_event_vec, sizeof (AZObjectEventVector), &rt_gate);
        AZWeakReference weak = { NULL };
        az_weak_reference_set (&weak, obj);
        thrd_t t;
        TEST_ASSERT (thrd_create (&t, rt_unref_thread, obj) == thrd_success);
        rt_gate_wait_entered (&rt_gate);
        /* The object is DEAD, frozen mid-dispose; clear must not touch it */
        az_weak_reference_clear (&weak);
        TEST_ASSERT (weak.ptr == NULL);
        rt_gate_release (&rt_gate);
        TEST_ASSERT (thrd_join (t, NULL) == thrd_success);
        TEST_ASSERT_EQUAL_UINT (1, rt_gate.dispose_calls);
    }

    /* drop-claim revival: a cache claiming ownership keeps the object alive */
    {
        rt_gate_reset (&rt_gate);
        rt_gate.claim = 1;
        AZActiveObject *obj = (AZActiveObject *) az_object_new (type);
        az_active_object_add_listener (obj, &rt_event_vec, sizeof (AZObjectEventVector), &rt_gate);
        az_object_unref ((AZObject *) obj);
        /* The cache's reference survives (count back to 1), no disposal */
        TEST_ASSERT_EQUAL_UINT (1, obj->object.reference.refcount);
        TEST_ASSERT_EQUAL_UINT (0, rt_gate.dispose_calls);
        /* Releasing the cache reference dies (claim disarmed) */
        rt_gate.claim = 0;
        az_object_unref ((AZObject *) obj);
        TEST_ASSERT_EQUAL_UINT (1, rt_gate.dispose_calls);
    }

    /* Revival-leak storm: claim + immediate claim-release vs the claim CAS.
     * Invariant: every object ends alive (refcount >= 1) or disposed exactly
     * once - never refcount 0 and undisposed (the fetch_sub==1 regression) */
    {
        for (unsigned int i = 0; i < RT_LEAK_OBJECTS; i++) {
            rt_leak_status[i].disposed = 0;
            rt_gate.claim = 1;
            AZActiveObject *obj = (AZActiveObject *) az_object_new (type);
            rt_leak_objects[i] = obj;
            az_active_object_add_listener (obj, &rt_leak_event_vec, sizeof (AZObjectEventVector), &rt_leak_status[i]);
            thrd_t t;
            TEST_ASSERT (thrd_create (&t, rt_leak_spinner, obj) == thrd_success);
            az_object_unref ((AZObject *) obj);
            TEST_ASSERT (thrd_join (t, NULL) == thrd_success);
        }
        rt_gate.claim = 0;
        for (unsigned int i = 0; i < RT_LEAK_OBJECTS; i++) {
            /* Undisposed means leaked: refcount must be >= 1 (short-circuit
             * avoids touching freed memory) */
            TEST_ASSERT (rt_leak_status[i].disposed || (rt_leak_objects[i]->object.reference.refcount >= 1));
            if (!rt_leak_status[i].disposed) {
                az_object_unref ((AZObject *) rt_leak_objects[i]);
                TEST_ASSERT (rt_leak_status[i].disposed);
            }
        }
    }

    /* Promotion storm: all pre-death acquires succeed, all post-death fail */
    {
        rt_gate_reset (&rt_gate);
        AZActiveObject *anchor = (AZActiveObject *) az_object_new (type);
        az_active_object_add_listener (anchor, &rt_event_vec, sizeof (AZObjectEventVector), &rt_gate);
        AZWeakReference weak = { NULL };
        az_weak_reference_set (&weak, anchor);
        _Atomic unsigned int first_success = 0;
        unsigned int got[RT_STORM_PROMOTERS] = {0};
        unsigned int nulls[RT_STORM_PROMOTERS] = {0};
        RTStormThreadCtx ctx[RT_STORM_PROMOTERS];
        thrd_t t[RT_STORM_PROMOTERS];
        for (unsigned int i = 0; i < RT_STORM_PROMOTERS; i++) {
            ctx[i].weak = &weak;
            ctx[i].first_success = &first_success;
            ctx[i].got = &got[i];
            ctx[i].nulls = &nulls[i];
            TEST_ASSERT (thrd_create (&t[i], rt_promote_thread, &ctx[i]) == thrd_success);
        }
        /* Anchor dies only after every promoter had a successful acquire */
        while (atomic_load_explicit (&first_success, memory_order_relaxed) < RT_STORM_PROMOTERS) thrd_yield ();
        az_object_unref ((AZObject *) anchor);
        for (unsigned int i = 0; i < RT_STORM_PROMOTERS; i++) {
            TEST_ASSERT (thrd_join (t[i], NULL) == thrd_success);
            TEST_ASSERT (got[i] >= 1);
            TEST_ASSERT (nulls[i] >= 1);
        }
        TEST_ASSERT_EQUAL_UINT (1, rt_gate.dispose_calls);
        TEST_ASSERT (weak.ptr == NULL);
    }
}
#else
static void
test_refcount_mt()
{
    /* No races in single-threaded builds by construction */
}
#endif

/*
 * Verify the to_string contract:
 * - NULL destination is accepted (nothing written, required length returned)
 * - at most dlen bytes are written
 * - the required string length (excluding the terminating 0) is returned
 * - the string is terminated with 0 only if there is extra room
 */
static void
check_to_string(const AZImplementation *impl, void *inst, const char *expected)
{
    unsigned int expected_len = (unsigned int) strlen(expected);
    uint8_t buf[256];
    /* NULL destination - returns the required length, writes nothing (any dlen) */
    TEST_ASSERT_EQUAL_UINT(expected_len, az_instance_to_string(impl, inst, NULL, 0));
    TEST_ASSERT_EQUAL_UINT(expected_len, az_instance_to_string(impl, inst, NULL, 128));
    /* Big buffer - full string, terminated, nothing past the terminator */
    memset(buf, 0xAA, sizeof(buf));
    TEST_ASSERT_EQUAL_UINT(expected_len, az_instance_to_string(impl, inst, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING(expected, (const char *) buf);
    TEST_ASSERT_EQUAL_UINT8(0xAA, buf[expected_len + 1]);
    /* Exact length - full string, no terminator, nothing past the buffer end */
    memset(buf, 0xAA, sizeof(buf));
    TEST_ASSERT_EQUAL_UINT(expected_len, az_instance_to_string(impl, inst, buf, expected_len));
    TEST_ASSERT_EQUAL_MEMORY(expected, buf, expected_len);
    TEST_ASSERT_EQUAL_UINT8(0xAA, buf[expected_len]);
    /* Exactly room for the terminator */
    memset(buf, 0xAA, sizeof(buf));
    TEST_ASSERT_EQUAL_UINT(expected_len, az_instance_to_string(impl, inst, buf, expected_len + 1));
    TEST_ASSERT_EQUAL_STRING(expected, (const char *) buf);
    TEST_ASSERT_EQUAL_UINT8(0xAA, buf[expected_len + 1]);
    /* Truncated - required length returned, only dlen bytes written, no terminator */
    if (expected_len > 0) {
        memset(buf, 0xAA, sizeof(buf));
        TEST_ASSERT_EQUAL_UINT(expected_len, az_instance_to_string(impl, inst, buf, expected_len - 1));
        TEST_ASSERT_EQUAL_MEMORY(expected, buf, expected_len - 1);
        TEST_ASSERT_EQUAL_UINT8(0xAA, buf[expected_len - 1]);
    }
    /* Newly allocated string (fits the local buffer) */
    uint8_t *allocated = az_instance_to_string_new(impl, inst);
    TEST_ASSERT_EQUAL_STRING(expected, (const char *) allocated);
    free(allocated);
}

static void
test_to_string()
{
    az_init();
    unsigned int b = 1;
    check_to_string(AZ_IMPL_FROM_TYPE(AZ_TYPE_BOOLEAN), &b, "true");
    b = 0;
    check_to_string(AZ_IMPL_FROM_TYPE(AZ_TYPE_BOOLEAN), &b, "false");
    int8_t i8 = -128;
    check_to_string(AZ_IMPL_FROM_TYPE(AZ_TYPE_INT8), &i8, "-128");
    uint8_t u8 = 255;
    check_to_string(AZ_IMPL_FROM_TYPE(AZ_TYPE_UINT8), &u8, "255");
    int32_t i32 = -123456;
    check_to_string(AZ_IMPL_FROM_TYPE(AZ_TYPE_INT32), &i32, "-123456");
    uint32_t u32 = 123456;
    check_to_string(AZ_IMPL_FROM_TYPE(AZ_TYPE_UINT32), &u32, "123456");
    int64_t i64 = INT64_MIN;
    check_to_string(AZ_IMPL_FROM_TYPE(AZ_TYPE_INT64), &i64, "-9223372036854775808");
    uint64_t u64 = UINT64_MAX;
    check_to_string(AZ_IMPL_FROM_TYPE(AZ_TYPE_UINT64), &u64, "18446744073709551615");
    float f = 1.5f;
    check_to_string(AZ_IMPL_FROM_TYPE(AZ_TYPE_FLOAT), &f, "1.5000");
    double dbl = 1.5;
    check_to_string(AZ_IMPL_FROM_TYPE(AZ_TYPE_DOUBLE), &dbl, "1.5000000");
    AZComplexFloat cf = {1.5f, -2.5f};
    check_to_string(AZ_IMPL_FROM_TYPE(AZ_TYPE_COMPLEX_FLOAT), &cf, "1.5000-2.5000i");
    AZComplexDouble cd = {1.2, 3.4};
    check_to_string(AZ_IMPL_FROM_TYPE(AZ_TYPE_COMPLEX_DOUBLE), &cd, "1.2000000+3.4000000i");
    AZString *str = az_string_new((const unsigned char *) "Hello, world!");
    check_to_string(AZ_IMPL_FROM_TYPE(AZ_TYPE_STRING), str, "Hello, world!");
    az_string_unref(str);
    /* Newly allocated string (does not fit the local buffer, rendered twice) */
    uint8_t long_buf[300];
    memset(long_buf, 'x', sizeof(long_buf) - 1);
    long_buf[sizeof(long_buf) - 1] = 0;
    AZString *long_str = az_string_new(long_buf);
    uint8_t *long_result = az_instance_to_string_new(AZ_IMPL_FROM_TYPE(AZ_TYPE_STRING), long_str);
    TEST_ASSERT_EQUAL_STRING((const char *) long_buf, (const char *) long_result);
    free(long_result);
    az_string_unref(long_str);
    /* NULL string instance is an empty string */
    AZClass *str_klass = AZ_CLASS_FROM_TYPE(AZ_TYPE_STRING);
    uint8_t buf[16];
    memset(buf, 0xAA, sizeof(buf));
    TEST_ASSERT_EQUAL_UINT(0, str_klass->to_string(&str_klass->impl, NULL, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_UINT8(0, buf[0]);
    /* Fallback methods */
    check_to_string(AZ_IMPL_FROM_TYPE(AZ_TYPE_CLASS), (void *) &AZUint32Klass, "uint32 class");
    uint8_t any_buf[16];
    memset(any_buf, 0xAA, sizeof(any_buf));
    TEST_ASSERT_EQUAL_UINT(3, az_any_to_string(&AZAnyKlass.impl, NULL, NULL, 0));
    TEST_ASSERT_EQUAL_UINT(3, az_any_to_string(&AZAnyKlass.impl, NULL, any_buf, sizeof(any_buf)));
    TEST_ASSERT_EQUAL_STRING("Any", (const char *) any_buf);
    memset(any_buf, 0xAA, sizeof(any_buf));
    TEST_ASSERT_EQUAL_UINT(4, AZPointerKlass.to_string(&AZPointerKlass.impl, NULL, any_buf, sizeof(any_buf)));
    TEST_ASSERT_EQUAL_STRING("null", (const char *) any_buf);
    /* Multi-part builders must not write for NULL destination even with non-zero dlen */
    unsigned int any_len = az_any_to_string(&AZUint32Klass.impl, &u32, any_buf, sizeof(any_buf));
    TEST_ASSERT_EQUAL_UINT(any_len, az_any_to_string(&AZUint32Klass.impl, &u32, NULL, 128));
    unsigned int impl_len = AZImplKlass.to_string(&AZImplKlass.impl, &AZUint32Klass.impl, any_buf, sizeof(any_buf));
    TEST_ASSERT_EQUAL_UINT(impl_len, AZImplKlass.to_string(&AZImplKlass.impl, &AZUint32Klass.impl, NULL, 128));
    AZPackedValue pv = {0};
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_packed_value_set_from_type(&pv, AZ_TYPE_UINT32, &u32));
    AZClass *pv_klass = AZ_CLASS_FROM_TYPE(AZ_TYPE_PACKED_VALUE);
    unsigned int pv_len = pv_klass->to_string(&pv_klass->impl, &pv, any_buf, sizeof(any_buf));
    TEST_ASSERT_EQUAL_UINT(pv_len, pv_klass->to_string(&pv_klass->impl, &pv, NULL, 128));
    unsigned int refof_type = az_reference_of_get_type(AZ_TYPE_UINT32);
    AZReferenceOf *ref = az_reference_of_new(AZ_TYPE_UINT32);
    AZClass *refof_klass = AZ_CLASS_FROM_TYPE(refof_type);
    unsigned int ref_len = refof_klass->to_string(&refof_klass->impl, ref, any_buf, sizeof(any_buf));
    TEST_ASSERT_EQUAL_UINT(ref_len, refof_klass->to_string(&refof_klass->impl, ref, NULL, 128));
    az_instance_delete(refof_type, ref);
}

static void
test_boxed_value()
{
    az_init();
    /* Boxed values only hold values bigger than 16 bytes - register a big struct */
    typedef struct { double v[4]; } BigVal;
    static unsigned int big_type = 0;
    if (!big_type) {
        az_register_type(&big_type, (const unsigned char *) "BigVal", AZ_TYPE_STRUCT, sizeof(AZClass), sizeof(BigVal), AZ_FLAG_FINAL, 0, 0, NULL, NULL, NULL);
    }
    AZClass *big_klass = AZ_CLASS_FROM_TYPE(big_type);
    /* Small value (fits everywhere) is never boxed */
    AZValue val0, val1;
    val0.cdouble_v = (AZComplexDouble) {1.0, -1.0};
    const AZImplementation *impl;
	az_value_copy (&AZComplexDoubleKlass.impl, &impl, &val1, 16, &val0);
    TEST_ASSERT(impl == &AZComplexDoubleKlass.impl);
    TEST_ASSERT(val1.cdouble_v.r == 1.0 && val1.cdouble_v.i == -1.0);
    /* Big value is boxed into a small destination and unboxed back */
    AZValue64 big_src;
    az_value_init_raw(&big_klass->impl, &big_src.value);
    ((BigVal *) &big_src)->v[0] = 3.0;
    ((BigVal *) &big_src)->v[3] = -7.0;
    AZValue big_dst;
    az_value_copy (&big_klass->impl, &impl, &big_dst, 16, &big_src.value);
    TEST_ASSERT(impl == AZ_BOXED_VALUE_IMPL);
    TEST_ASSERT(big_dst.block != NULL);
    /* Copy back out of the box into a full-size value */
    AZValue64 big_back;
    az_value_copy (AZ_BOXED_VALUE_IMPL, &impl, &big_back.value, 64, &big_dst);
    TEST_ASSERT(impl == &big_klass->impl);
    TEST_ASSERT(((BigVal *) &big_back)->v[0] == 3.0 && ((BigVal *) &big_back)->v[3] == -7.0);
    az_boxed_value_unref((AZBoxedValue *) big_dst.block);
}

static void
test_array()
{
    uint32_t b32[1000];
    az_init();
    for (unsigned int i = 0; i < 1000; i++) b32[i] = i;
    AZArrayObject *aof = az_array_object_new_static(AZ_TYPE_UINT32, 1000, b32);
    void *inst;
    const AZListImplementation *impl = az_array_object_get_list(aof, &inst);
    for (unsigned int i = 0; i < 1000; i++) {
        AZValue val;
        const AZImplementation *el_impl = az_list_get_element(impl, inst, i, &val, 16);
        TEST_ASSERT(el_impl == &AZUint32Klass.impl);
        TEST_ASSERT(val.int32_v == b32[i]);
    }
    /* AZArray interface to_string prints [element,element...] */
    uint32_t av[3] = {1, 22, 333};
    AZArray arr = {0};
    arr.size = 3;
    arr.values = av;
    check_to_string((const AZImplementation *) impl, &arr, "[1,22,333]");
    /* Empty array */
    AZArray empty = {0};
    check_to_string((const AZImplementation *) impl, &empty, "[]");
}

/*
 * AZObjectList and AZWeakObjectList
 */

static unsigned int test_active_object_type = 0;

static unsigned int
test_active_object_get_type (void)
{
    if (!test_active_object_type) {
        az_register_type (&test_active_object_type, (const unsigned char *) "TestActiveObject", AZ_TYPE_ACTIVE_OBJECT, sizeof (AZActiveObjectClass), sizeof (AZActiveObject), 0, 0, 0, NULL, NULL, NULL);
    }
    return test_active_object_type;
}

static void
test_object_list()
{
    az_init();
    unsigned int ao_type = test_active_object_get_type();

    /* Strong list */
    {
        AZObjectList *list = az_object_list_new (ao_type);
        AZActiveObject *o1 = (AZActiveObject *) az_object_new (ao_type);
        AZActiveObject *o2 = (AZActiveObject *) az_object_new (ao_type);
        AZActiveObject *o3 = (AZActiveObject *) az_object_new (ao_type);
        az_object_list_append_object (list, (AZObject *) o1);
        az_object_list_append_object (list, (AZObject *) o2);
        TEST_ASSERT_EQUAL_UINT (2, list->size);
        /* The list holds strong references */
        TEST_ASSERT_EQUAL_UINT (2, o1->object.reference.refcount);
        az_object_list_insert_object (list, (AZObject *) o3, 1);
        TEST_ASSERT_EQUAL_UINT (3, list->size);
        TEST_ASSERT (list->objects[1] == (AZObject *) o3);
        TEST_ASSERT (az_object_list_contains (list, (AZObject *) o2));
        az_object_list_remove_object (list, (AZObject *) o3);
        TEST_ASSERT_EQUAL_UINT (2, list->size);
        TEST_ASSERT_EQUAL_UINT (1, o3->object.reference.refcount);
        az_object_list_remove_object_by_index (list, 0);
        TEST_ASSERT_EQUAL_UINT (1, list->size);
        TEST_ASSERT (list->objects[0] == (AZObject *) o2);
        az_object_list_clear (list);
        TEST_ASSERT_EQUAL_UINT (0, list->size);
        TEST_ASSERT_EQUAL_UINT (1, o2->object.reference.refcount);
        az_object_list_delete (list);
        az_object_unref ((AZObject *) o1);
        az_object_unref ((AZObject *) o2);
        az_object_unref ((AZObject *) o3);
    }
    /* Weak list */
    {
        AZWeakObjectList *list = az_weak_object_list_new (AZ_TYPE_ACTIVE_OBJECT);
        AZActiveObject *o1 = (AZActiveObject *) az_object_new (ao_type);
        AZActiveObject *o2 = (AZActiveObject *) az_object_new (ao_type);
        az_weak_object_list_append_object (list, o1);
        az_weak_object_list_append_object (list, o2);
        TEST_ASSERT_EQUAL_UINT (2, list->size);
        /* The list does not hold strong references */
        TEST_ASSERT_EQUAL_UINT (1, o1->object.reference.refcount);
        TEST_ASSERT (az_weak_object_list_contains (list, o1));
        /* Explicit removal */
        az_weak_object_list_remove_object (list, o1);
        TEST_ASSERT_EQUAL_UINT (1, list->size);
        /* Shutdown removes the object from the list automatically (and frees it) */
        az_object_shutdown ((AZObject *) o2);
        TEST_ASSERT_EQUAL_UINT (0, list->size);
        az_weak_object_list_delete (list);
        az_object_unref ((AZObject *) o1);
    }
    /* Weak reference acquire (promotion) */
    {
        AZWeakReference weak = { NULL };
        AZActiveObject *o = (AZActiveObject *) az_object_new (ao_type);
        az_weak_reference_set (&weak, o);
        TEST_ASSERT (weak.ptr == o);
        /* The weak reference does not hold a strong reference */
        TEST_ASSERT_EQUAL_UINT (1, o->object.reference.refcount);
        /* Acquire promotes to a strong reference */
        AZActiveObject *a = az_weak_reference_acquire (&weak);
        TEST_ASSERT (a == o);
        TEST_ASSERT_EQUAL_UINT (2, o->object.reference.refcount);
        az_object_unref ((AZObject *) a);
        TEST_ASSERT_EQUAL_UINT (1, o->object.reference.refcount);
        /* After shutdown the weak reference is cleared and acquire fails */
        az_object_shutdown ((AZObject *) o);
        TEST_ASSERT (weak.ptr == NULL);
        TEST_ASSERT (az_weak_reference_acquire (&weak) == NULL);
    }
}

/*
 * Masked (bit-field) property read/write
 */

typedef struct {
    uint32_t flags;
} MaskedInst;

#define MASKED_NUM_PROPS 4
#define MASKED_PROP_BOOL 0
#define MASKED_PROP_BOOL_INV 1
#define MASKED_PROP_UINT3 2
#define MASKED_PROP_UINT8 3

static unsigned int masked_type = 0;

static void
masked_class_init (AZClass *klass)
{
    /* Boolean at bit 0 (stored in a uint32_t) */
    az_class_define_property_value (klass, MASKED_PROP_BOOL, (const uint8_t *) "flag", AZ_TYPE_BOOLEAN, 0,
        AZ_FIELD_INSTANCE, AZ_FIELD_WRITE_VALUE, ARIKKEI_OFFSET (MaskedInst, flags));
    klass->props_self[MASKED_PROP_BOOL].value_type_idx = AZ_TYPE_IDX_UINT32;
    klass->props_self[MASKED_PROP_BOOL].shift = 0;
    klass->props_self[MASKED_PROP_BOOL].mask_width = 1;
    klass->props_self[MASKED_PROP_BOOL].bits = 0;
    /* Inverted boolean at bit 1 (stored value is XORed with 1 on read) */
    az_class_define_property_value (klass, MASKED_PROP_BOOL_INV, (const uint8_t *) "flagInv", AZ_TYPE_BOOLEAN, 0,
        AZ_FIELD_INSTANCE, AZ_FIELD_WRITE_VALUE, ARIKKEI_OFFSET (MaskedInst, flags));
    klass->props_self[MASKED_PROP_BOOL_INV].value_type_idx = AZ_TYPE_IDX_UINT32;
    klass->props_self[MASKED_PROP_BOOL_INV].shift = 1;
    klass->props_self[MASKED_PROP_BOOL_INV].mask_width = 1;
    klass->props_self[MASKED_PROP_BOOL_INV].bits = 1;
    /* 3-bit unsigned integer at bits 2-4 (stored in a uint32_t) */
    az_class_define_property_value (klass, MASKED_PROP_UINT3, (const uint8_t *) "nibble", AZ_TYPE_UINT32, 0,
        AZ_FIELD_INSTANCE, AZ_FIELD_WRITE_VALUE, ARIKKEI_OFFSET (MaskedInst, flags));
    klass->props_self[MASKED_PROP_UINT3].value_type_idx = AZ_TYPE_IDX_UINT32;
    klass->props_self[MASKED_PROP_UINT3].shift = 2;
    klass->props_self[MASKED_PROP_UINT3].mask_width = 3;
    klass->props_self[MASKED_PROP_UINT3].bits = 0;
    /* 8-bit unsigned integer at bits 8-15 (stored in a uint32_t) */
    az_class_define_property_value (klass, MASKED_PROP_UINT8, (const uint8_t *) "byte", AZ_TYPE_UINT32, 0,
        AZ_FIELD_INSTANCE, AZ_FIELD_WRITE_VALUE, ARIKKEI_OFFSET (MaskedInst, flags));
    klass->props_self[MASKED_PROP_UINT8].value_type_idx = AZ_TYPE_IDX_UINT32;
    klass->props_self[MASKED_PROP_UINT8].shift = 8;
    klass->props_self[MASKED_PROP_UINT8].mask_width = 8;
    klass->props_self[MASKED_PROP_UINT8].bits = 0;
}

static unsigned int
masked_get_type (void)
{
    if (!masked_type) {
        az_register_type (&masked_type, (const unsigned char *) "MaskedTest", AZ_TYPE_STRUCT, sizeof (AZClass), sizeof (MaskedInst),
            AZ_FLAG_FINAL, 0, MASKED_NUM_PROPS, masked_class_init, NULL, NULL);
    }
    return masked_type;
}

static void
test_masked_field()
{
    az_init();
    unsigned int type = masked_get_type();
    AZClass *klass = AZ_CLASS_FROM_TYPE (type);
    MaskedInst inst;
    inst.flags = 0;

    const AZImplementation *prop_impl;
    AZValue64 prop_val;
    AZValue set_val;

    /* Read default (all zero) values */
    TEST_ASSERT (!az_get_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "flag", &prop_impl, &prop_val.value, 64));
    TEST_ASSERT (prop_impl == AZ_IMPL_FROM_TYPE (AZ_TYPE_BOOLEAN));
    TEST_ASSERT_EQUAL_UINT (0, prop_val.value.boolean_v);
    TEST_ASSERT (!az_get_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "flagInv", &prop_impl, &prop_val.value, 64));
    TEST_ASSERT_EQUAL_UINT (1, prop_val.value.boolean_v);
    TEST_ASSERT (!az_get_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "nibble", &prop_impl, &prop_val.value, 64));
    TEST_ASSERT (prop_impl == AZ_IMPL_FROM_TYPE (AZ_TYPE_UINT32));
    TEST_ASSERT_EQUAL_UINT (0, prop_val.value.uint32_v);
    TEST_ASSERT (!az_get_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "byte", &prop_impl, &prop_val.value, 64));
    TEST_ASSERT_EQUAL_UINT (0, prop_val.value.uint32_v);

    /* Write boolean true */
    set_val.boolean_v = 1;
    TEST_ASSERT (!az_set_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "flag", AZ_IMPL_FROM_TYPE (AZ_TYPE_BOOLEAN), &set_val));
    TEST_ASSERT_EQUAL_UINT32 (0x1, inst.flags);
    /* Read it back */
    TEST_ASSERT (!az_get_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "flag", &prop_impl, &prop_val.value, 64));
    TEST_ASSERT_EQUAL_UINT (1, prop_val.value.boolean_v);

    /* Write inverted boolean true (stored bit becomes 0) */
    set_val.boolean_v = 1;
    TEST_ASSERT (!az_set_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "flagInv", AZ_IMPL_FROM_TYPE (AZ_TYPE_BOOLEAN), &set_val));
    TEST_ASSERT_EQUAL_UINT32 (0x1, inst.flags);
    TEST_ASSERT (!az_get_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "flagInv", &prop_impl, &prop_val.value, 64));
    TEST_ASSERT_EQUAL_UINT (1, prop_val.value.boolean_v);
    /* Write inverted boolean false (stored bit becomes 1) */
    set_val.boolean_v = 0;
    TEST_ASSERT (!az_set_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "flagInv", AZ_IMPL_FROM_TYPE (AZ_TYPE_BOOLEAN), &set_val));
    TEST_ASSERT_EQUAL_UINT32 (0x3, inst.flags);
    TEST_ASSERT (!az_get_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "flagInv", &prop_impl, &prop_val.value, 64));
    TEST_ASSERT_EQUAL_UINT (0, prop_val.value.boolean_v);

    /* Write 3-bit unsigned integer */
    set_val.uint32_v = 5;
    TEST_ASSERT (!az_set_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "nibble", AZ_IMPL_FROM_TYPE (AZ_TYPE_UINT32), &set_val));
    TEST_ASSERT_EQUAL_UINT32 (0x17, inst.flags);
    TEST_ASSERT (!az_get_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "nibble", &prop_impl, &prop_val.value, 64));
    TEST_ASSERT_EQUAL_UINT (5, prop_val.value.uint32_v);
    /* Overflowing value is masked */
    set_val.uint32_v = 0xff;
    TEST_ASSERT (!az_set_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "nibble", AZ_IMPL_FROM_TYPE (AZ_TYPE_UINT32), &set_val));
    TEST_ASSERT_EQUAL_UINT32 (0x1f, inst.flags);
    TEST_ASSERT (!az_get_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "nibble", &prop_impl, &prop_val.value, 64));
    TEST_ASSERT_EQUAL_UINT (7, prop_val.value.uint32_v);

    /* Write 8-bit unsigned integer */
    set_val.uint32_v = 0xa5;
    TEST_ASSERT (!az_set_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "byte", AZ_IMPL_FROM_TYPE (AZ_TYPE_UINT32), &set_val));
    TEST_ASSERT_EQUAL_UINT32 (0xa51f, inst.flags);
    TEST_ASSERT (!az_get_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "byte", &prop_impl, &prop_val.value, 64));
    TEST_ASSERT_EQUAL_UINT (0xa5, prop_val.value.uint32_v);

    /* Writing one field does not disturb others */
    set_val.boolean_v = 0;
    TEST_ASSERT (!az_set_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "flag", AZ_IMPL_FROM_TYPE (AZ_TYPE_BOOLEAN), &set_val));
    TEST_ASSERT_EQUAL_UINT32 (0xa51e, inst.flags);
    set_val.uint32_v = 0;
    TEST_ASSERT (!az_set_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "byte", AZ_IMPL_FROM_TYPE (AZ_TYPE_UINT32), &set_val));
    TEST_ASSERT_EQUAL_UINT32 (0x1e, inst.flags);
}

/*
 * Masked properties stored in fields of the same width as the property type
 */

typedef struct {
    uint8_t u8;
    uint16_t u16;
    uint64_t u64;
} MaskedWidthInst;

#define MASKEDW_NUM_PROPS 6
#define MASKEDW_PROP_U8 0
#define MASKEDW_PROP_U16 1
#define MASKEDW_PROP_U64 2
#define MASKEDW_PROP_U8_IN_U64 3
#define MASKEDW_PROP_BOOL_IN_U64 4
#define MASKEDW_PROP_BOOL_IN_U8 5

static unsigned int maskedw_type = 0;

static void
maskedw_class_init (AZClass *klass)
{
    /* 3-bit uint8 stored in a uint8_t (bits 1-3) */
    az_class_define_property_value (klass, MASKEDW_PROP_U8, (const uint8_t *) "v8", AZ_TYPE_UINT8, 0,
        AZ_FIELD_INSTANCE, AZ_FIELD_WRITE_VALUE, ARIKKEI_OFFSET (MaskedWidthInst, u8));
    klass->props_self[MASKEDW_PROP_U8].value_type_idx = AZ_TYPE_IDX_UINT8;
    klass->props_self[MASKEDW_PROP_U8].shift = 1;
    klass->props_self[MASKEDW_PROP_U8].mask_width = 3;
    klass->props_self[MASKEDW_PROP_U8].bits = 0;
    /* 5-bit uint16 stored in a uint16_t (bits 4-8) */
    az_class_define_property_value (klass, MASKEDW_PROP_U16, (const uint8_t *) "v16", AZ_TYPE_UINT16, 0,
        AZ_FIELD_INSTANCE, AZ_FIELD_WRITE_VALUE, ARIKKEI_OFFSET (MaskedWidthInst, u16));
    klass->props_self[MASKEDW_PROP_U16].value_type_idx = AZ_TYPE_IDX_UINT16;
    klass->props_self[MASKEDW_PROP_U16].shift = 4;
    klass->props_self[MASKEDW_PROP_U16].mask_width = 5;
    klass->props_self[MASKEDW_PROP_U16].bits = 0;
    /* 20-bit uint64 stored in a uint64_t (bits 40-59) */
    az_class_define_property_value (klass, MASKEDW_PROP_U64, (const uint8_t *) "v64", AZ_TYPE_UINT64, 0,
        AZ_FIELD_INSTANCE, AZ_FIELD_WRITE_VALUE, ARIKKEI_OFFSET (MaskedWidthInst, u64));
    klass->props_self[MASKEDW_PROP_U64].value_type_idx = AZ_TYPE_IDX_UINT64;
    klass->props_self[MASKEDW_PROP_U64].shift = 40;
    klass->props_self[MASKEDW_PROP_U64].mask_width = 20;
    klass->props_self[MASKEDW_PROP_U64].bits = 0;
    /* uint8 property stored in a uint64_t (bits 8-15) */
    az_class_define_property_value (klass, MASKEDW_PROP_U8_IN_U64, (const uint8_t *) "v8in64", AZ_TYPE_UINT8, 0,
        AZ_FIELD_INSTANCE, AZ_FIELD_WRITE_VALUE, ARIKKEI_OFFSET (MaskedWidthInst, u64));
    klass->props_self[MASKEDW_PROP_U8_IN_U64].value_type_idx = AZ_TYPE_IDX_UINT64;
    klass->props_self[MASKEDW_PROP_U8_IN_U64].shift = 8;
    klass->props_self[MASKEDW_PROP_U8_IN_U64].mask_width = 8;
    klass->props_self[MASKEDW_PROP_U8_IN_U64].bits = 0;
    /* Boolean property stored in a uint64_t (bit 63) */
    az_class_define_property_value (klass, MASKEDW_PROP_BOOL_IN_U64, (const uint8_t *) "bin64", AZ_TYPE_BOOLEAN, 0,
        AZ_FIELD_INSTANCE, AZ_FIELD_WRITE_VALUE, ARIKKEI_OFFSET (MaskedWidthInst, u64));
    klass->props_self[MASKEDW_PROP_BOOL_IN_U64].value_type_idx = AZ_TYPE_IDX_UINT64;
    klass->props_self[MASKEDW_PROP_BOOL_IN_U64].shift = 63;
    klass->props_self[MASKEDW_PROP_BOOL_IN_U64].mask_width = 1;
    klass->props_self[MASKEDW_PROP_BOOL_IN_U64].bits = 0;
    /* Boolean property stored in a uint8_t (bit 7) */
    az_class_define_property_value (klass, MASKEDW_PROP_BOOL_IN_U8, (const uint8_t *) "bin8", AZ_TYPE_BOOLEAN, 0,
        AZ_FIELD_INSTANCE, AZ_FIELD_WRITE_VALUE, ARIKKEI_OFFSET (MaskedWidthInst, u8));
    klass->props_self[MASKEDW_PROP_BOOL_IN_U8].value_type_idx = AZ_TYPE_IDX_UINT8;
    klass->props_self[MASKEDW_PROP_BOOL_IN_U8].shift = 7;
    klass->props_self[MASKEDW_PROP_BOOL_IN_U8].mask_width = 1;
    klass->props_self[MASKEDW_PROP_BOOL_IN_U8].bits = 0;
}

static unsigned int
maskedw_get_type (void)
{
    if (!maskedw_type) {
        az_register_type (&maskedw_type, (const unsigned char *) "MaskedWidthTest", AZ_TYPE_STRUCT, sizeof (AZClass), sizeof (MaskedWidthInst),
            AZ_FLAG_FINAL, 0, MASKEDW_NUM_PROPS, maskedw_class_init, NULL, NULL);
    }
    return maskedw_type;
}

static void
test_masked_field_widths()
{
    az_init();
    unsigned int type = maskedw_get_type();
    AZClass *klass = AZ_CLASS_FROM_TYPE (type);
    MaskedWidthInst inst;
    inst.u8 = 0;
    inst.u16 = 0;
    inst.u64 = 0;

    const AZImplementation *prop_impl;
    AZValue64 prop_val;
    AZValue set_val;

    /* uint8 storage */
    set_val.uint8_v = 5;
    TEST_ASSERT (!az_set_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "v8", AZ_IMPL_FROM_TYPE (AZ_TYPE_UINT8), &set_val));
    TEST_ASSERT_EQUAL_UINT8 (0x0a, inst.u8);
    TEST_ASSERT (!az_get_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "v8", &prop_impl, &prop_val.value, 64));
    TEST_ASSERT (prop_impl == AZ_IMPL_FROM_TYPE (AZ_TYPE_UINT8));
    TEST_ASSERT_EQUAL_UINT8 (5, prop_val.value.uint8_v);
    /* Overflow is masked, other bits preserved */
    inst.u8 |= 0x81;
    set_val.uint8_v = 0xff;
    TEST_ASSERT (!az_set_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "v8", AZ_IMPL_FROM_TYPE (AZ_TYPE_UINT8), &set_val));
    TEST_ASSERT_EQUAL_UINT8 (0x8f, inst.u8);

    /* uint16 storage */
    set_val.uint16_v = 17;
    TEST_ASSERT (!az_set_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "v16", AZ_IMPL_FROM_TYPE (AZ_TYPE_UINT16), &set_val));
    TEST_ASSERT_EQUAL_UINT16 (0x0110, inst.u16);
    TEST_ASSERT (!az_get_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "v16", &prop_impl, &prop_val.value, 64));
    TEST_ASSERT (prop_impl == AZ_IMPL_FROM_TYPE (AZ_TYPE_UINT16));
    TEST_ASSERT_EQUAL_UINT16 (17, prop_val.value.uint16_v);
    inst.u16 |= 0x8001;
    set_val.uint16_v = 0xffff;
    TEST_ASSERT (!az_set_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "v16", AZ_IMPL_FROM_TYPE (AZ_TYPE_UINT16), &set_val));
    TEST_ASSERT_EQUAL_UINT16 (0x81f1, inst.u16);

    /* uint64 storage */
    set_val.uint64_v = 0xabcde;
    TEST_ASSERT (!az_set_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "v64", AZ_IMPL_FROM_TYPE (AZ_TYPE_UINT64), &set_val));
    TEST_ASSERT_EQUAL_UINT64 (0xabcde0000000000ULL, inst.u64);
    TEST_ASSERT (!az_get_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "v64", &prop_impl, &prop_val.value, 64));
    TEST_ASSERT (prop_impl == AZ_IMPL_FROM_TYPE (AZ_TYPE_UINT64));
    TEST_ASSERT_EQUAL_UINT64 (0xabcde, prop_val.value.uint64_v);
    inst.u64 |= 0xff;
    set_val.uint64_v = 0xffffffffffffffffULL;
    TEST_ASSERT (!az_set_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "v64", AZ_IMPL_FROM_TYPE (AZ_TYPE_UINT64), &set_val));
    TEST_ASSERT_EQUAL_UINT64 (0x0fffff00000000ffULL, inst.u64);

    /* uint8 property stored in a uint64_t */
    inst.u64 = 0;
    set_val.uint8_v = 0x5a;
    TEST_ASSERT (!az_set_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "v8in64", AZ_IMPL_FROM_TYPE (AZ_TYPE_UINT8), &set_val));
    TEST_ASSERT_EQUAL_UINT64 (0x5a00ULL, inst.u64);
    TEST_ASSERT (!az_get_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "v8in64", &prop_impl, &prop_val.value, 64));
    TEST_ASSERT (prop_impl == AZ_IMPL_FROM_TYPE (AZ_TYPE_UINT8));
    TEST_ASSERT_EQUAL_UINT8 (0x5a, prop_val.value.uint8_v);
    /* Other bits of the container are preserved */
    inst.u64 |= 0xff;
    set_val.uint8_v = 0;
    TEST_ASSERT (!az_set_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "v8in64", AZ_IMPL_FROM_TYPE (AZ_TYPE_UINT8), &set_val));
    TEST_ASSERT_EQUAL_UINT64 (0xffULL, inst.u64);

    /* Boolean property stored in a uint64_t */
    inst.u64 = 0;
    set_val.boolean_v = 1;
    TEST_ASSERT (!az_set_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "bin64", AZ_IMPL_FROM_TYPE (AZ_TYPE_BOOLEAN), &set_val));
    TEST_ASSERT_EQUAL_UINT64 (0x8000000000000000ULL, inst.u64);
    TEST_ASSERT (!az_get_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "bin64", &prop_impl, &prop_val.value, 64));
    TEST_ASSERT (prop_impl == AZ_IMPL_FROM_TYPE (AZ_TYPE_BOOLEAN));
    TEST_ASSERT_EQUAL_UINT (1, prop_val.value.boolean_v);
    set_val.boolean_v = 0;
    TEST_ASSERT (!az_set_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "bin64", AZ_IMPL_FROM_TYPE (AZ_TYPE_BOOLEAN), &set_val));
    TEST_ASSERT_EQUAL_UINT64 (0, inst.u64);

    /* Boolean property stored in a uint8_t */
    inst.u8 = 0;
    set_val.boolean_v = 1;
    TEST_ASSERT (!az_set_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "bin8", AZ_IMPL_FROM_TYPE (AZ_TYPE_BOOLEAN), &set_val));
    TEST_ASSERT_EQUAL_UINT8 (0x80, inst.u8);
    TEST_ASSERT (!az_get_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "bin8", &prop_impl, &prop_val.value, 64));
    TEST_ASSERT_EQUAL_UINT (1, prop_val.value.boolean_v);
    /* Other bits of the container are preserved */
    inst.u8 |= 0x01;
    set_val.boolean_v = 0;
    TEST_ASSERT (!az_set_property_by_key (0, &klass->impl, &inst, (const uint8_t *) "bin8", AZ_IMPL_FROM_TYPE (AZ_TYPE_BOOLEAN), &set_val));
    TEST_ASSERT_EQUAL_UINT8 (0x01, inst.u8);
}

/*
 * Circular type references in class constructors
 *
 * Types referenced from a class constructor are reserved immediately (valid
 * typecode) but constructed lazily if the registration was nested inside another
 * class construction. Consequently circular references through properties and even
 * interface implementation resolve regardless of registration order; only genuine
 * extends/implements cycles are rejected (with a clear error).
 */

typedef struct {
    uint32_t v;
} CircInst;

static unsigned int circ_a_type = 0;
static unsigned int circ_b_type = 0;

static unsigned int circ_b_get_type (void);

static void
circ_a_class_init (AZClass *klass)
{
    /* Property of type B - reserves B (nested registration is deferred) */
    az_class_define_property_value (klass, 0, (const uint8_t *) "b", circ_b_get_type (), 1,
        AZ_FIELD_INSTANCE, AZ_FIELD_WRITE_NONE, ARIKKEI_OFFSET (CircInst, v));
    TEST_ASSERT (circ_b_type != 0);
}

static void
circ_b_class_init (AZClass *klass)
{
    /* B is constructed lazily after A was fully constructed */
    TEST_ASSERT (circ_a_type != 0);
    az_class_define_property_value (klass, 0, (const uint8_t *) "a", circ_a_type, 1,
        AZ_FIELD_INSTANCE, AZ_FIELD_WRITE_NONE, ARIKKEI_OFFSET (CircInst, v));
}

static unsigned int
circ_a_get_type (void)
{
    if (!circ_a_type) {
        az_register_type (&circ_a_type, (const unsigned char *) "CircA", AZ_TYPE_STRUCT, sizeof (AZClass), sizeof (CircInst),
            AZ_FLAG_FINAL, 0, 1, circ_a_class_init, NULL, NULL);
    }
    return circ_a_type;
}

static unsigned int
circ_b_get_type (void)
{
    if (!circ_b_type) {
        az_register_type (&circ_b_type, (const unsigned char *) "CircB", AZ_TYPE_STRUCT, sizeof (AZClass), sizeof (CircInst),
            AZ_FLAG_FINAL, 0, 1, circ_b_class_init, NULL, NULL);
    }
    return circ_b_type;
}

/* Circular interface implementation (works with deferred construction) */

typedef struct {
    AZClass klass;
    AZImplementation iface_impl;
} CircImplClass;

static unsigned int circ_iface_type = 0;
static unsigned int circ_impl_type = 0;

static unsigned int circ_impl_get_type (void);

static void
circ_iface_class_init (AZClass *klass)
{
    /* Reserves CircImpl (nested registration is deferred, not constructed here) */
    az_class_define_property_value (klass, 0, (const uint8_t *) "impl", circ_impl_get_type (), 1,
        AZ_FIELD_INSTANCE, AZ_FIELD_WRITE_NONE, 0);
}

static void
circ_impl_class_init (AZClass *klass)
{
    /* CircImpl is constructed lazily, after the interface was fully constructed */
    az_class_declare_interface (klass, 0, circ_iface_type, ARIKKEI_OFFSET (CircImplClass, iface_impl), 0);
}

static unsigned int
circ_iface_get_type (void)
{
    if (!circ_iface_type) {
        az_register_interface_type (&circ_iface_type, (const unsigned char *) "CircIface", AZ_TYPE_INTERFACE,
            sizeof (AZInterfaceClass), sizeof (AZImplementation), sizeof (uint32_t), AZ_FLAG_ABSTRACT, 0, 1,
            circ_iface_class_init, NULL, NULL, NULL);
    }
    return circ_iface_type;
}

static unsigned int
circ_impl_get_type (void)
{
    if (!circ_impl_type) {
        az_register_type (&circ_impl_type, (const unsigned char *) "CircImpl", AZ_TYPE_STRUCT, sizeof (CircImplClass), sizeof (CircInst),
            AZ_FLAG_FINAL, 1, 0, circ_impl_class_init, NULL, NULL);
    }
    return circ_impl_type;
}

/*
 * The esoteric case: A implements B and C, B extends C and D, C has a property of A.
 * Previously the result depended on the registration entry point.
 */

typedef struct {
    AZClass klass;
    AZImplementation b_impl;
    AZImplementation c_impl;
} CDAClass;

typedef struct {
    uint32_t b_data;
    uint32_t c_data;
} CDAInst;

static unsigned int cd_a_type = 0, cd_b_type = 0, cd_c_type = 0, cd_d_type = 0;

static unsigned int cd_a_get_type (void);

static void
cd_c_class_init (AZClass *klass)
{
    /* Property referring to A - reserves A, does not construct it */
    az_class_define_property_value (klass, 0, (const uint8_t *) "a", cd_a_get_type (), 1,
        AZ_FIELD_INSTANCE, AZ_FIELD_WRITE_NONE, ARIKKEI_OFFSET (CDAInst, b_data));
}

static unsigned int
cd_c_get_type (void)
{
    if (!cd_c_type) {
        az_register_interface_type (&cd_c_type, (const unsigned char *) "CDC", AZ_TYPE_INTERFACE,
            sizeof (AZInterfaceClass), sizeof (AZImplementation), sizeof (uint32_t), AZ_FLAG_ABSTRACT, 0, 1,
            cd_c_class_init, NULL, NULL, NULL);
    }
    return cd_c_type;
}

static unsigned int
cd_d_get_type (void)
{
    if (!cd_d_type) {
        az_register_interface_type (&cd_d_type, (const unsigned char *) "CDD", AZ_TYPE_INTERFACE,
            sizeof (AZInterfaceClass), sizeof (AZImplementation), sizeof (uint32_t), AZ_FLAG_ABSTRACT, 0, 0,
            NULL, NULL, NULL, NULL);
    }
    return cd_d_type;
}

static void
cd_b_class_init (AZClass *klass)
{
    /* B extends C and D; declaring C constructs it (reserving A, not constructing it) */
    az_class_declare_interface (klass, 0, cd_c_get_type (), 0, 0);
    az_class_declare_interface (klass, 1, cd_d_get_type (), 0, 0);
}

static unsigned int
cd_b_get_type (void)
{
    if (!cd_b_type) {
        az_register_interface_type (&cd_b_type, (const unsigned char *) "CDB", AZ_TYPE_INTERFACE,
            sizeof (AZInterfaceClass), sizeof (AZImplementation), sizeof (uint32_t), AZ_FLAG_ABSTRACT, 2, 0,
            cd_b_class_init, NULL, NULL, NULL);
    }
    return cd_b_type;
}

static void
cd_a_class_init (AZClass *klass)
{
    /* A is constructed on first access; B and C are fully constructed by then */
    az_class_declare_interface (klass, 0, cd_b_get_type (), ARIKKEI_OFFSET (CDAClass, b_impl), ARIKKEI_OFFSET (CDAInst, b_data));
    az_class_declare_interface (klass, 1, cd_c_get_type (), ARIKKEI_OFFSET (CDAClass, c_impl), ARIKKEI_OFFSET (CDAInst, c_data));
}

static unsigned int
cd_a_get_type (void)
{
    if (!cd_a_type) {
        az_register_type (&cd_a_type, (const unsigned char *) "CDA", AZ_TYPE_STRUCT, sizeof (CDAClass), sizeof (CDAInst),
            AZ_FLAG_FINAL, 2, 0, cd_a_class_init, NULL, NULL);
    }
    return cd_a_type;
}

/* Genuine extends cycle: X extends Y, Y extends X - the inner edge is rejected */

static unsigned int cyc_x_type = 0, cyc_y_type = 0;

static unsigned int cyc_y_get_type (void);

static void
cyc_x_class_init (AZClass *klass)
{
    az_class_declare_interface (klass, 0, cyc_y_get_type (), 0, 0);
}

static void
cyc_y_class_init (AZClass *klass)
{
    /* X is mid-construction: rejected with a clear error, Y completes without it */
    az_class_declare_interface (klass, 0, cyc_x_type, 0, 0);
}

static unsigned int
cyc_x_get_type (void)
{
    if (!cyc_x_type) {
        az_register_interface_type (&cyc_x_type, (const unsigned char *) "CycX", AZ_TYPE_INTERFACE,
            sizeof (AZInterfaceClass), sizeof (AZImplementation), sizeof (uint32_t), AZ_FLAG_ABSTRACT, 1, 0,
            cyc_x_class_init, NULL, NULL, NULL);
    }
    return cyc_x_type;
}

static unsigned int
cyc_y_get_type (void)
{
    if (!cyc_y_type) {
        az_register_interface_type (&cyc_y_type, (const unsigned char *) "CycY", AZ_TYPE_INTERFACE,
            sizeof (AZInterfaceClass), sizeof (AZImplementation), sizeof (uint32_t), AZ_FLAG_ABSTRACT, 1, 0,
            cyc_y_class_init, NULL, NULL, NULL);
    }
    return cyc_y_type;
}

static void
test_circular_reference()
{
    az_init();
    /* Circular property references by typecode */
    unsigned int ta = circ_a_get_type ();
    unsigned int tb = circ_b_get_type ();
    AZClass *ka = AZ_CLASS_FROM_TYPE (ta);
    TEST_ASSERT (ka != NULL);
    TEST_ASSERT_EQUAL_UINT (tb, ka->props_self[0].type);
    /* B is constructed on first access */
    AZClass *kb = AZ_CLASS_FROM_TYPE (tb);
    TEST_ASSERT (kb != NULL);
    TEST_ASSERT_EQUAL_UINT (ta, kb->props_self[0].type);
    /* Circular interface implementation now works (deferred construction) */
    unsigned int ti = circ_iface_get_type ();
    unsigned int tm = circ_impl_get_type ();
    TEST_ASSERT (AZ_CLASS_FROM_TYPE (ti) != NULL);
    TEST_ASSERT (AZ_CLASS_FROM_TYPE (tm) != NULL);
    TEST_ASSERT (az_type_implements (tm, ti));
    /* The esoteric case: entry from B, property/interface mix */
    unsigned int tcb = cd_b_get_type ();
    unsigned int tcc = cd_c_get_type ();
    unsigned int tcd = cd_d_get_type ();
    unsigned int tca = cd_a_get_type ();
    TEST_ASSERT (az_type_implements (tcb, tcc));
    TEST_ASSERT (az_type_implements (tcb, tcd));
    TEST_ASSERT (az_type_implements (tca, tcb));
    TEST_ASSERT (az_type_implements (tca, tcc));
    /* Transitive: A implements D through B */
    TEST_ASSERT (az_type_implements (tca, tcd));
    /* Genuine interface cycle: the closing edge is rejected, everything completes */
    unsigned int tx = cyc_x_get_type ();
    unsigned int ty = cyc_y_get_type ();
    TEST_ASSERT (AZ_CLASS_FROM_TYPE (tx) != NULL);
    TEST_ASSERT (AZ_CLASS_FROM_TYPE (ty) != NULL);
    TEST_ASSERT (az_type_implements (tx, ty));
    TEST_ASSERT (!az_type_implements (ty, tx));
}

/*
 * Race string collation from multiple threads.
 *
 * All threads interning the same content have to get the same collated AZString
 * instance, and the collation table has to survive concurrent
 * new/lookup/unref/concat (including disposal churn and resurrection).
 */

#define SMT_NUM_THREADS 8
#define SMT_NUM_ITERS 2000
#define SMT_NUM_STRINGS 8

static const char *smt_strings[SMT_NUM_STRINGS] = {
    "alpha", "beta", "gamma", "delta", "alphabeta", "deltata", "epsilon", "zeta"
};

static AZString *smt_results[SMT_NUM_THREADS][SMT_NUM_STRINGS];
static AZString *smt_concat[SMT_NUM_THREADS];

static int
string_mt_thread (void *arg)
{
    unsigned int seed = (unsigned int) (uintptr_t) arg;
    AZString *alpha = az_string_new ((const unsigned char *) "alpha");
    AZString *beta = az_string_new ((const unsigned char *) "beta");
    for (unsigned int i = 0; i < SMT_NUM_ITERS; i++) {
        unsigned int idx = (seed + i) % SMT_NUM_STRINGS;
        /* Intern, verify collation against lookup, and churn the previous ref */
        AZString *s = az_string_new ((const unsigned char *) smt_strings[idx]);
        AZString *l = az_string_lookup ((const unsigned char *) smt_strings[idx]);
        if (l) {
            if (l != s) return (int) (idx + 1);
            az_string_unref (l);
        }
        if (smt_results[seed][idx]) az_string_unref (smt_results[seed][idx]);
        smt_results[seed][idx] = s;
        /* Concat exercises the create-collate-discard path */
        AZString *c = az_string_concat (alpha, beta);
        if (smt_concat[seed]) az_string_unref (smt_concat[seed]);
        smt_concat[seed] = c;
    }
    az_string_unref (alpha);
    az_string_unref (beta);
    return 0;
}

static void
test_strings_mt()
{
    az_init();
    thrd_t threads[SMT_NUM_THREADS];
    for (int i = 0; i < SMT_NUM_THREADS; i++) {
        TEST_ASSERT(thrd_create(&threads[i], string_mt_thread, (void *) (uintptr_t) i) == thrd_success);
    }
    int results[SMT_NUM_THREADS];
    for (int i = 0; i < SMT_NUM_THREADS; i++) {
        TEST_ASSERT(thrd_join(threads[i], &results[i]) == thrd_success);
        TEST_ASSERT_EQUAL (0, results[i]);
    }
    /* All threads agree on every collated instance */
    AZString *alphabet = az_string_lookup ((const unsigned char *) "alphabeta");
    TEST_ASSERT (alphabet != NULL);
    for (unsigned int idx = 0; idx < SMT_NUM_STRINGS; idx++) {
        AZString *ref = az_string_lookup ((const unsigned char *) smt_strings[idx]);
        TEST_ASSERT (ref != NULL);
        for (int i = 0; i < SMT_NUM_THREADS; i++) {
            TEST_ASSERT (smt_results[i][idx] == NULL || smt_results[i][idx] == ref);
        }
        az_string_unref (ref);
    }
    for (int i = 0; i < SMT_NUM_THREADS; i++) {
        TEST_ASSERT (smt_concat[i] == alphabet);
    }
    az_string_unref (alphabet);
    /* Cleanup */
    for (int i = 0; i < SMT_NUM_THREADS; i++) {
        for (unsigned int idx = 0; idx < SMT_NUM_STRINGS; idx++) {
            if (smt_results[i][idx]) az_string_unref (smt_results[i][idx]);
        }
        if (smt_concat[i]) az_string_unref (smt_concat[i]);
    }
}

/*
 * Boxed interface conversion
 *
 * A boxed interface contains the whole instantiable object (for lifetime) and the
 * presented interface view onto it. Converting a boxed interface to a supertype
 * interface has to preserve the presented view, not re-resolve the target from
 * the containing object: the keyset view of a map is a collection, but the map
 * itself is also a collection - resolving from the map would yield the wrong view.
 */

typedef struct {
    AZClass klass;
    AZImplementation keys_impl;
    AZImplementation coll_impl;
} BIMapClass;

typedef struct {
    uint32_t keys_data;
    uint32_t coll_data;
} BIMapInst;

static unsigned int bi_coll_type = 0;
static unsigned int bi_keys_type = 0;
static unsigned int bi_map_type = 0;

static unsigned int
bi_coll_get_type (void)
{
    if (!bi_coll_type) {
        az_register_interface_type (&bi_coll_type, (const unsigned char *) "BIColl", AZ_TYPE_INTERFACE,
            sizeof (AZInterfaceClass), sizeof (AZImplementation), sizeof (uint32_t), AZ_FLAG_ABSTRACT, 0, 0,
            NULL, NULL, NULL, NULL);
    }
    return bi_coll_type;
}

static unsigned int
bi_keys_get_type (void)
{
    if (!bi_keys_type) {
        az_register_interface_type (&bi_keys_type, (const unsigned char *) "BIKeys", bi_coll_get_type (),
            sizeof (AZInterfaceClass), sizeof (AZImplementation), sizeof (uint32_t), AZ_FLAG_ABSTRACT, 0, 0,
            NULL, NULL, NULL, NULL);
    }
    return bi_keys_type;
}

static void
bi_map_class_init (AZClass *klass)
{
    /* The map presents both the keyset view and a direct collection view */
    az_class_declare_interface (klass, 0, bi_keys_get_type (), ARIKKEI_OFFSET (BIMapClass, keys_impl), ARIKKEI_OFFSET (BIMapInst, keys_data));
    az_class_declare_interface (klass, 1, bi_coll_get_type (), ARIKKEI_OFFSET (BIMapClass, coll_impl), ARIKKEI_OFFSET (BIMapInst, coll_data));
}

static unsigned int
bi_map_get_type (void)
{
    if (!bi_map_type) {
        az_register_type (&bi_map_type, (const unsigned char *) "BIMap", AZ_TYPE_STRUCT, sizeof (BIMapClass), sizeof (BIMapInst),
            AZ_FLAG_FINAL, 2, 0, bi_map_class_init, NULL, NULL);
    }
    return bi_map_type;
}

static unsigned int
bi_mapb_get_type (void)
{
    static unsigned int block_type = 0;
    if (!block_type) {
        az_register_type (&block_type, (const unsigned char *) "BIMapBlock", AZ_TYPE_BLOCK, sizeof (BIMapClass), sizeof (BIMapInst),
            AZ_FLAG_FINAL, 2, 0, bi_map_class_init, NULL, NULL);
    }
    return block_type;
}

static void
test_boxed_interface_conversion()
{
    az_init();
    unsigned int keys_type = bi_keys_get_type ();
    unsigned int coll_type = bi_coll_get_type ();
    unsigned int map_type = bi_map_get_type ();
    BIMapInst minst = { 111, 222 };
    /* Box the value map presenting the Keys view - the box owns a copy of the value,
     * so the view is relocated into the copy (Law B) */
    AZBoxedInterface *box = az_boxed_interface_new_from_impl_instance (AZ_IMPL_FROM_TYPE(map_type), &minst, keys_type);
    TEST_ASSERT (box->inst == (char *) &box->val + ARIKKEI_OFFSET (BIMapInst, keys_data));
    /* Keys -> Coll: the keyset view has to be preserved (not re-resolved from the map) */
    const AZImplementation *dst_impl = NULL;
    AZValue dst_val;
    AZValue src;
    src.reference = &box->reference;
    TEST_ASSERT_EQUAL_INT (AZ_CONVERSION_EXACT,
        az_value_convert (&dst_impl, &dst_val, sizeof (dst_val), AZ_BOXED_INTERFACE_IMPL, &src, coll_type, AZ_CONVERT_AUTO));
    AZBoxedInterface *out = (AZBoxedInterface *) dst_val.reference;
    /* Keys is a subtype of Coll: the original box is kept */
    TEST_ASSERT (out == box);
    TEST_ASSERT (out->inst == box->inst);
    az_boxed_interface_unref (out);
    az_boxed_interface_unref (box);

    /* Plain block: the lifetime is caller-managed - delivered naked (Law B) */
    unsigned int block_type = bi_mapb_get_type ();
    AZValue if_val;
    const AZImplementation *if_impl = az_instance_get_interface_autobox (AZ_IMPL_FROM_TYPE(block_type), &minst, keys_type, &if_val);
    TEST_ASSERT (if_impl != NULL && AZ_IMPL_TYPE(if_impl) == keys_type);
    TEST_ASSERT (if_val.block == &minst.keys_data);
    /* Constructors refuse to fake ownership */
    TEST_ASSERT (az_boxed_interface_new_from_impl_instance (AZ_IMPL_FROM_TYPE(block_type), &minst, keys_type) == NULL);
    az_value_clear (if_impl, &if_val);
}

static unsigned int
pv_can_convert (const AZPackedValue *from, unsigned int to_type, AZConversionType conversion_type)
{
    unsigned int from_type = (from->impl) ? AZ_PACKED_VALUE_TYPE (from) : AZ_TYPE_NONE;
    return az_type_get_conversion_to (from_type, to_type) <= conversion_type;
}

static void
test_packed_value_conversion()
{
    az_init();
    AZPackedValue from = {0};
    AZPackedValue dst = {0};
    int32_t i32 = 42;
    az_packed_value_set (&from, AZ_IMPL_FROM_TYPE (AZ_TYPE_INT32), &i32);

    /* can_convert is az_type_get_conversion_to gated by the conversion category */
    TEST_ASSERT_FALSE (pv_can_convert (&from, AZ_TYPE_FLOAT, AZ_CONVERT_AUTO));
    TEST_ASSERT_TRUE (pv_can_convert (&from, AZ_TYPE_FLOAT, AZ_CONVERT_CONDITIONAL));
    TEST_ASSERT_TRUE (pv_can_convert (&from, AZ_TYPE_DOUBLE, AZ_CONVERT_AUTO));
    TEST_ASSERT_TRUE (pv_can_convert (&from, AZ_TYPE_ANY, AZ_CONVERT_AUTO));
    TEST_ASSERT_FALSE (pv_can_convert (&from, AZ_TYPE_NONE, AZ_CONVERT_EXPLICIT));
    TEST_ASSERT_FALSE (pv_can_convert (&from, AZ_TYPE_STRING, AZ_CONVERT_EXPLICIT));

    /* Numeric conversion */
    TEST_ASSERT_EQUAL_INT (AZ_CONVERSION_EXACT,
        az_packed_value_convert (&dst, from.impl, &from.v, AZ_TYPE_DOUBLE, AZ_CONVERT_CONDITIONAL));
    TEST_ASSERT_EQUAL_UINT (AZ_TYPE_DOUBLE, AZ_PACKED_VALUE_TYPE (&dst));
    TEST_ASSERT (dst.v.double_v == 42.0);
    az_packed_value_clear (&dst);

    /* Failed conversion leaves dst untouched */
    AZString *str = az_string_new ((const uint8_t *) "test");
    az_packed_value_set_reference (&dst, AZ_TYPE_STRING, &str->reference);
    TEST_ASSERT_EQUAL_UINT (2, str->reference.refcount);
    TEST_ASSERT_EQUAL_INT (AZ_CONVERSION_FAILED,
        az_packed_value_convert (&dst, from.impl, &from.v, AZ_TYPE_STRING, AZ_CONVERT_CONDITIONAL));
    TEST_ASSERT_EQUAL_UINT (AZ_TYPE_STRING, AZ_PACKED_VALUE_TYPE (&dst));
    TEST_ASSERT (dst.v.string == str);
    TEST_ASSERT_EQUAL_UINT (2, str->reference.refcount);

    /* Upcast copies the reference (src keeps its own) */
    az_packed_value_set_reference (&from, AZ_TYPE_STRING, &str->reference);
    TEST_ASSERT_EQUAL_INT (AZ_CONVERSION_EXACT,
        az_packed_value_convert (&dst, from.impl, &from.v, AZ_TYPE_ANY, AZ_CONVERT_AUTO));
    TEST_ASSERT (dst.v.reference == &str->reference);
    TEST_ASSERT_EQUAL_UINT (3, str->reference.refcount);
    az_packed_value_clear (&dst);
    az_packed_value_clear (&from);
    TEST_ASSERT_EQUAL_UINT (1, str->reference.refcount);

    /* Untyped null converts to typed null of block types */
    TEST_ASSERT_TRUE (pv_can_convert (&dst, AZ_TYPE_STRING, AZ_CONVERT_AUTO));
    TEST_ASSERT_FALSE (pv_can_convert (&dst, AZ_TYPE_INT32, AZ_CONVERT_AUTO));
    TEST_ASSERT_EQUAL_INT (AZ_CONVERSION_EXACT,
        az_packed_value_convert (&dst, dst.impl, &dst.v, AZ_TYPE_STRING, AZ_CONVERT_AUTO));
    TEST_ASSERT_EQUAL_UINT (AZ_TYPE_STRING, AZ_PACKED_VALUE_TYPE (&dst));
    TEST_ASSERT (dst.v.block == NULL);

    /* In-place conversion consumes the old content */
    az_packed_value_set (&from, AZ_IMPL_FROM_TYPE (AZ_TYPE_INT32), &i32);
    TEST_ASSERT_EQUAL_INT (AZ_CONVERSION_EXACT,
        az_packed_value_convert (&from, from.impl, &from.v, AZ_TYPE_DOUBLE, AZ_CONVERT_CONDITIONAL));
    TEST_ASSERT_EQUAL_UINT (AZ_TYPE_DOUBLE, AZ_PACKED_VALUE_TYPE (&from));
    TEST_ASSERT (from.v.double_v == 42.0);
    az_packed_value_clear (&from);
    az_string_unref (str);
}

typedef struct { unsigned int count; unsigned int stop_at; } IterCtx;

static int
iter_count_prop (const AZPropertyDef *def, unsigned int prop_idx, void *data)
{
    IterCtx *ctx = (IterCtx *) data;
    ctx->count += 1;
    if (ctx->stop_at && (ctx->count >= ctx->stop_at)) return AZ_ITERATION_STOP;
    return AZ_OK;
}

static int
iter_fail_prop (const AZPropertyDef *def, unsigned int prop_idx, void *data)
{
    ((IterCtx *) data)->count += 1;
    return AZ_NOT_FOUND;
}

static int
iter_count_iface (const AZImplementation *iface_impl, void *iface_inst, unsigned int if_type, unsigned int level, void *data)
{
    IterCtx *ctx = (IterCtx *) data;
    ctx->count += 1;
    if (ctx->stop_at && (ctx->count >= ctx->stop_at)) return AZ_ITERATION_STOP;
    return AZ_OK;
}

static int
iter_fail_iface (const AZImplementation *iface_impl, void *iface_inst, unsigned int if_type, unsigned int level, void *data)
{
    ((IterCtx *) data)->count += 1;
    return AZ_NOT_FOUND;
}

static void
test_iteration(void)
{
    az_init();
    /* A buffer output stream sees the 3 interface methods (write/print/printLn) as properties */
    AZBufferOutputStream *bostream = (AZBufferOutputStream *) az_instance_new(AZ_TYPE_BUFFER_OUTPUT_STREAM);
    const AZImplementation *impl = AZ_IMPL_FROM_TYPE(AZ_TYPE_BUFFER_OUTPUT_STREAM);

    /* Full enumeration returns AZ_OK */
    IterCtx ctx = { 0, 0 };
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_foreach_property (0, impl, bostream, iter_count_prop, &ctx));
    TEST_ASSERT(ctx.count >= 3);
    /* Early stop echoes the token */
    ctx.count = 0;
    ctx.stop_at = 2;
    TEST_ASSERT_EQUAL_INT(AZ_ITERATION_STOP, az_foreach_property (0, impl, bostream, iter_count_prop, &ctx));
    TEST_ASSERT_EQUAL_UINT(2, ctx.count);
    /* Errors are propagated */
    ctx.count = 0;
    TEST_ASSERT_EQUAL_INT(AZ_NOT_FOUND, az_foreach_property (0, impl, bostream, iter_fail_prop, &ctx));
    TEST_ASSERT_EQUAL_UINT(1, ctx.count);

    /* Same contract for interface enumeration */
    ctx.count = 0;
    ctx.stop_at = 0;
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_foreach_interface (0, impl, bostream, iter_count_iface, &ctx));
    TEST_ASSERT(ctx.count >= 1);
    ctx.count = 0;
    ctx.stop_at = 1;
    TEST_ASSERT_EQUAL_INT(AZ_ITERATION_STOP, az_foreach_interface (0, impl, bostream, iter_count_iface, &ctx));
    TEST_ASSERT_EQUAL_UINT(1, ctx.count);
    ctx.count = 0;
    TEST_ASSERT_EQUAL_INT(AZ_NOT_FOUND, az_foreach_interface (0, impl, bostream, iter_fail_iface, &ctx));
    TEST_ASSERT_EQUAL_UINT(1, ctx.count);

    /* Type-level wrappers behave the same */
    ctx.count = 0;
    ctx.stop_at = 2;
    TEST_ASSERT_EQUAL_INT(AZ_ITERATION_STOP, az_foreach_property (0, AZ_IMPL_FROM_TYPE(AZ_TYPE_BUFFER_OUTPUT_STREAM), NULL, iter_count_prop, &ctx));
    TEST_ASSERT_EQUAL_UINT(2, ctx.count);

    az_instance_delete(AZ_TYPE_BUFFER_OUTPUT_STREAM, bostream);
}

/*
 * AZValueArray: a dynamic array of arbitrary values (subtypes of the pre-set type).
 * Values <= 8 bytes are stored inline in the entry array, bigger values in a
 * separate data pool in units of 16-byte (AZValue) blocks.
 */

/* Struct types of different sizes for the test */
typedef struct { uint32_t marker; uint8_t data[252]; } VAStruct;

static unsigned int va_types[5] = {0, 0, 0, 0, 0};

/* sizes: 4, 8 (inline), 16, 24, 40 (data pool: 1, 2, 3 blocks) */
static const unsigned int va_sizes[5] = {4, 8, 16, 24, 40};

static unsigned int
va_type_get (unsigned int i)
{
    if (!va_types[i]) {
        uint8_t name[32];
        snprintf ((char *) name, 32, "VAStruct%u", va_sizes[i]);
        az_register_type (&va_types[i], name, AZ_TYPE_STRUCT, sizeof (AZClass), va_sizes[i], AZ_FLAG_FINAL, 0, 0, NULL, NULL, NULL);
    }
    return va_types[i];
}

/* Fill a struct with an index-dependent pattern */
static void
va_fill (AZValue *v, unsigned int size, unsigned int seed)
{
    uint8_t *p = (uint8_t *) v;
    for (unsigned int i = 0; i < size; i++) p[i] = (uint8_t) (seed + i);
}

static unsigned int
va_check (AZValue *v, unsigned int size, unsigned int seed)
{
    uint8_t *p = (uint8_t *) v;
    for (unsigned int i = 0; i < size; i++) {
        if (p[i] != (uint8_t) (seed + i)) return 0;
    }
    return 1;
}

/* Read an element and verify its content */
static void
va_verify_element (AZValueArray *va, unsigned int idx, unsigned int type_idx, unsigned int seed)
{
    void *list_inst;
    const AZImplementation *list_impl = az_instance_get_interface (AZ_IMPL_FROM_TYPE(AZ_TYPE_VALUE_ARRAY), va, AZ_TYPE_LIST, &list_inst);
    const AZImplementation *impl;
    AZValue64 val;
    impl = az_list_get_element ((const AZListImplementation *) list_impl, list_inst, idx, &val.value, sizeof (AZValue64));
    TEST_ASSERT (impl == AZ_IMPL_FROM_TYPE(va_type_get (type_idx)));
    TEST_ASSERT (va_check (&val.value, va_sizes[type_idx], seed));
}

static void
test_value_array()
{
    az_init();
    az_value_array_get_type ();
    AZValueArray *va = az_value_array_new (AZ_TYPE_ANY, 8);
    TEST_ASSERT_EQUAL_UINT (8, va->size);
    TEST_ASSERT_EQUAL_UINT (1, va->reference.refcount);

    /* Fill with inline values (4 and 8 bytes) */
    for (unsigned int i = 0; i < 8; i++) {
        AZValue64 v;
        va_fill (&v.value, va_sizes[i % 2], i);
        az_value_array_set_element_from_val (va, i, AZ_IMPL_FROM_TYPE(va_type_get (i % 2)), &v.value);
    }
    for (unsigned int i = 0; i < 8; i++) {
        va_verify_element (va, i, i % 2, i);
    }

    /* Replace with big values (16/24/40 bytes -> data pool) */
    for (unsigned int i = 0; i < 8; i++) {
        AZValue64 v;
        unsigned int t = 2 + (i % 3);
        va_fill (&v.value, va_sizes[t], 100 + i);
        az_value_array_set_element_from_val (va, i, AZ_IMPL_FROM_TYPE(va_type_get (t)), &v.value);
    }
    /* Every big value must read back its own content */
    for (unsigned int i = 0; i < 8; i++) {
        va_verify_element (va, i, 2 + (i % 3), 100 + i);
    }

    /* Mix: replace some big with small and vice versa */
    AZValue64 s0; va_fill (&s0.value, 4, 50);
    az_value_array_set_element_from_val (va, 1, AZ_IMPL_FROM_TYPE(va_type_get (0)), &s0.value);   /* big -> small */
    AZValue64 s1; va_fill (&s1.value, 40, 60);
    az_value_array_set_element_from_val (va, 4, AZ_IMPL_FROM_TYPE(va_type_get (4)), &s1.value);   /* big -> bigger */
    AZValue64 s2; va_fill (&s2.value, 8, 70);
    az_value_array_set_element_from_val (va, 2, AZ_IMPL_FROM_TYPE(va_type_get (1)), &s2.value);   /* big -> small */
    /* Final state: idx0=S16(100), idx1=S4(50), idx2=S8(70), idx3=S16(103), idx4=S40(60), idx5=S40(105), idx6=S16(106), idx7=S24(107) */
    va_verify_element (va, 0, 2, 100);
    va_verify_element (va, 1, 0, 50);
    va_verify_element (va, 2, 1, 70);
    va_verify_element (va, 3, 2, 103);
    va_verify_element (va, 4, 4, 60);
    va_verify_element (va, 5, 4, 105);
    va_verify_element (va, 6, 2, 106);
    va_verify_element (va, 7, 3, 107);

    /* Remove elements from the middle/end */
    az_value_array_set_length (va, 5);
    TEST_ASSERT_EQUAL_UINT (5, va->size);
    va_verify_element (va, 0, 2, 100);
    va_verify_element (va, 1, 0, 50);
    va_verify_element (va, 2, 1, 70);
    va_verify_element (va, 3, 2, 103);
    va_verify_element (va, 4, 4, 60);

    /* Grow again and refill */
    az_value_array_set_length (va, 10);
    TEST_ASSERT_EQUAL_UINT (10, va->size);
    for (unsigned int i = 5; i < 10; i++) {
        AZValue64 v;
        unsigned int t = i % 5;
        va_fill (&v.value, va_sizes[t], 200 + i);
        az_value_array_set_element_from_val (va, i, AZ_IMPL_FROM_TYPE(va_type_get (t)), &v.value);
    }
    for (unsigned int i = 5; i < 10; i++) {
        va_verify_element (va, i, i % 5, 200 + i);
    }
    /* The survivors are intact */
    va_verify_element (va, 0, 2, 100);
    va_verify_element (va, 4, 4, 60);

    /* It is a proper reference type now: refcounted and storable in AZValue */
    TEST_ASSERT (AZ_CLASS_IS_REFERENCE(AZ_CLASS_FROM_TYPE(AZ_TYPE_VALUE_ARRAY)));
    az_reference_ref ((AZReference *) va);
    TEST_ASSERT_EQUAL_UINT (2, va->reference.refcount);
    /* Store into an AZValue: takes a counted reference */
    AZValue stored;
    az_value_set_raw (AZ_IMPL_FROM_TYPE(AZ_TYPE_VALUE_ARRAY), &stored, va);
    TEST_ASSERT_EQUAL_UINT (3, va->reference.refcount);
    /* Drop our reference; the value keeps the array alive */
    az_reference_unref ((AZReferenceClass *) AZ_CLASS_FROM_TYPE(AZ_TYPE_VALUE_ARRAY), (AZReference *) va);
    TEST_ASSERT_EQUAL_UINT (2, va->reference.refcount);
    /* Content is intact through the shared reference */
    va_verify_element (va, 0, 2, 100);
    /* Clearing the value releases its reference */
    az_value_clear (AZ_IMPL_FROM_TYPE(AZ_TYPE_VALUE_ARRAY), &stored);
    TEST_ASSERT_EQUAL_UINT (1, va->reference.refcount);

    /*
     * Untyped nulls (AZ_TYPE_NONE): write, overwrite, read back
     */
    az_value_array_set_length (va, 0);
    az_value_array_set_length (va, 4);
    for (unsigned int i = 0; i < 4; i++) {
        /* Fresh elements are untyped nulls; writing NULL again is a no-op */
        TEST_ASSERT (va->values[i].impl == NULL);
        az_value_array_set_element (va, i, NULL, NULL);
        TEST_ASSERT (va->values[i].impl == NULL);
    }
    /* A null element reads back as NULL implementation */
    AZValue64 nv;
    TEST_ASSERT (az_value_array_get_element (va, 2, &nv.value, sizeof (AZValue64)) == NULL);

    /* Overwriting a value with NULL clears the element (inline value) */
    AZValue64 v;
    va_fill (&v.value, 8, 90);
    az_value_array_set_element_from_val (va, 0, AZ_IMPL_FROM_TYPE(va_type_get (1)), &v.value);
    va_verify_element (va, 0, 1, 90);
    az_value_array_set_element (va, 0, NULL, NULL);
    TEST_ASSERT (va->values[0].impl == NULL);

    /* Same for a data-pool value: the pool slots are reclaimed */
    va_fill (&v.value, 40, 91);
    az_value_array_set_element_from_val (va, 0, AZ_IMPL_FROM_TYPE(va_type_get (4)), &v.value);
    va_verify_element (va, 0, 4, 91);
    az_value_array_set_element (va, 0, NULL, NULL);
    TEST_ASSERT (va->values[0].impl == NULL);

    /* NULL -> value: writing into a cleared slot works */
    va_fill (&v.value, 4, 92);
    az_value_array_set_element_from_val (va, 0, AZ_IMPL_FROM_TYPE(va_type_get (0)), &v.value);
    va_verify_element (va, 0, 0, 92);
    az_value_array_set_element (va, 0, NULL, NULL);

    /* A null element is found by contains(NULL) */
    {
        void *coll_inst;
        const AZImplementation *coll_impl = az_instance_get_interface (AZ_IMPL_FROM_TYPE(AZ_TYPE_VALUE_ARRAY), va, AZ_TYPE_COLLECTION, &coll_inst);
        TEST_ASSERT (az_collection_contains ((const AZCollectionImplementation *) coll_impl, (AZCollection *) coll_inst, NULL, NULL));
    }

    /* to_string works over nulls */
    {
        uint8_t buf[128];
        unsigned int len = az_instance_to_string (AZ_IMPL_FROM_TYPE(AZ_TYPE_VALUE_ARRAY), va, buf, sizeof (buf));
        TEST_ASSERT (len < sizeof (buf));
        TEST_ASSERT_EQUAL_STRING ("[null,null,null,null]", (char *) buf);
    }

    /*
     * Reference elements: write/overwrite/clear must not leak references
     */
    az_value_array_set_length (va, 0);
    az_value_array_set_length (va, 6);
    AZString *rs[9];
    for (unsigned int i = 0; i < 9; i++) {
        uint8_t name[16];
        snprintf ((char *) name, 16, "ref%u", i);
        rs[i] = az_string_new (name);
        TEST_ASSERT_EQUAL_UINT (1, rs[i]->reference.refcount);
    }

    /* Writing a reference stores a counted reference */
    for (unsigned int i = 0; i < 6; i++) {
        az_value_array_set_element (va, i, AZ_IMPL_FROM_TYPE(AZ_TYPE_STRING), rs[i]);
        TEST_ASSERT_EQUAL_UINT (2, rs[i]->reference.refcount);
    }

    /* Overwriting releases the old reference and holds the new one */
    for (unsigned int i = 0; i < 3; i++) {
        az_value_array_set_element (va, i, AZ_IMPL_FROM_TYPE(AZ_TYPE_STRING), rs[6 + i]);
        TEST_ASSERT_EQUAL_UINT (1, rs[i]->reference.refcount);
        TEST_ASSERT_EQUAL_UINT (2, rs[6 + i]->reference.refcount);
    }

    /* Clearing an element releases its reference */
    az_value_array_set_element (va, 3, NULL, NULL);
    TEST_ASSERT_EQUAL_UINT (1, rs[3]->reference.refcount);

    /* Shrinking clears the tail (slots 4,5 hold rs[4], rs[5]) */
    az_value_array_set_length (va, 4);
    TEST_ASSERT_EQUAL_UINT (1, rs[4]->reference.refcount);
    TEST_ASSERT_EQUAL_UINT (1, rs[5]->reference.refcount);

    /* Transfer moves a reference into the array without adding one (slot 1 holds rs[7]) */
    az_string_ref (rs[0]);
    TEST_ASSERT_EQUAL_UINT (2, rs[0]->reference.refcount);
    az_value_array_transfer_element (va, 1, AZ_IMPL_FROM_TYPE(AZ_TYPE_STRING), (const AZValue *) &rs[0]);
    TEST_ASSERT_EQUAL_UINT (2, rs[0]->reference.refcount);
    TEST_ASSERT_EQUAL_UINT (1, rs[7]->reference.refcount);
    az_value_array_set_element (va, 1, NULL, NULL);
    TEST_ASSERT_EQUAL_UINT (1, rs[0]->reference.refcount);

    /* Deleting the array releases all remaining element references (slots 0..2 hold rs[6..8]) */
    az_instance_delete (AZ_TYPE_VALUE_ARRAY, va);
    for (unsigned int i = 0; i < 9; i++) {
        TEST_ASSERT_EQUAL_UINT (1, rs[i]->reference.refcount);
    }
    for (unsigned int i = 0; i < 9; i++) {
        az_string_unref (rs[i]);
    }

    /*
     * Null admission rule (az_value_fits_type): untyped null is a value only
     * in ANY-typed slots; typed null is block-only
     */
    {
        AZValueArray *i32va = az_value_array_new (AZ_TYPE_INT32, 1);
        TEST_ASSERT (i32va);
        TEST_ASSERT_EQUAL_INT (AZ_NULL_VALUE, az_value_array_set_element (i32va, 0, NULL, NULL));
        TEST_ASSERT_EQUAL_INT (AZ_NULL_VALUE, az_value_array_set_element (i32va, 0, AZ_IMPL_FROM_TYPE(AZ_TYPE_INT32), NULL));
        AZValue64 tv;
        tv.value.int32_v = 5;
        TEST_ASSERT_EQUAL_INT (AZ_NULL_VALUE, az_value_array_transfer_element (i32va, 0, AZ_IMPL_FROM_TYPE(AZ_TYPE_INT32), NULL));
        TEST_ASSERT_EQUAL_INT (AZ_OK, az_value_array_transfer_element (i32va, 0, AZ_IMPL_FROM_TYPE(AZ_TYPE_INT32), &tv.value));
        az_reference_unref ((AZReferenceClass *) AZ_CLASS_FROM_TYPE(AZ_TYPE_VALUE_ARRAY), (AZReference *) i32va);
    }
    {
        /* Typed nulls are admitted for block elements */
        AZValueArray *strva = az_value_array_new (AZ_TYPE_STRING, 1);
        TEST_ASSERT (strva);
        TEST_ASSERT_EQUAL_INT (AZ_OK, az_value_array_set_element (strva, 0, AZ_IMPL_FROM_TYPE(AZ_TYPE_STRING), NULL));
        TEST_ASSERT (strva->values[0].impl == AZ_IMPL_FROM_TYPE(AZ_TYPE_STRING));
        az_reference_unref ((AZReferenceClass *) AZ_CLASS_FROM_TYPE(AZ_TYPE_VALUE_ARRAY), (AZReference *) strva);
    }
}

/* Delegation test helpers: collect the enumerated interface views */
typedef struct {
    unsigned int count;
    unsigned int types[8];
    unsigned int levels[8];
    const AZImplementation *impls[8];
    void *insts[8];
} IfaceList;

static int
collect_iface_cb (const AZImplementation *iface_impl, void *iface_inst, unsigned int if_type, unsigned int level, void *data)
{
    IfaceList *list = (IfaceList *) data;
    if (list->count < 8) {
        list->types[list->count] = if_type;
        list->levels[list->count] = level;
        list->impls[list->count] = iface_impl;
        list->insts[list->count] = iface_inst;
    }
    list->count += 1;
    return AZ_OK;
}

static int
count_prop_cb (const AZPropertyDef *def, unsigned int prop_idx, void *data)
{
    unsigned int *count = (unsigned int *) data;
    *count += 1;
    return AZ_OK;
}

static void
test_delegation (void)
{
    az_init ();

    unsigned int sarr_type = az_static_array_of_get_type (AZ_TYPE_INT32);
    unsigned int ref_type = az_reference_of_get_type (sarr_type);

    /* Type-level: the reference claims the contained type's interfaces */
    TEST_ASSERT (az_type_implements (ref_type, AZ_TYPE_ARRAY));
    TEST_ASSERT (az_type_implements (ref_type, AZ_TYPE_LIST));
    TEST_ASSERT (az_type_implements (ref_type, AZ_TYPE_COLLECTION));
    /* The reference itself declares no interfaces */
    TEST_ASSERT_EQUAL_UINT (0, AZ_CLASS_FROM_TYPE(ref_type)->n_ifaces_self);
    /* Type-level get_interface returns the content's implementation */
    TEST_ASSERT (az_instance_get_interface (AZ_IMPL_FROM_TYPE (ref_type), NULL, AZ_TYPE_ARRAY, NULL) != NULL);

    /* Instance-level: use the delegated List view to drive the contained array */
    AZReferenceOf *ref = az_reference_of_new (sarr_type);
    AZStaticArrayOf *sarr = (AZStaticArrayOf *) az_reference_of_get_instance ((AZReferenceOfClass *) AZ_CLASS_FROM_TYPE (ref_type), ref);
    int32_t values[3] = { 17, 23, 42 };
    sarr->array.values = values;
    sarr->array.size = 3;

    void *list_inst = NULL;
    const AZImplementation *list_impl = az_instance_get_interface (AZ_IMPL_FROM_TYPE (ref_type), ref, AZ_TYPE_LIST, &list_inst);
    TEST_ASSERT (list_impl != NULL);
    TEST_ASSERT (list_inst != NULL);
    /* The list view resolves to the contained array and reads through it */
    TEST_ASSERT_EQUAL_UINT64 (3, az_collection_get_size ((const AZCollectionImplementation *) list_impl, (AZCollection *) list_inst));
    for (unsigned int i = 0; i < 3; i++) {
        const AZImplementation *elem_impl;
        AZValue val;
        elem_impl = az_list_get_element ((const AZListImplementation *) list_impl, list_inst, i, &val, sizeof (val));
        TEST_ASSERT (elem_impl == AZ_IMPL_FROM_TYPE(AZ_TYPE_INT32));
        TEST_ASSERT_EQUAL_INT32 (values[i], val.int32_v);
    }

    /* Interface enumeration through the reference: Array(0), then List(1), Collection(2) */
    IfaceList ifaces = { 0 };
    TEST_ASSERT_EQUAL_UINT (AZ_OK, az_foreach_interface (0, AZ_IMPL_FROM_TYPE (ref_type), ref, collect_iface_cb, &ifaces));
    TEST_ASSERT_EQUAL_UINT (3, ifaces.count);
    TEST_ASSERT (ifaces.types[0] == AZ_TYPE_ARRAY && ifaces.levels[0] == 0);
    TEST_ASSERT (ifaces.types[1] == AZ_TYPE_LIST && ifaces.levels[1] == 1);
    TEST_ASSERT (ifaces.types[2] == AZ_TYPE_COLLECTION && ifaces.levels[2] == 2);
    /* The enumerated List view is the same location get_interface returns */
    TEST_ASSERT (ifaces.insts[1] == list_inst);

    /* Property enumeration runs through the delegate (any-class props come from the content) */
    unsigned int n_props = 0;
    TEST_ASSERT_EQUAL_UINT (AZ_OK, az_foreach_property (0, AZ_IMPL_FROM_TYPE (ref_type), ref, count_prop_cb, &n_props));
    TEST_ASSERT (n_props > 0);

    az_instance_delete (ref_type, ref);

    /* Value types only: blocks and references carry their own lifecycle and
     * need an initialization path with arbitrary arguments, so they are not
     * wrapped */
    TEST_ASSERT_EQUAL_UINT (0, az_reference_of_get_type (AZ_TYPE_STRING));
    TEST_ASSERT_EQUAL_UINT (0, az_reference_of_get_type (AZ_TYPE_ARRAY_LIST));
    TEST_ASSERT_EQUAL_UINT (0, az_reference_of_get_type (AZ_TYPE_HASH_MAP));
}
