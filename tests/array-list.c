#define __AZ_ARRAY_LIST_TEST_C__

#include <inttypes.h>
#include <string.h>

#include <az/instance.h>
#include <az/properties.h>
#include <az/string.h>
#include <az/extend.h>
#include <az/base.h>
#include <az/collections/array-list.h>
#include <az/function.h>
#include <az/signature.h>
#include <az/value.h>
#include <az/boxed-value.h>

#include "unity/unity.h"

static void
verify_list(AZArrayList *alist, const unsigned int idx[], const unsigned int types[])
{
    void *coll_inst;
    const AZCollectionImplementation *coll_impl = (AZCollectionImplementation *) az_instance_get_interface((AZImplementation *) AZArrayListKlass, alist, AZ_TYPE_COLLECTION, &coll_inst);
    TEST_ASSERT(coll_impl == &AZArrayListKlass->list_impl.collection_impl);
    TEST_ASSERT(coll_inst == alist);
    unsigned int size = az_collection_get_size(coll_impl, coll_inst);
    TEST_ASSERT(size == alist->size);
    for (unsigned int i = 0; i < size; i++) {
        uint8_t buf[256];
        memset(buf, (char) idx[i], 256);
        AZClass *klass = AZ_CLASS_FROM_TYPE(types[idx[i]]);
        AZValue val;
        const AZImplementation *impl = az_list_get_element(&AZArrayListKlass->list_impl, alist, i, &val, 16);
        if (klass->instance_size <= 16) {
            TEST_ASSERT(impl == &klass->impl);
            if (!klass->instance_size) continue;
            TEST_ASSERT(az_value_is_identical(&klass->impl, &val, &klass->impl, (const AZValue *) buf));
        } else {
            TEST_ASSERT(impl == &AZBoxedValueKlass.klass.impl);
            AZBoxedValue *boxed = (AZBoxedValue *) val.block;
            TEST_ASSERT(boxed->klass == klass);
            TEST_ASSERT(az_value_is_identical(&boxed->klass->impl, &boxed->val, &boxed->klass->impl, (const AZValue *) buf));
        }
    }
}

static void
print_list(AZArrayList *alist, FILE *ofs)
{
    fprintf(stdout, "List [entry_size=%d length=%" PRIu64 "]:", alist->entry_size, alist->size);
    for (unsigned int i = 0; i < alist->size; i++) {
        const AZImplementation *impl = az_array_list_elem_impl(alist, i);
        fprintf (stdout, " %d", (impl) ? AZ_IMPL_TYPE(impl) : 0);
    }
    fprintf(stdout, "\n");
}

static AZArrayList *
new_list(unsigned int el_type, unsigned int elem_size)
{
    AZArrayList *alist = az_array_list_new(el_type, elem_size);
    TEST_ASSERT_NOT_NULL(alist);
    return alist;
}

/* The null admission rule (az_value_fits_type): untyped null (impl == NULL)
 * is a value only in ANY-typed slots; typed null (impl != NULL, inst == NULL)
 * is block-only */
