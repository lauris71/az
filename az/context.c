#define __AZ_CONTEXT_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2026
*/

#include <stdlib.h>
#include <assert.h>

#include <az/context.h>
#include <az/string.h>

#ifdef __cplusplus
extern "C" {
#endif

ARIKKEI_THREAD_LOCAL AZContext *az_context = NULL;

void
az_exception_set(AZException *exc, unsigned int type, uint64_t category, const uint8_t *msg)
{
    arikkei_return_if_fail(category != 0);
    exc->level = AZ_EXCEPTION_LEVEL;
    exc->type = type;
    exc->mask = category;
    if (exc->msg) az_string_unref(exc->msg);
    if (msg) {
        exc->msg = az_string_new(msg);
    } else {
        exc->msg = NULL;
    }
}

void
az_exception_clear(AZException *exc)
{
    if (exc->msg) {
        az_string_unref(exc->msg);
        exc->msg = NULL;
    }
    exc->level = 0;
    exc->type = 0;
    exc->mask = 0;
}

static uint64_t exc_categories[] = {
    0,
    AZ_EXCEPTION_CATEGORY_SYSTEM,
    AZ_EXCEPTION_CATEGORY_SYSTEM,
    AZ_EXCEPTION_CATEGORY_RUNTIME,
    AZ_EXCEPTION_CATEGORY_RUNTIME,
    AZ_EXCEPTION_CATEGORY_RUNTIME,
    AZ_EXCEPTION_CATEGORY_RUNTIME,
    AZ_EXCEPTION_CATEGORY_RUNTIME,
    AZ_EXCEPTION_CATEGORY_RUNTIME,
    AZ_EXCEPTION_CATEGORY_RUNTIME,
    AZ_EXCEPTION_CATEGORY_RUNTIME,
    AZ_EXCEPTION_CATEGORY_IO
};

static_assert(sizeof(exc_categories) / sizeof(exc_categories[0]) == AZ_NUM_EXCEPTIONS, "Exception category names out of sync with categories");

uint64_t
az_get_exception_category(unsigned int type)
{
    if (type < sizeof(exc_categories)/sizeof(exc_categories[0])) {
        return exc_categories[type];
    }
    return 0;
}

unsigned int
az_get_exception_from_result (int result)
{
    if (result >= 0) return AZ_EXCEPTION_NONE;
    switch (result) {
    case AZ_OUT_OF_MEMORY: return AZ_EXCEPTION_OUT_OF_MEMORY;
    case AZ_NULL_DESTINATION:
    case AZ_NULL_VALUE: return AZ_EXCEPTION_NULL_DEREFERENCE;
    case AZ_INVALID_TYPE: return AZ_EXCEPTION_INVALID_TYPE;
    case AZ_INVALID_VALUE:
    case AZ_CONVERSION_FAILED: return AZ_EXCEPTION_INVALID_VALUE;
    case AZ_OUT_OF_BOUNDS: return AZ_EXCEPTION_OUT_OF_BOUNDS;
    case AZ_NOT_FOUND:
    case AZ_NO_SUCH_PROPERTY: return AZ_EXCEPTION_NOT_FOUND;
    case AZ_VALUE_NOT_READABLE:
    case AZ_VALUE_NOT_WRITABLE:
    case AZ_VALUE_IS_FINAL: return AZ_EXCEPTION_INVALID_ACCESS;
    case AZ_NOT_IMPLEMENTED: return AZ_EXCEPTION_NOT_SUPPORTED;
    case AZ_IO_ERROR:
    case AZ_INSUFFICIENT_SPACE: return AZ_EXCEPTION_IO_ERROR;
    case AZ_SIGNATURE_MISMATCH: return AZ_EXCEPTION_SIGNATURE_MISMATCH;
    case AZ_NON_COMPARABLE:
    case AZ_INTERNAL_INCONSISTENCY:
    default: return AZ_EXCEPTION_SYSTEM;
    }
}

#ifdef __cplusplus
};
#endif

