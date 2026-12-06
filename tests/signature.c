#define __AZ_SIGNATURE_TEST_C__

/*
 * Test function signature semantics (pure and varargs).
 */

#include <az/types.h>
#include <az/convert.h>
#include <az/signature.h>
#include <az/function.h>
#include <az/field.h>

#include "unity/unity.h"

void test_signature(void)
{
    az_init();

    /* Fixed signatures (regression) */
    const AZFunctionSignature *void_f = az_function_signature_new_va (0, AZ_TYPE_NONE, 0);
    const AZFunctionSignature *void_ii = az_function_signature_new_va (0, AZ_TYPE_NONE, 2, AZ_TYPE_INT32, AZ_TYPE_INT32);
    const AZFunctionSignature *void_ia = az_function_signature_new_va (0, AZ_TYPE_NONE, 2, AZ_TYPE_INT32, AZ_TYPE_ANY);
    const AZFunctionSignature *void_ai = az_function_signature_new_va (0, AZ_TYPE_NONE, 2, AZ_TYPE_ANY, AZ_TYPE_INT32);
    const AZFunctionSignature *ret_ii = az_function_signature_new_va (0, AZ_TYPE_INT32, 2, AZ_TYPE_INT32, AZ_TYPE_INT32);
    /* Pure */
    const AZFunctionSignature *pure_ii = az_function_signature_new_va (AZ_SIGNATURE_FLAG_PURE, AZ_TYPE_NONE, 2, AZ_TYPE_INT32, AZ_TYPE_INT32);
    /* Varargs (last declared argument is the tail type) */
    const AZFunctionSignature *va_only_i = az_function_signature_new_va (AZ_SIGNATURE_FLAG_VA_ARGS, AZ_TYPE_NONE, 1, AZ_TYPE_INT32);
    const AZFunctionSignature *va_only_a = az_function_signature_new_va (AZ_SIGNATURE_FLAG_VA_ARGS, AZ_TYPE_NONE, 1, AZ_TYPE_ANY);
    const AZFunctionSignature *va_ii = az_function_signature_new_va (AZ_SIGNATURE_FLAG_VA_ARGS, AZ_TYPE_NONE, 2, AZ_TYPE_INT32, AZ_TYPE_INT32);
    const AZFunctionSignature *va_ia = az_function_signature_new_va (AZ_SIGNATURE_FLAG_VA_ARGS, AZ_TYPE_NONE, 2, AZ_TYPE_INT32, AZ_TYPE_ANY);
    const AZFunctionSignature *va_ai = az_function_signature_new_va (AZ_SIGNATURE_FLAG_VA_ARGS, AZ_TYPE_NONE, 2, AZ_TYPE_ANY, AZ_TYPE_INT32);
    const AZFunctionSignature *pure_va_i = az_function_signature_new_va (AZ_SIGNATURE_FLAG_PURE | AZ_SIGNATURE_FLAG_VA_ARGS, AZ_TYPE_NONE, 1, AZ_TYPE_INT32);

    TEST_ASSERT_NOT_NULL (void_f);
    TEST_ASSERT_NOT_NULL (void_ii);
    TEST_ASSERT_NOT_NULL (va_only_i);

    /* A varargs signature needs the tail type (prints an expected fail warning) */
    TEST_ASSERT_NULL (az_function_signature_new_va (AZ_SIGNATURE_FLAG_VA_ARGS, AZ_TYPE_NONE, 0));

    /* Flag queries */
    TEST_ASSERT_FALSE (AZ_SIGNATURE_IS_PURE (void_ii));
    TEST_ASSERT_TRUE (AZ_SIGNATURE_IS_PURE (pure_ii));
    TEST_ASSERT_FALSE (AZ_SIGNATURE_IS_VA_ARGS (void_ii));
    TEST_ASSERT_TRUE (AZ_SIGNATURE_IS_VA_ARGS (va_ii));
    TEST_ASSERT_EQUAL_UINT (2, AZ_SIGNATURE_N_FIXED_ARGS (void_ii));
    TEST_ASSERT_EQUAL_UINT (1, AZ_SIGNATURE_N_FIXED_ARGS (va_ii));
    TEST_ASSERT_EQUAL_UINT (0, AZ_SIGNATURE_N_FIXED_ARGS (va_only_i));
    TEST_ASSERT_EQUAL_UINT (AZ_TYPE_INT32, AZ_SIGNATURE_VA_ARG_TYPE (va_ii));

    /* Fixed assignability (regression) */
    TEST_ASSERT_TRUE (az_function_signature_is_assignable_to (void_ii, void_ii, 1));
    TEST_ASSERT_TRUE (az_function_signature_is_assignable_to (void_f, void_f, 1));
    /* Arguments are contravariant: impl (int32, any) serves slot (int32, int32) */
    TEST_ASSERT_TRUE (az_function_signature_is_assignable_to (void_ia, void_ii, 1));
    TEST_ASSERT_FALSE (az_function_signature_is_assignable_to (void_ii, void_ia, 1));
    /* Argument counts have to match */
    TEST_ASSERT_FALSE (az_function_signature_is_assignable_to (void_ii, void_f, 1));
    TEST_ASSERT_FALSE (az_function_signature_is_assignable_to (void_f, void_ii, 1));
    /* Return value is covariant - a returning function serves a void slot */
    TEST_ASSERT_TRUE (az_function_signature_is_assignable_to (ret_ii, void_ii, 1));
    TEST_ASSERT_FALSE (az_function_signature_is_assignable_to (void_ii, ret_ii, 1));
    /* Return value is ignored when not tested */
    TEST_ASSERT_TRUE (az_function_signature_is_assignable_to (void_ii, ret_ii, 0));

    /* Pure: the implementation has to be at least as pure as the slot */
    TEST_ASSERT_TRUE (az_function_signature_is_assignable_to (pure_ii, pure_ii, 1));
    TEST_ASSERT_TRUE (az_function_signature_is_assignable_to (pure_ii, void_ii, 1));
    TEST_ASSERT_FALSE (az_function_signature_is_assignable_to (void_ii, pure_ii, 1));

    /* A fixed implementation cannot serve a varargs slot */
    TEST_ASSERT_FALSE (az_function_signature_is_assignable_to (void_ii, va_ii, 1));
    TEST_ASSERT_FALSE (az_function_signature_is_assignable_to (void_ii, va_only_i, 1));
    /* A varargs implementation can serve a fixed slot with enough arguments */
    TEST_ASSERT_TRUE (az_function_signature_is_assignable_to (va_ii, void_ii, 1));
    TEST_ASSERT_TRUE (az_function_signature_is_assignable_to (va_only_i, void_ii, 1));
    TEST_ASSERT_TRUE (az_function_signature_is_assignable_to (va_ia, void_ii, 1));
    /* Extra slot arguments have to fit the varargs tail */
    TEST_ASSERT_FALSE (az_function_signature_is_assignable_to (va_ii, void_ia, 1));
    TEST_ASSERT_FALSE (az_function_signature_is_assignable_to (va_only_i, void_ia, 1));
    TEST_ASSERT_TRUE (az_function_signature_is_assignable_to (va_only_a, void_ia, 1));
    /* Varargs tail is contravariant */
    TEST_ASSERT_TRUE (az_function_signature_is_assignable_to (va_only_i, va_only_i, 1));
    TEST_ASSERT_TRUE (az_function_signature_is_assignable_to (va_only_a, va_only_i, 1));
    TEST_ASSERT_FALSE (az_function_signature_is_assignable_to (va_only_i, va_only_a, 1));
    TEST_ASSERT_TRUE (az_function_signature_is_assignable_to (va_ai, va_ii, 1));
    /* The implementation cannot require more fixed arguments than the slot passes */
    TEST_ASSERT_FALSE (az_function_signature_is_assignable_to (va_ii, va_only_i, 1));
    TEST_ASSERT_FALSE (az_function_signature_is_assignable_to (va_ia, va_only_i, 1));
    TEST_ASSERT_FALSE (az_function_signature_is_assignable_to (va_ii, va_only_a, 1));
    /* Pure applies to varargs signatures too */
    TEST_ASSERT_TRUE (az_function_signature_is_assignable_to (pure_va_i, va_only_i, 1));
    TEST_ASSERT_FALSE (az_function_signature_is_assignable_to (va_only_i, pure_va_i, 1));

    /* Fixed callability (regression) */
    const unsigned int args_ii[] = { AZ_TYPE_INT32, AZ_TYPE_INT32 };
    const unsigned int args_iii[] = { AZ_TYPE_INT32, AZ_TYPE_INT32, AZ_TYPE_INT32 };
    const unsigned int args_is[] = { AZ_TYPE_INT32, AZ_TYPE_STRING };
    TEST_ASSERT_EQUAL_UINT (AZ_CONVERT_SAME, az_function_signature_is_callable_as (void_ii, AZ_TYPE_NONE, 2, args_ii));
    TEST_ASSERT_EQUAL_UINT (AZ_CANNOT_CONVERT, az_function_signature_is_callable_as (void_ii, AZ_TYPE_NONE, 1, args_ii));
    TEST_ASSERT_EQUAL_UINT (AZ_CANNOT_CONVERT, az_function_signature_is_callable_as (void_ii, AZ_TYPE_NONE, 3, args_iii));
    TEST_ASSERT_EQUAL_UINT (AZ_CANNOT_CONVERT, az_function_signature_is_callable_as (void_ii, AZ_TYPE_NONE, 2, args_is));
    TEST_ASSERT_EQUAL_UINT (AZ_CANNOT_CONVERT, az_function_signature_is_callable_as (void_ii, AZ_TYPE_INT32, 2, args_ii));
    TEST_ASSERT_EQUAL_UINT (AZ_CONVERT_SAME, az_function_signature_is_callable_as (ret_ii, AZ_TYPE_INT32, 2, args_ii));

    /* Varargs callability: the tail accepts 0 or more arguments */
    TEST_ASSERT_EQUAL_UINT (AZ_CONVERT_SAME, az_function_signature_is_callable_as (va_only_i, AZ_TYPE_NONE, 0, args_ii));
    TEST_ASSERT_EQUAL_UINT (AZ_CONVERT_SAME, az_function_signature_is_callable_as (va_only_i, AZ_TYPE_NONE, 1, args_ii));
    TEST_ASSERT_EQUAL_UINT (AZ_CONVERT_SAME, az_function_signature_is_callable_as (va_only_i, AZ_TYPE_NONE, 2, args_ii));
    TEST_ASSERT_EQUAL_UINT (AZ_CANNOT_CONVERT, az_function_signature_is_callable_as (va_only_i, AZ_TYPE_NONE, 2, args_is));
    TEST_ASSERT_EQUAL_UINT (AZ_CONVERT_SAME, az_function_signature_is_callable_as (va_ii, AZ_TYPE_NONE, 1, args_ii));
    TEST_ASSERT_EQUAL_UINT (AZ_CONVERT_SAME, az_function_signature_is_callable_as (va_ii, AZ_TYPE_NONE, 2, args_ii));
    TEST_ASSERT_EQUAL_UINT (AZ_CONVERT_SAME, az_function_signature_is_callable_as (va_ii, AZ_TYPE_NONE, 3, args_iii));
    TEST_ASSERT_EQUAL_UINT (AZ_CANNOT_CONVERT, az_function_signature_is_callable_as (va_ii, AZ_TYPE_NONE, 0, args_ii));
    TEST_ASSERT_EQUAL_UINT (AZ_CANNOT_CONVERT, az_function_signature_is_callable_as (va_ii, AZ_TYPE_NONE, 2, args_is));

    /* VAR pseudo-signatures (Phase 4.1): the reserved slots hold the
     * canonical literal nodes */
    for (unsigned int i = 0; i < AZ_VAR_COUNT; i++) {
        TEST_ASSERT_EQUAL_UINT (AZ_TYPE_VAR (i), az_signature_get_var (i));
        TEST_ASSERT_TRUE (az_type_is_var (AZ_TYPE_VAR (i)));
        const AZSignature *v = az_signature_from_type (AZ_TYPE_VAR (i));
        TEST_ASSERT_NOT_NULL (v);
        TEST_ASSERT_TRUE (AZ_SIGNATURE_IS_VAR (v));
        TEST_ASSERT_EQUAL_UINT (AZ_TYPE_NONE, v->head_type);
        TEST_ASSERT_EQUAL_UINT (i, v->params[0]);
    }
    TEST_ASSERT_FALSE (az_type_is_var (AZ_TYPE_INT32));
    TEST_ASSERT_FALSE (az_type_is_var (void_ii->sig_type));
    TEST_ASSERT_NULL (az_type_get_head_class (AZ_TYPE_VAR (0)));
    /* Indices beyond the reserved range intern at regular slots
     * (discriminated by the flag, not the slot) */
    uint32_t var9 = az_signature_get_var (9);
    TEST_ASSERT_TRUE (AZ_TYPE_IS_SIGNATURE (var9));
    TEST_ASSERT_TRUE (az_type_is_var (var9));
    const AZSignature *v9 = az_signature_from_type (var9);
    TEST_ASSERT_NOT_NULL (v9);
    TEST_ASSERT_EQUAL_UINT (9, v9->params[0]);
    /* Nested: a function signature over variable parameters */
    uint32_t fvar = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 2, (const uint32_t[]) { AZ_TYPE_VAR (0), AZ_TYPE_VAR (1) });
    TEST_ASSERT_TRUE (fvar != 0);
    const AZSignature *fvs = az_signature_from_type (fvar);
    TEST_ASSERT_EQUAL_UINT (AZ_TYPE_VAR (0), AZ_SIGNATURE_RET_TYPE (fvs));
    TEST_ASSERT_EQUAL_UINT (AZ_TYPE_VAR (1), AZ_SIGNATURE_ARG_TYPE (fvs, 0));
    uint8_t buf[128];
    TEST_ASSERT_TRUE (az_signature_to_string (fvs, buf, sizeof (buf)) > 0);
    TEST_ASSERT_EQUAL_STRING ("function(%1) %0", (const char *) buf);
    /* Interning is idempotent over variable references */
    TEST_ASSERT_EQUAL_UINT (fvar, az_signature_get_type (AZ_TYPE_FUNCTION, 0, 2, (const uint32_t[]) { AZ_TYPE_VAR (0), AZ_TYPE_VAR (1) }));

    /* AZ_SIGNATURE_FLAG_GENERIC: derived at interning - templates are
     * marked and the caller cannot forge or suppress the mark */
    TEST_ASSERT_TRUE (AZ_SIGNATURE_IS_GENERIC (az_signature_from_type (AZ_TYPE_VAR (0))));
    TEST_ASSERT_TRUE (az_type_is_generic (AZ_TYPE_VAR (0)));
    TEST_ASSERT_TRUE (az_type_is_generic (fvar));
    TEST_ASSERT_FALSE (az_type_is_generic (AZ_TYPE_INT32));
    TEST_ASSERT_FALSE (az_type_is_generic (void_ii->sig_type));
    /* Nested propagation: a concrete signature over a template is a template */
    uint32_t nested = az_signature_get_type (AZ_TYPE_FUNCTION, 0, 2, (const uint32_t[]) { fvar, AZ_TYPE_INT32 });
    TEST_ASSERT_TRUE (az_type_is_generic (nested));
    /* Forged flags are recomputed canonically (the honest node, same typecode) */
    uint32_t forged = az_signature_get_type (AZ_TYPE_FUNCTION, AZ_SIGNATURE_FLAG_GENERIC, 3, (const uint32_t[]) { AZ_TYPE_NONE, AZ_TYPE_INT32, AZ_TYPE_INT32 });
    TEST_ASSERT_EQUAL_UINT (void_ii->sig_type, forged);
    TEST_ASSERT_FALSE (az_type_is_generic (forged));
    /* The field flag derives from the declared type/signature */
    AZField fld = { 0 };
    az_field_setup_value (&fld, (const uint8_t *) "t", fvar, 1, AZ_FIELD_INSTANCE, AZ_FIELD_READ_VALUE, AZ_FIELD_WRITE_NONE, 0);
    TEST_ASSERT_TRUE (AZ_FIELD_IS_GENERIC (&fld));
    AZField cfld = { 0 };
    az_field_setup_value (&cfld, (const uint8_t *) "c", AZ_TYPE_INT32, 1, AZ_FIELD_INSTANCE, AZ_FIELD_READ_VALUE, AZ_FIELD_WRITE_NONE, 0);
    TEST_ASSERT_FALSE (AZ_FIELD_IS_GENERIC (&cfld));
    AZField ffld = { 0 };
    az_field_setup_stored (&ffld, (const uint8_t *) "f", fvar, 1, AZ_FIELD_CLASS, AZ_FIELD_READ_STORED_STATIC, AZ_FIELD_WRITE_NONE, NULL, NULL);
    TEST_ASSERT_TRUE (AZ_FIELD_IS_GENERIC (&ffld));
    /* AZ_FIELD_IS_FUNCTION: the declared signature is the field type */
    TEST_ASSERT_TRUE (AZ_FIELD_IS_FUNCTION (&ffld));
    TEST_ASSERT_FALSE (AZ_FIELD_IS_FUNCTION (&cfld));
    AZField afld = { 0 };
    az_field_setup_value (&afld, (const uint8_t *) "a", AZ_TYPE_FUNCTION, 1, AZ_FIELD_INSTANCE, AZ_FIELD_READ_VALUE, AZ_FIELD_WRITE_NONE, 0);
    TEST_ASSERT_FALSE (AZ_FIELD_IS_FUNCTION (&afld));
}