static void
test_null_admission(void)
{
    AZArrayList *any_list = az_array_list_new(AZ_TYPE_ANY, 0);
    TEST_ASSERT_NOT_NULL(any_list);
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_array_list_append(any_list, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_array_list_insert(any_list, 0, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_array_list_set_element(any_list, 0, NULL, NULL));
    TEST_ASSERT_EQUAL_UINT(2, any_list->size);
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_array_list_remove(any_list, 0));
    az_array_list_unref(any_list);

    AZArrayList *i32_list = az_array_list_new(AZ_TYPE_INT32, 0);
    TEST_ASSERT_NOT_NULL(i32_list);
    TEST_ASSERT_EQUAL_INT(AZ_NULL_VALUE, az_array_list_append(i32_list, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(AZ_NULL_VALUE, az_array_list_append(i32_list, &AZInt32Klass.impl, NULL));
    /* Typed null is admitted for block elements */
    AZArrayList *str_list = az_array_list_new(AZ_TYPE_STRING, 0);
    TEST_ASSERT_NOT_NULL(str_list);
    TEST_ASSERT_EQUAL_INT(AZ_OK, az_array_list_append(str_list, AZ_IMPL_FROM_TYPE(AZ_TYPE_STRING), NULL));
    az_array_list_unref(str_list);
    az_array_list_unref(i32_list);
}

static void
test_specialized_new(void)
{
	/* Hidden-receiver constructors (Phase 4.5 + _self): the slots declare
	 * (type) and (type, initial_size); the fetch presents the call shapes
	 * and the adapter prepends the query typecode at invoke */
	uint32_t alist_si = az_signature_get_type (az_array_list_get_type (), 0, 1, (const uint32_t[]) { AZ_TYPE_INT32 });
	const AZImplementation *bimpl;
	AZValue bval;
	/* new(initial_size): the initial allocated size, no elements */
	uint32_t call_sig = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 2, (const uint32_t[]) { alist_si, AZ_TYPE_INT64 });
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_get_function_by_key (alist_si, AZ_IMPL_FROM_TYPE (az_array_list_get_type ()), NULL,
		(const uint8_t *) "new", call_sig, &bimpl, &bval, sizeof (bval)));
	const AZImplementation *vimpl;
	void *vinst = az_value_get_inst (bimpl, &bval, &vimpl);
	AZFunctionInstance *fn_inst = NULL;
	const AZFunctionImplementation *fn = (const AZFunctionImplementation *) az_instance_get_interface (vimpl, vinst, AZ_TYPE_FUNCTION, (void **) &fn_inst);
	TEST_ASSERT_NOT_NULL (fn);
	TEST_ASSERT_EQUAL_UINT (call_sig, az_function_get_signature (fn, fn_inst)->sig_type);
	AZStoreElement args[1] = { { .impl = AZ_IMPL_FROM_TYPE (AZ_TYPE_INT64), .int64_v = 12 } };
	AZValue data[1] = { 0 };
	AZValue ret;
	const AZImplementation *ret_impl = NULL;
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (fn, fn_inst, 1, args, data, &ret_impl, &ret, sizeof (ret), NULL));
	TEST_ASSERT_EQUAL_PTR (AZ_IMPL_FROM_TYPE (az_array_list_get_type ()), ret_impl);
	AZArrayList *alist = (AZArrayList *) ret.reference;
	TEST_ASSERT_EQUAL_UINT (0, alist->size);
	TEST_ASSERT_TRUE (alist->allocated_size >= 12);
	TEST_ASSERT_EQUAL_UINT (AZ_TYPE_INT32, az_collection_get_element_type (&AZArrayListKlass->list_impl.collection_impl, (AZCollection *) alist));
	/* The constructed instance resolves its parameterized interface views
	 * (the azo assignment path views the result as list<E>) */
	{
		unsigned int list_si = az_signature_get_type (AZ_TYPE_LIST, 0, 1, (const uint32_t[]) { AZ_TYPE_INT32 });
		void *linst = NULL;
		const AZImplementation *limpl = az_instance_get_interface (AZ_IMPL_FROM_TYPE (az_array_list_get_type ()), alist, list_si, &linst);
		TEST_ASSERT_NOT_NULL (limpl);
		TEST_ASSERT_EQUAL_PTR ((void *) &AZArrayListKlass->list_impl, (void *) limpl);
		TEST_ASSERT_EQUAL_PTR ((void *) alist, linst);
		/* Plain targets keep resolving */
		linst = NULL;
		limpl = az_instance_get_interface (AZ_IMPL_FROM_TYPE (az_array_list_get_type ()), alist, AZ_TYPE_LIST, &linst);
		TEST_ASSERT_NOT_NULL (limpl);
		TEST_ASSERT_EQUAL_PTR ((void *) &AZArrayListKlass->list_impl, (void *) limpl);
	}
	az_array_list_unref (alist);
	/* new(): empty, reserves nothing - the same handler, one argument less */
	uint32_t empty_sig = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 1, (const uint32_t[]) { alist_si });
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_get_function_by_key (alist_si, AZ_IMPL_FROM_TYPE (az_array_list_get_type ()), NULL,
		(const uint8_t *) "new", empty_sig, &bimpl, &bval, sizeof (bval)));
	vinst = az_value_get_inst (bimpl, &bval, &vimpl);
	fn = (const AZFunctionImplementation *) az_instance_get_interface (vimpl, vinst, AZ_TYPE_FUNCTION, (void **) &fn_inst);
	TEST_ASSERT_NOT_NULL (fn);
	TEST_ASSERT_EQUAL_UINT (empty_sig, az_function_get_signature (fn, fn_inst)->sig_type);
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (fn, fn_inst, 0, NULL, data, &ret_impl, &ret, sizeof (ret), NULL));
	alist = (AZArrayList *) ret.reference;
	TEST_ASSERT_EQUAL_UINT (0, alist->size);
	TEST_ASSERT_EQUAL_UINT (0, alist->allocated_size);
	az_array_list_unref (alist);
	/* A wrong call shape does not resolve */
	uint32_t bad_sig = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 2, (const uint32_t[]) { alist_si, AZ_TYPE_STRING });
	TEST_ASSERT_TRUE (az_get_function_by_key (alist_si, AZ_IMPL_FROM_TYPE (az_array_list_get_type ()), NULL,
		(const uint8_t *) "new", bad_sig, &bimpl, &bval, sizeof (bval)) < 0);
	/* lookup_function + get_property_by_id present the same adapter as
	 * get_function_by_key (the fetch is the single presentation point) */
	{
		AZString *key = az_string_new ((const uint8_t *) "new");
		unsigned int def_type;
		const AZImplementation *def_impl;
		void *def_inst;
		int idx = az_lookup_function (alist_si, AZ_IMPL_FROM_TYPE (az_array_list_get_type ()), NULL, key, call_sig, &def_type, &def_impl, &def_inst);
		az_string_unref (key);
		TEST_ASSERT_TRUE (idx >= 0);
		AZValue fval;
		const AZImplementation *fimpl;
		TEST_ASSERT_EQUAL_INT (AZ_OK, az_get_property_by_id (alist_si, def_type, def_impl, def_inst, idx, &fimpl, &fval, sizeof (fval)));
		const AZImplementation *dvimpl;
		void *dvinst = az_value_get_inst (fimpl, &fval, &dvimpl);
		AZFunctionInstance *dfn_inst = NULL;
		const AZFunctionImplementation *dfn = (const AZFunctionImplementation *) az_instance_get_interface (dvimpl, dvinst, AZ_TYPE_FUNCTION, (void **) &dfn_inst);
		TEST_ASSERT_NOT_NULL (dfn);
		TEST_ASSERT_EQUAL_UINT (call_sig, az_function_get_signature (dfn, dfn_inst)->sig_type);
		AZStoreElement dargs[1] = { { .impl = AZ_IMPL_FROM_TYPE (AZ_TYPE_INT64), .int64_v = 4 } };
		AZValue ddata[1] = { 0 };
		AZValue dret;
		const AZImplementation *dret_impl = NULL;
		TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (dfn, dfn_inst, 1, dargs, ddata, &dret_impl, &dret, sizeof (dret), NULL));
		AZArrayList *dalist = (AZArrayList *) dret.reference;
		TEST_ASSERT_EQUAL_UINT (0, dalist->size);
		TEST_ASSERT_EQUAL_UINT (AZ_TYPE_INT32, dalist->elem_type);
		az_array_list_unref (dalist);
	}
}

