/**
 * @file ErrorCode.h
 * @brief Common application error codes.
 *
 * All public APIs return S32BIT. ERR_SUCCESS (0) indicates success.
 * All failure codes are negative. No exceptions are used.
 */

#ifndef DP_COMMON_ERRORCODE_H
#define DP_COMMON_ERRORCODE_H

#include "Types.h"

/** @defgroup ErrorCodes Application Error Codes
 *  @{
 */

/* --- Generic ------------------------------------------------------------ */

/** Operation completed successfully. */
static const S32BIT ERR_SUCCESS          =  0;

/** Unspecified generic failure. */
static const S32BIT ERR_FAILURE          = -1;

/* --- Parameter / State -------------------------------------------------- */

/** Argument is null, out of range, or otherwise invalid. */
static const S32BIT ERR_INVALID_PARAM    = -2;

/** Module or resource has not been initialized or opened. */
static const S32BIT ERR_NOT_INITIALIZED  = -3;

/** Resource is already open; duplicate open is not permitted. */
static const S32BIT ERR_ALREADY_OPEN     = -4;

/** Resource is not open; operation requires an open resource. */
static const S32BIT ERR_NOT_OPEN         = -5;

/** Operation is not supported on this platform or configuration. */
static const S32BIT ERR_NOT_SUPPORTED    = -6;

/* --- I/O ---------------------------------------------------------------- */

/** Operation did not complete within the allotted time. */
static const S32BIT ERR_TIMEOUT          = -7;

/** Read operation failed at the driver or OS level. */
static const S32BIT ERR_READ_FAILED      = -8;

/** Write operation failed at the driver or OS level. */
static const S32BIT ERR_WRITE_FAILED     = -9;

/** Caller-supplied buffer is too small to hold the result. */
static const S32BIT ERR_BUFFER_OVERFLOW  = -10;

/* --- Port --------------------------------------------------------------- */

/** Requested serial port does not exist on this system. */
static const S32BIT ERR_PORT_NOT_FOUND   = -11;

/* --- Protocol ----------------------------------------------------------- */

/** Received frame checksum does not match computed checksum. */
static const S32BIT ERR_CHECKSUM         = -12;

/** Response packet is malformed or contains an unexpected value. */
static const S32BIT ERR_INVALID_RESPONSE = -13;

/* --- Database Compatibility --------------------------------------------- */

/** product_id or prod_type_id from the database does not match settings.ini. */
static const S32BIT ERR_PRODUCT_MISMATCH = -14;

/** app_maj_ver or app_min_ver from the database does not match settings.ini. */
static const S32BIT ERR_VERSION_MISMATCH = -15;

/** db_schema_version from the database does not match the current schema. */
static const S32BIT ERR_SCHEMA_MISMATCH  = -16;

/** @} */

#endif /* DP_COMMON_ERRORCODE_H */
