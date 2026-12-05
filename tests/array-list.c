#define __AZ_ARRAY_LIST_TEST_C__

#include <inttypes.h>
#include <string.h>

#include <az/instance.h>
#include <az/extend.h>
#include <az/base.h>
#include <az/collections/array-list.h>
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
}