/* Fetch a method slot of array-list<int32>: the call shape carries 'this' as
 * the first argument (the established receiver-as-arg-0 convention) */
static const AZFunctionImplementation *
fetch_method (AZFunctionInstance **fn_inst, AZValue *bval, uint32_t alist_si, const char *key, uint32_t call_sig)
{
	const AZImplementation *bimpl;
	if (az_get_function_by_key (alist_si, AZ_IMPL_FROM_TYPE (az_array_list_get_type ()), NULL,
		(const uint8_t *) key, call_sig, &bimpl, bval, sizeof (*bval)) != AZ_OK) return NULL;
	const AZImplementation *vimpl;
	void *vinst = az_value_get_inst (bimpl, bval, &vimpl);
	return (const AZFunctionImplementation *) az_instance_get_interface (vimpl, vinst, AZ_TYPE_FUNCTION, (void **) fn_inst);
}

static void
test_methods(void)
{
	uint32_t alist_si = az_signature_get_type (az_array_list_get_type (), 0, 1, (const uint32_t[]) { AZ_TYPE_INT32 });
	unsigned int atype = az_array_list_get_type ();
	/* insert : (this, int64, int32) -> void; get : (this, int64) -> int32 */
	uint32_t insert_sig = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 4, (const uint32_t[]) { AZ_TYPE_NONE, atype, AZ_TYPE_INT64, AZ_TYPE_INT32 });
	uint32_t get_sig = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 3, (const uint32_t[]) { AZ_TYPE_INT32, atype, AZ_TYPE_INT64 });
	uint32_t set_sig = insert_sig;
	uint32_t remove_sig = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 3, (const uint32_t[]) { AZ_TYPE_NONE, atype, AZ_TYPE_INT64 });
	/* Each fetched value is its own function instance - keep them apart */
	AZValue insert_val, set_val, get_val, remove_val;
	AZFunctionInstance *insert_inst = NULL, *set_inst = NULL, *get_inst = NULL, *remove_inst = NULL;
	const AZFunctionImplementation *insert_fn = fetch_method (&insert_inst, &insert_val, alist_si, "insert", insert_sig);
	TEST_ASSERT_NOT_NULL (insert_fn);
	const AZFunctionImplementation *set_fn = fetch_method (&set_inst, &set_val, alist_si, "set", set_sig);
	TEST_ASSERT_NOT_NULL (set_fn);
	const AZFunctionImplementation *get_fn = fetch_method (&get_inst, &get_val, alist_si, "get", get_sig);
	TEST_ASSERT_NOT_NULL (get_fn);
	const AZFunctionImplementation *remove_fn = fetch_method (&remove_inst, &remove_val, alist_si, "remove", remove_sig);
	TEST_ASSERT_NOT_NULL (remove_fn);
	AZArrayList *alist = az_array_list_new (AZ_TYPE_INT32, 0);
	TEST_ASSERT_NOT_NULL (alist);
	AZStoreElement args[3] = {
		{ .impl = AZ_IMPL_FROM_TYPE (atype), .block = alist },
		{ .impl = AZ_IMPL_FROM_TYPE (AZ_TYPE_INT64), .int64_v = 0 },
		{ .impl = AZ_IMPL_FROM_TYPE (AZ_TYPE_INT32), .int32_v = 42 },
	};
	AZValue data[3] = { 0 };
	AZValue ret;
	const AZImplementation *ret_impl = NULL;
	/* insert(pos, value) */
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (insert_fn, insert_inst, 3, args, data, &ret_impl, &ret, sizeof (ret), NULL));
	args[2].int32_v = 43;
	args[1].int64_v = 1;
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (insert_fn, insert_inst, 3, args, data, &ret_impl, &ret, sizeof (ret), NULL));
	TEST_ASSERT_EQUAL_UINT (2, alist->size);
	/* get(index) */
	args[1].int64_v = 0;
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (get_fn, get_inst, 2, args, data, &ret_impl, &ret, sizeof (ret), NULL));
	TEST_ASSERT_EQUAL_INT (42, ret.int32_v);
	args[1].int64_v = 1;
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (get_fn, get_inst, 2, args, data, &ret_impl, &ret, sizeof (ret), NULL));
	TEST_ASSERT_EQUAL_INT (43, ret.int32_v);
	/* set(pos, value) */
	args[1].int64_v = 1;
	args[2].int32_v = 7;
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (set_fn, set_inst, 3, args, data, &ret_impl, &ret, sizeof (ret), NULL));
	args[1].int64_v = 1;
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (get_fn, get_inst, 2, args, data, &ret_impl, &ret, sizeof (ret), NULL));
	TEST_ASSERT_EQUAL_INT (7, ret.int32_v);
	/* out of bounds */
	args[1].int64_v = 5;
	TEST_ASSERT_EQUAL_INT (AZ_OUT_OF_BOUNDS, az_function_invoke (get_fn, get_inst, 2, args, data, &ret_impl, &ret, sizeof (ret), NULL));
	/* remove(index) */
	args[1].int64_v = 0;
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (remove_fn, remove_inst, 2, args, data, &ret_impl, &ret, sizeof (ret), NULL));
	TEST_ASSERT_EQUAL_UINT (1, alist->size);
	args[1].int64_v = 0;
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (get_fn, get_inst, 2, args, data, &ret_impl, &ret, sizeof (ret), NULL));
	TEST_ASSERT_EQUAL_INT (7, ret.int32_v);
	/* contains : (this, int32) -> bool - specialized to the element type */
	uint32_t contains_sig = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 3, (const uint32_t[]) { AZ_TYPE_BOOLEAN, atype, AZ_TYPE_INT32 });
	AZValue contains_val;
	AZFunctionInstance *contains_inst = NULL;
	const AZFunctionImplementation *contains_fn = fetch_method (&contains_inst, &contains_val, alist_si, "contains", contains_sig);
	TEST_ASSERT_NOT_NULL (contains_fn);
	AZStoreElement cargs[2] = {
		{ .impl = AZ_IMPL_FROM_TYPE (atype), .block = alist },
		{ .impl = AZ_IMPL_FROM_TYPE (AZ_TYPE_INT32), .int32_v = 7 },
	};
	AZValue cdata[2] = { 0 };
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (contains_fn, contains_inst, 2, cargs, cdata, &ret_impl, &ret, sizeof (ret), NULL));
	TEST_ASSERT_TRUE (ret.boolean_v);
	cargs[1].int32_v = 42;
	TEST_ASSERT_EQUAL_INT (AZ_OK, az_function_invoke (contains_fn, contains_inst, 2, cargs, cdata, &ret_impl, &ret, sizeof (ret), NULL));
	TEST_ASSERT_FALSE (ret.boolean_v);
	/* Strict call boundary: a non-convertible argument type does not match
	 * (numeric widening follows the standard call conversion policy) */
	uint32_t wrong_sig = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 3, (const uint32_t[]) { AZ_TYPE_BOOLEAN, atype, AZ_TYPE_STRING });
	AZValue wrong_val;
	AZFunctionInstance *wrong_inst = NULL;
	TEST_ASSERT_NULL (fetch_method (&wrong_inst, &wrong_val, alist_si, "contains", wrong_sig));
	az_array_list_unref (alist);
}

