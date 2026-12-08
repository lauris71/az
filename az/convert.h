#ifndef __AZ_CONVERT_H__
#define __AZ_CONVERT_H__

/*
 * A run-time type library
 *
 * Copyright (C) 2016-2025 Lauris Kaplinski <lauris@kaplinski.com>
 * 
 * Licensed under GNU General Public License version 3 or any later version.
 */

#include <az/az.h>

/* AZConversionType and AZConversionResult live in az/az.h (shared vocabulary) */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Gets the conversion category between two types
 *
 * The caller checks the result against the required conversion level, e.g.
 * az_type_get_conversion_to (type, to_type) <= AZ_CONVERT_CONDITIONAL
 *
 * @param type the query
 * @param to_type the target type
 * @return the conversion category (AZ_CONVERT_AUTO ... AZ_CANNOT_CONVERT)
 */
AZConversionType az_type_get_conversion_to (unsigned int type, unsigned int to_type);

/* Return status, type has to be arithmetic, safe to have to_val == from_val */
int az_convert_arithmetic_type (unsigned int to_type, AZValue *to_val, unsigned int from_type, const AZValue *from_val);

#ifdef __cplusplus
}
#endif

#endif
