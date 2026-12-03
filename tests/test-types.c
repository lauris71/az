#define __TEST_TYPES_C__

#include <stdio.h>
#include <stdlib.h>

#include <arikkei/arikkei-utils.h>
#include <az/extend.h>

#include "test-types.h"

static unsigned int test_structs[256] = {0};

static void test_struct_init(AZClass *klass, uint8_t *ptr);

unsigned int
test_struct_get_type(unsigned int size)
{
    arikkei_return_val_if_fail((size > 0) && (size < 256), 0);
    if (!test_structs[size]) {
        char name[32];
        snprintf(name, 32, "struct-%u", size);
        az_register_type(&test_structs[size], (const uint8_t *) name, AZ_TYPE_STRUCT, sizeof(AZClass), size, 0, 0, 0,
        NULL,
        (void (*) (const AZImplementation *, void *)) test_struct_init,
        NULL);
    }
    return test_structs[size];
}

static void
test_struct_init(AZClass *klass, uint8_t *ptr)
{
    for (unsigned int i = 0; i < klass->instance_size; i++) {
        ptr[i] = rand() & 0xff;
    }
}

unsigned int
test_object_get_type(void)
{
    static unsigned int type = 0;
    if (!type) {
        az_register_type(&type, (const uint8_t *) "TestObject", AZ_TYPE_OBJECT, sizeof(AZObjectClass), sizeof(TestObject), 0, 0, 0,
        NULL,
        NULL,
        NULL);
    }
    return type;
}
