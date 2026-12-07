/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2026
*/

#include <string.h>

#include "unity/unity.h"

#include <az/az.h>
#include <az/context.h>

void
test_context (void)
{
	/* Success and positive tokens are not exceptions */
	TEST_ASSERT_EQUAL_UINT (AZ_EXCEPTION_NONE, az_get_exception_from_result (AZ_OK));
	TEST_ASSERT_EQUAL_UINT (AZ_EXCEPTION_NONE, az_get_exception_from_result (AZ_ITERATION_STOP));
	/* Collated mapping - see AZExceptionType docs */
	TEST_ASSERT_EQUAL_UINT (AZ_EXCEPTION_OUT_OF_MEMORY, az_get_exception_from_result (AZ_OUT_OF_MEMORY));
	TEST_ASSERT_EQUAL_UINT (AZ_EXCEPTION_NULL_DEREFERENCE, az_get_exception_from_result (AZ_NULL_DESTINATION));
	TEST_ASSERT_EQUAL_UINT (AZ_EXCEPTION_NULL_DEREFERENCE, az_get_exception_from_result (AZ_NULL_VALUE));
	TEST_ASSERT_EQUAL_UINT (AZ_EXCEPTION_INVALID_TYPE, az_get_exception_from_result (AZ_INVALID_TYPE));
	TEST_ASSERT_EQUAL_UINT (AZ_EXCEPTION_INVALID_VALUE, az_get_exception_from_result (AZ_INVALID_VALUE));
	TEST_ASSERT_EQUAL_UINT (AZ_EXCEPTION_INVALID_VALUE, az_get_exception_from_result (AZ_CONVERSION_FAILED));
	TEST_ASSERT_EQUAL_UINT (AZ_EXCEPTION_OUT_OF_BOUNDS, az_get_exception_from_result (AZ_OUT_OF_BOUNDS));
	TEST_ASSERT_EQUAL_UINT (AZ_EXCEPTION_NOT_FOUND, az_get_exception_from_result (AZ_NOT_FOUND));
	TEST_ASSERT_EQUAL_UINT (AZ_EXCEPTION_NOT_FOUND, az_get_exception_from_result (AZ_NO_SUCH_PROPERTY));
	TEST_ASSERT_EQUAL_UINT (AZ_EXCEPTION_INVALID_ACCESS, az_get_exception_from_result (AZ_VALUE_NOT_READABLE));
	TEST_ASSERT_EQUAL_UINT (AZ_EXCEPTION_INVALID_ACCESS, az_get_exception_from_result (AZ_VALUE_NOT_WRITABLE));
	TEST_ASSERT_EQUAL_UINT (AZ_EXCEPTION_INVALID_ACCESS, az_get_exception_from_result (AZ_VALUE_IS_FINAL));
	TEST_ASSERT_EQUAL_UINT (AZ_EXCEPTION_NOT_SUPPORTED, az_get_exception_from_result (AZ_NOT_IMPLEMENTED));
	TEST_ASSERT_EQUAL_UINT (AZ_EXCEPTION_IO_ERROR, az_get_exception_from_result (AZ_IO_ERROR));
	TEST_ASSERT_EQUAL_UINT (AZ_EXCEPTION_IO_ERROR, az_get_exception_from_result (AZ_INSUFFICIENT_SPACE));
	TEST_ASSERT_EQUAL_UINT (AZ_EXCEPTION_SIGNATURE_MISMATCH, az_get_exception_from_result (AZ_SIGNATURE_MISMATCH));
	TEST_ASSERT_EQUAL_UINT (AZ_EXCEPTION_SYSTEM, az_get_exception_from_result (AZ_INTERNAL_INCONSISTENCY));
	TEST_ASSERT_EQUAL_UINT (AZ_EXCEPTION_SYSTEM, az_get_exception_from_result (-123456));
	/* Every exception has a category */
	for (unsigned int i = 1; i < AZ_NUM_EXCEPTIONS; i++) {
		TEST_ASSERT_NOT_EQUAL (0, az_get_exception_category (i));
	}
	TEST_ASSERT_EQUAL_UINT64 (AZ_EXCEPTION_CATEGORY_SYSTEM, az_get_exception_category (AZ_EXCEPTION_SYSTEM));
	TEST_ASSERT_EQUAL_UINT64 (AZ_EXCEPTION_CATEGORY_IO, az_get_exception_category (AZ_EXCEPTION_IO_ERROR));
}