void
test_array_list()
{
    unsigned int types[10];
    az_init();
    for (unsigned int i = 0; i < 10; i++) {
        unsigned int instance_size = 4 * i;
        uint8_t name[32];
        snprintf((char *) name, 32, "struct_%d", instance_size);
        AZClass *klass = az_register_type(&types[i], name, AZ_TYPE_STRUCT, sizeof(AZClass), instance_size, AZ_FLAG_FINAL, 0, 0, NULL, NULL, NULL);
        TEST_ASSERT(klass->instance_size == instance_size);
    }
    /* Entry layout: uint32 is final and needs at most 8-byte alignment, so the
     * compact 24-byte entry applies (impl at 0, value at 8) */
    {
        AZArrayList *ulist = new_list(AZ_TYPE_UINT32, 16);
        TEST_ASSERT_EQUAL_UINT32(8, ulist->entry_offset);
        TEST_ASSERT_EQUAL_UINT32(24, ulist->entry_size);
        az_array_list_unref(ulist);
    }
    /* Any is non-final - subtypes may need 16-byte alignment */
    {
        AZArrayList *alist = new_list(AZ_TYPE_ANY, 16);
        TEST_ASSERT_EQUAL_UINT32(16, alist->entry_offset);
        TEST_ASSERT_EQUAL_UINT32(32, alist->entry_size);
        az_array_list_unref(alist);
    }
    AZArrayList *alist = new_list(AZ_TYPE_ANY, 16);
    for (unsigned int i = 0; i < 10; i++) {
        uint32_t inst = i;
        TEST_ASSERT_EQUAL_INT(AZ_OK, az_array_list_append(alist, &AZUint32Klass.impl, &inst));
    }
    for (unsigned int i = 0; i < 10; i++) {
        AZValue val;
        const AZImplementation *impl = az_list_get_element(&AZArrayListKlass->list_impl, alist, i, &val, 16);
        TEST_ASSERT(impl == &AZUint32Klass.impl);
        TEST_ASSERT(val.uint32_v == i);
        /* Raw element accessors */
        TEST_ASSERT(az_array_list_elem_impl(alist, i) == &AZUint32Klass.impl);
        TEST_ASSERT(*(const uint32_t *) az_array_list_elem_inst(alist, i) == i);
    }
    uint8_t buf[256] = {0};
    /* Try lists with element size 16...64 */
    for (unsigned int s = 16; s <= 64; s = s << 1) {
        /* Create new list with element size s */
        alist = new_list(AZ_TYPE_ANY, s);
        /* Fill it with objects 0..9 */
        for (unsigned int i = 0; i < 10; i++) {
            memset(buf, (char) i, 256);
            TEST_ASSERT_EQUAL_INT(AZ_OK, az_array_list_append(alist, AZ_IMPL_FROM_TYPE(types[i]), &buf));
        }
        //print_list(alist, stdout);
        /* Verify */
        unsigned int *idx = (unsigned int[]) {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
        verify_list(alist, idx, types);
        /* Insert 9..0 into position 5 */
        for (unsigned int i = 0; i < 10; i++) {
            memset(buf, (char) i, 256);
            TEST_ASSERT_EQUAL_INT(AZ_OK, az_array_list_insert(alist, 5, AZ_IMPL_FROM_TYPE(types[i]), &buf));
        }
        //print_list(alist, stdout);
        /* Verify */
        idx = (unsigned int[]) {0, 1, 2, 3, 4, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 5, 6, 7, 8, 9};
        verify_list(alist, idx, types);
        /* Delete positions 1,3,5...*/
        for (unsigned int i = 0; i < 10; i++) {
            TEST_ASSERT_EQUAL_INT(AZ_OK, az_array_list_remove(alist, i + 1));
        }
        //print_list(alist, stdout);
        idx = (unsigned int[]) {0, 2, 4, 8, 6, 4, 2, 0, 6, 8};
        verify_list(alist, idx, types);
        /* Replace */
        for (unsigned int i = 0; i < 10; i++) {
            memset(buf, (char) (9 - i), 256);
            TEST_ASSERT_EQUAL_INT(AZ_OK, az_array_list_set_element(alist, i, AZ_IMPL_FROM_TYPE(types[9 - i]), &buf));
        }
        //print_list(alist, stdout);
        idx = (unsigned int[]) {9, 8, 7, 6, 5, 4, 3, 2, 1, 0};
        verify_list(alist, idx, types);
        az_array_list_unref(alist);
    }
    test_null_admission();
    test_specialized_new();
    test_methods();
}
