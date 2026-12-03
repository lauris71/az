#ifndef __TEST_TYPES_H__
#define __TEST_TYPES_H__

#include <stdint.h>
#include <az/object.h>

#define TEST_TYPE_STRUCT(n) test_struct_get_type(n)
#define TEST_TYPE_OBJECT test_object_get_type()

unsigned int test_struct_get_type(unsigned int size);

typedef struct _TestObject TestObject;
struct _TestObject {
    AZObject object;
    uint64_t tag;
};

unsigned int test_object_get_type(void);

static inline TestObject *
test_object_new(unsigned int tag) {
    TestObject *obj = (TestObject *) az_object_new(test_object_get_type());
    obj->tag = tag;
    return obj;
}

#endif
