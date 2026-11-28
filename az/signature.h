#ifndef __AZ_SIGNATURE_H__
#define __AZ_SIGNATURE_H__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016
*/

#include <az/class.h>

#ifdef __cplusplus
extern "C" {
#endif

extern AZClass AZSignatureKlass;

enum AZSignatureFlags {
	/**
	 * @brief Function is pure
	 * 
	 */
	AZ_SIGNATURE_FLAG_PURE = 1,
	/**
	 * @brief Function accepts variable number of arguments
	 * 
	 * The last argument type is the type of variadic arguments (0 or more)
	 */
	AZ_SIGNATURE_FLAG_VA_ARGS = 2
};

#define AZ_SIGNATURE_SIZE(sig) (sizeof(AZFunctionSignature) + ((sig)->n_params) * 4)

/*
 * Convenience macros for function signature
 */
#define AZ_SIGNATURE_N_ARGS(sig) ((sig)->n_params - 1)
#define AZ_SIGNATURE_ARG_TYPES(sig) (&(sig)->params[1])
#define AZ_SIGNATURE_ARG_TYPE(sig,i) ((sig)->params[i + 1])
#define AZ_SIGNATURE_RET_TYPE(sig) ((sig)->params[0])
#define AZ_SIGNATURE_IS_PURE(sig) (((sig)->sig_flags & AZ_SIGNATURE_FLAG_PURE) != 0)
#define AZ_SIGNATURE_IS_VA_ARGS(sig) (((sig)->sig_flags & AZ_SIGNATURE_FLAG_VA_ARGS) != 0)
/* Number of fixed arguments (excludes the varargs tail type) */
#define AZ_SIGNATURE_N_FIXED_ARGS(sig) (AZ_SIGNATURE_N_ARGS(sig) - (AZ_SIGNATURE_IS_VA_ARGS(sig) ? 1u : 0u))
/* Type of the varargs tail (VA_ARGS signatures only) */
#define AZ_SIGNATURE_VA_ARG_TYPE(sig) ((sig)->params[(sig)->n_params - 1])

struct _AZSignature {
	uint32_t sig_type;
	uint32_t head_type;
	uint8_t n_params;
	/* Must be 0 */
	uint8_t _reserved;
	uint16_t sig_flags;
	uint32_t params[];
};

/**
 * @brief Get the typecode of a signature, interning it if needed
 *
 * The generic signature creation entry. The head must be registered before
 * interning (its class provides the parameterized parent resolution). Signature
 * nodes are interned (hash-consed) and permanent; equal (head, flags, params)
 * share one node and one typecode.
 *
 * @param head the plain typecode of the signature head
 * @param n_params the number of head parameters (<= 255)
 * @param params the head parameter typecodes (may contain signature typecodes)
 * @param sig_flags the signature flags (AZSignatureFlags)
 * @return the signature typecode, or 0 on error
 */
uint32_t az_signature_get_type (unsigned int head, unsigned int n_params, const uint32_t *params, unsigned int sig_flags);

const AZFunctionSignature* az_function_signature_new(unsigned int flags, unsigned int ret_type, unsigned int n_args, const unsigned int arg_types[]);
const AZFunctionSignature *az_function_signature_new_va(unsigned int flags, unsigned int ret_type, unsigned int n_args, ...);
const AZFunctionSignature* az_function_signature_new_with_this(unsigned int flags, unsigned int this_type, unsigned int ret_type, unsigned int n_args, const unsigned int arg_types[]);

#define az_function_signature_delete(sig)

#ifdef __cplusplus
};
#endif

#endif
