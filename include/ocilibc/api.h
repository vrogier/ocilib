/*
 * OCILIB - C Driver for Oracle (C Wrapper for Oracle OCI)
 *
 * Website: http://www.ocilib.net
 *
 * Copyright (c) 2007-2026 Vincent ROGIER <vince.rogier@gmail.com>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* IMPORTANT NOTICE
  *
  * This file contains explanations about Oracle and OCI technologies.
  * OCILIB is a wrapper around OCI and thus exposes OCI features.
  * The OCILIB documentation intends to explain Oracle / OCI concepts
  * and is naturally based on the official Oracle OCI documentation.
  *
  * Some parts of OCILIB documentation may include some information
  * taken and adapted from the following Oracle documentations :
  *  - Oracle Call Interface Programmer's Guide
  *  - Oracle Streams - Advanced Queuing User's Guide
 */

#ifndef OCILIB_OCILIBC_API_H_INCLUDED
#define OCILIB_OCILIBC_API_H_INCLUDED

#include "ocilibc/types.h"

/**
   * @addtogroup OcilibCApi
   * @{
   *
   * @par Ownership vocabulary
   * Ownership labels used throughout this API reference:
   * - <b>Ownership: owned</b> — the caller owns the returned object or handle and must release it with the documented cleanup function.
   * - <b>Ownership: borrowed</b> — the returned object, handle, or pointer is non-owning; do not free it. It is valid only for the documented owner lifetime.
   * - <b>Ownership: retained copy</b> — the library copies input data or configuration and keeps that independent copy beyond the call.
   * - <b>Ownership: retained borrowed reference</b> — the library keeps a non-owning reference beyond the call; the referenced object must remain valid for the documented lifetime.
   *
   * JSON DOM documentation additionally uses <b>attached</b> and <b>detached</b> for structural node state. Those terms describe where a DOM node is linked, independently from ownership of its wrapper.
   *
   * @par Object compatibility across environments and connections
   * Objects combined in one operation must belong to the same OCI_Environment: copying, assigning,
   * or otherwise passing handles across environments is a caller contract violation with undefined
   * behavior, and is not validated at most call sites. Where Oracle requires it (LOBs, collections,
   * and similar connection-scoped objects), combined objects must also belong to the same connection.
   * Handles that the library itself transports across calls — the borrowed references carried by
   * OCI_AuthInfo (proxy connection, sharding keys) — are validated against the authentication
   * handle's environment and rejected with OCI_ERR_INVALID_COMBINATION when foreign.
   *
   */

/**
    * @defgroup OcilibCApiInitialization Initializing the library
    * @{
    *
    * Before using any OCILIB functionality, the library must be initialized by calling OCI_EnvironmentCreate().
    *
    * Once initialized, the application can connect to Oracle databases, execute statements, fetch data, etc.
    *
    * When the application is done, OCILIB resources should be released in leaf-to-root order before calling
    * OCI_EnvironmentFree(). OCI_EnvironmentFree() attempts to dispose remaining registered arrays, subscriptions,
    * connections, and pools, but this is a cleanup safety net, not the ownership model.
    *
    * @note
    *
    * The following objects are automatically freed by the library during cleanup:
    * - Connections
    * - Pools
    * - Statements
    * - Type info objects
    *
    * @warning
    *
    * All other standalone object instances (dates, lobs, vectors, sharding keys, ...) <b>ARE NOT</b> automatically freed
    * and must be explicitly released by the application before calling OCI_EnvironmentFree().
    * Once an environment is freed, every handle belonging to it is invalid and must not be used.
    *
    */

/**
     * @brief
     * Initialize the library
     *
     * @param err_handler  - Pointer to error handler procedure (optional)
     * @param err_ctx      - User context pointer passed back to the error handler (optional)
     * @param lib_path     - Oracle shared library path (optional)
     * @param mode         - Environment mode
     *
     * Possible values for parameter mode (combinable with bitwise OR):
     * - OCI_ENV_DEFAULT  : Default mode
     * - OCI_ENV_THREADED : Enable multi-threading support
     * - OCI_ENV_EVENTS   : Enable events for subscriptions, HA events, and AQ notifications
     *                      (implies OCI_ENV_THREADED: notification delivery is inherently concurrent)
     * - OCI_ENV_NO_MUTEX : Advanced modifier of OCI_ENV_THREADED selecting the externally
     *                      serialized tier: Oracle and OCILIB engage no mutexes; valid only
     *                      when the application fully serializes the environment itself.
     *                      Requires OCI_ENV_THREADED, incompatible with OCI_ENV_EVENTS.
     *
     * @note
     * The mode flags select the threading tier of the environment for its whole
     * lifetime - what may be shared, what may run concurrently, and what events
     * imply. See @ref concurrency for the threading tiers and sharing rules.
     *
     * @note
     * With OCI_ENV_THREADED, threaded environments can use the improved Oracle
     * client multithreading implementation (21.3+, up to ~60% throughput gain on
     * concurrent pooled workloads) by setting the environment variable
     * "OCILIB_ENABLE_THREADED_V2" before initialization - see
     * @ref OcilibCApiEnvironmentVariables. Applications that create their
     * environment(s) once should enable it; applications that destroy an
     * environment and recreate one afterwards must NOT (Oracle client defect).
     *
     * @warning
     * OCI_ENV_EVENTS must be decided when the environment is created. It cannot
     * be enabled later on an existing environment. Subscription registration,
     * HA event notification, and AQ asynchronous notification require this flag;
     * without it, these operations fail when registration is attempted because
     * the Oracle client notification machinery was never started. If events may
     * be needed later, either pass the flag upfront or create a separate
     * environment with the flag.
     *
     * @note
     * This function must be called before any other OCILIB function.
     *
     * All OCILIB functions will fail if OCI_EnvironmentCreate() has not been called.
     *
     * @warning
     * - The parameter 'lib_path' is only used when OCILIB has been built with the option OCI_IMPORT_RUNTIME.
     * - If the parameter 'lib_path' is NULL, the Oracle library is loaded from system environment variables.
     *
     * @warning
     * Most applications create one environment. Multiple independent environments are supported;
     * each environment must eventually be released by its own OCI_EnvironmentFree() call.
     *
     * @return
     * The environment handle on success, otherwise NULL.
     * Possible reasons for failure:
     *  - When OCI_ErrorGetCategory() returns OCI_ERR_CAT_OCI, OCI_ErrorGetCode() returns:
     *    - Any ORA-XXXXXX error code. Refer to Oracle documentation.
     *  - When OCI_ErrorGetCategory() returns OCI_ERR_CAT_LIB, OCI_ErrorGetCode() may return:
     *    - OCI_ERR_LOADING_SHARED_LIB : OCILIB could not load the Oracle shared library at runtime (32/64-bit mismatch, invalid \p lib_path, or missing MSVC runtime required by oci.dll on Windows).
     *    - OCI_ERR_LOADING_SYMBOLS : The loaded shared library does not contain the expected OCI symbols.
     *    - OCI_ERR_NOT_AVAILABLE : OCILIB was built with OCI_CHARSET_WIDE and the Oracle shared library does not support UTF16 (Oracle 8i).
     *    - OCI_ERR_CREATE_OCI_ENVIRONMENT : Oracle OCI environment initialization failed (in such cases, the underlying reason cannot be determined).
     *
     * Ownership: owned — release the returned handle with the matching
     * OCI_*Free() function when no longer needed.
      */

OCI_SYM_PUBLIC OCI_Environment* OCI_API OCI_EnvironmentCreate
(
    OCI_ErrorHandler err_handler,
    void            *err_ctx,
    const OCI_Char * lib_path,
    OCI_EnvMode      mode
);

/**
 * @brief
 * Clean up all resources allocated by the library
 *
 * @param env - Environment handle
 * @note
 * This function must be the last OCILIB function call in the application.
 * - It attempts to dispose registered arrays, subscriptions, connections, and pools not explicitly freed by the program.
 * - Standalone datatype objects (dates, timestamps, numbers, intervals, vectors, lobs, files, objects, collections,
 *   sharding keys, ...) are owned by the application and must be released before calling this function.
 * - It unloads the Oracle shared library if it was dynamically loaded.
 *
 * @warning
 * Prefer deterministic leaf-to-root destruction: free all derived and standalone objects before freeing their environment.
 * After this call, every handle belonging to the environment is invalid.
 *
 * @warning
 * OCI_EnvironmentFree() must be called at most once for each environment handle.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 * Possible reasons for failure:
 * - OCI_EnvironmentCreate() was not previously called.
 * - OCI_EnvironmentFree() has already been called.
 * - Some OCILIB local data type handles have not been freed.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_EnvironmentFree
(
    OCI_Environment *env
);

/**
 * @brief
 * Return the number of strings in a string list
 *
 * @param list - String list handle
 *
 * @return
 * The number of strings in the list on success, 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_StringListGetCount
(
    OCI_StringList * list
);

/**
 * @brief
 * Return the string at the given index in a string list
 *
 * @param list  - String list handle
 * @param index - index of the string (0-based)
 *
 * The returned pointer refers to memory owned by the list: it is valid
 * until the list is freed and must not be modified or released.
 *
 * @return
 * The string at the given index on success, NULL on failure
 * (including an out-of-range index).
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_StringListGetItem
(
    OCI_StringList * list,
    OCI_UInt32       index
);

/**
 * @brief
 * Free a string list returned by an OCILIB function
 *
 * @param list - String list handle
 *
 * String lists returned by OCILIB functions - such as
 * OCI_SodaDatabaseGetCollectionNames() or OCI_StatementGetParseBindNames() -
 * are snapshots owned by the caller and must be released with this function
 * once no longer needed, before their owning environment is freed.
 *
 * @return
 * TRUE on success, FALSE on failure.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StringListFree
(
    OCI_StringList * list
);

/**
 * @brief
 * Return the version of OCI used for compilation
 *
 * @param env - Environment handle
 * @note
 * - With the linkage build option, the version is determined from the oci.h header.
 * - With the runtime loading build option, the version is set to the highest OCI version
 *   required by OCILIB to support all library features. This version serves as an indicator,
 *   as OCILIB is compatible with all Oracle 8+ OCI versions and adapts itself to the
 *   runtime-loaded Oracle libraries.
 *
 * @note
 * The return value is an integer following the pattern 'MMmmRR':
 * - 'MM' : Oracle OCI major version
 * - 'mm' : Oracle OCI minor version
 * - 'RR' : Oracle OCI revision version
 *
 * @note
 * Manipulating this value directly is not recommended.
 * Use the following macros instead:
 *  - OCI_VER_MAJ() : Retrieve the OCI major version.
 *  - OCI_VER_MIN() : Retrieve the OCI minor version.
 *  - OCI_VER_REV() : Retrieve the OCI revision version.
 *
 * For example: @code if (OCI_VER_MAJ(OCI_EnvironmentGetOCICompileVersion()) >= 21) {...} @endcode
 *
 * @note
 * To compare the return value against a specific version, use OCI_VER_MAKE().
 *
 * For example: @code if (OCI_EnvironmentGetOCICompileVersion() > OCI_VER_MAKE(21, 3, 0)) {...} @endcode
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_EnvironmentGetOCICompileVersion
(
    OCI_Environment *env
);

/**
 * @brief
 * Return the version of OCI used at runtime
 *
 * @param env - Environment handle
 * @note
 * - With the linkage build option, the version is determined from the oci.h header.
 * - With the runtime loading build option, the version is determined from the symbols
 *   dynamically loaded. This is a best-effort estimate, as a given Oracle release may
 *   not introduce new OCI symbols.
 *
 * @note
 * The return value is an integer following the pattern 'MMmmRR':
 * - 'MM' : Oracle OCI major version
 * - 'mm' : Oracle OCI minor version
 * - 'RR' : Oracle OCI revision version
 *
 * @note
 * Manipulating this value directly is not recommended.
 * Use the following macros instead:
 *  - OCI_VER_MAJ() : Retrieve the OCI major version.
 *  - OCI_VER_MIN() : Retrieve the OCI minor version.
 *  - OCI_VER_REV() : Retrieve the OCI revision version.
 *
 * For example: @code if (OCI_VER_MAJ(OCI_EnvironmentGetOCIRuntimeVersion()) >= 21) {...} @endcode
 *
 * @note
 * To compare the return value against a specific version, use OCI_VER_MAKE().
 *
 * For example: @code if (OCI_EnvironmentGetOCIRuntimeVersion() > OCI_VER_MAKE(21, 3, 0)) {...} @endcode
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_EnvironmentGetOCIRuntimeVersion
(
    OCI_Environment *env
);

/**
 * @brief
 * Return the Oracle shared library import mode
 *
 * @param env - Environment handle
 * @return
 * The import mode used by OCILIB. Possible values are:
 * - OCI_IMPORT_MODE_LINKAGE : OCI is linked at compile time.
 * - OCI_IMPORT_MODE_RUNTIME : OCI is loaded dynamically at runtime.
 *
 */

OCI_SYM_PUBLIC OCI_ImportMode OCI_API OCI_EnvironmentGetImportMode
(
    OCI_Environment *env
);

/**
 * @brief Retrieve the effective mode of the given environment
 *
 * @param env - Environment handle
 *
 * @note The returned mode is the effective one: it reflects any normalization
 * applied at creation (events imply threaded mode) and the OCI_ENV_NO_MUTEX
 * modifier. See @ref concurrency for the threading tiers.
 *
 * @return The environment mode as a combination of OCI_ENV_xxx flags, or
 * OCI_UNKNOWN on error. Note OCI_UNKNOWN is 0, which is also the valid
 * OCI_ENV_DEFAULT mode: failure is reported through the error state, check
 * OCI_GetLastError() to disambiguate.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_EnvironmentGetMode
(
    OCI_Environment *env
);

/**
 * @brief
 * Return the character set type used by OCILIB
 *
 * @param env - Environment handle
 * @return
 * The character set mode used by OCILIB. Possible values are:
 * - OCI_CHAR_MBCS : multibyte character set (single-byte codepage or UTF-8).
 * - OCI_CHAR_WIDE : wide character (UTF-16) character set.
 *
 */

OCI_SYM_PUBLIC OCI_Charset OCI_API OCI_EnvironmentGetCharset
(
    OCI_Environment *env
);

/**
 * @brief
 * Return the requested internal environment statistic.
 *
 * @param env  - Environment handle
 * @param stat - Statistic to retrieve (see OCI_UST_*)
 *
 * @return
 * The requested value, or 0 if the statistic is not available.
 *
 */

OCI_SYM_PUBLIC OCI_UInt64 OCI_API OCI_EnvironmentGetStats
(
    OCI_Environment *env,
    OCI_Stat         stat
);

/**
 * @brief
 * Enable or disable Oracle warning notifications
 *
 * @param env - Environment handle
 * @param value  - TRUE to enable warnings, FALSE to disable them
 *
 * @note
 * By default, warnings are disabled (FALSE).
 *
 * @note
 * When warnings are disabled, Oracle warnings are suppressed when they are raised:
 * no OCI_Error is stored, the error handler is not invoked and no warning diagnostic
 * is logged. When warnings are enabled, they are reported through the regular error
 * handler, thread-local error and logging channels with type OCI_ERR_TYPE_WARNING.
 * The setting is evaluated when the warning is raised; changing it later does not
 * retroactively hide or reveal diagnostics already recorded.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_EnvironmentEnableWarnings
(
    OCI_Environment *env,
    OCI_Boolean      value
);

/**
 * @brief
 * Set the High Availability (HA) event handler
 *
 * @param env - Environment handle
 * @param handler - Pointer to the HA handler procedure (see OCI_HAHandler)
 * @param ctx     - User context pointer passed back to the HA handler (optional)
 *
 * @note
 * The OCI_ENV_EVENTS flag must be passed to OCI_EnvironmentCreate() to enable HA event notifications.
 *
 * @warning
 * This feature requires Oracle 10gR2 or later.
 * For earlier versions, the function returns FALSE without raising an exception.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_EnvironmentSetHAHandler
(
    OCI_Environment *env,
    OCI_HAHandler    handler,
    void            *ctx
);

/**
 * @brief
 * Set the port number used for all notifications in the given environment
 *
 * @param env  - Environment handle
 * @param port - Port number to use (0 for automatic port assignment)
 *
 * @note
 * This call must be made before the first subscription is registered.
 * All subscriptions within the same environment share the same port.
 *
 * @warning
 * Incompatible with secure notification mode: the Oracle client raises
 * ORA-24912 when a subscription is registered with OCI_SRM_SECURE_NOTIFICATION
 * while a port has been configured on the environment handle.
 *
 * @warning
 * This feature requires Oracle 10gR2 or later.
 * For earlier versions, the function returns FALSE without raising an exception.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_EnvironmentSetSubscriptionPort
(
    OCI_Environment *env,
    OCI_UInt32       port
);

/**
 * @brief
 * Return the port number used for notifications in the given environment
 *
 * @param env - Environment handle
 *
 * @note
 * The returned value is the value configured with OCI_EnvironmentSetSubscriptionPort(),
 * or the port automatically chosen by the Oracle client after the first
 * subscription has been registered.
 *
 * @return
 * The port number, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_EnvironmentGetSubscriptionPort
(
    OCI_Environment *env
);

/**
 * @brief
 * Set the IP address advertised to the database server for notification callbacks
 *
 * @param env     - Environment handle
 * @param address - Dotted-decimal IPv4 or IPv6 address to listen on
 *                  (NULL or empty string for automatic address selection)
 *
 * @note
 * This call must be made before the first subscription is registered.
 * All subscriptions within the same environment share the same address.
 *
 * @note
 * By default, the Oracle client automatically picks a local address, which may
 * be unreachable from the database server (e.g. when the server runs inside a
 * container or when the machine has virtual network adapters). Setting this
 * address to an IP that the server can reach fixes notification delivery in
 * such setups.
 *
 * @warning
 * Incompatible with secure notification mode: the Oracle client raises
 * ORA-24912 when a subscription is registered with OCI_SRM_SECURE_NOTIFICATION
 * while an address has been configured on the environment handle.
 *
 * @warning
 * This feature requires Oracle 11gR2 or later.
 * For earlier versions, the function returns FALSE without raising an exception.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_EnvironmentSetSubscriptionAddress
(
    OCI_Environment *env,
    const OCI_Char * address
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiErrorHandling Error handling
  * @{
  *
  * OCILIB provides two mechanisms for error handling:
  *
  * - Global error handling through callbacks.
  * - Thread-contextual error handling.
  *
  * Errors are raised in the following situations:
  *
  * - Oracle OCI API call failure.
  * - Oracle SQL statement execution error.
  * - Internal OCILIB error (type checking, memory allocation, etc.).
  * - Oracle warnings (OCI API or SQL).
  *
  * If an error handler was provided to OCI_EnvironmentCreate(), the library generates an OCI_Error
  * handle and passes it to the error handler whenever an error occurs.
  *
  * Error handles are stored per thread and the last error raised on the calling thread can
  * be retrieved with OCI_GetLastError().
  *
  * Error properties are accessible through a set of dedicated functions.
  *
  * @note
  * Both error handling mechanisms are not mutually exclusive and can be combined.
  *
  * @note
  * Thread-contextual error handling is also available in single-threaded applications.
  *
  * @warning
  * Every operational OCILIB call, including cleanup and free calls, resets the calling thread's
  * last-error slot on entry; OCI_GetLastError() and the OCI_ErrorGet*() accessors do not. After a
  * failing call, inspect or copy the error before invoking any other operational OCILIB function.
  * Prefer the error handler callback for reliable logging; it receives the error before subsequent
  * cleanup code can overwrite the thread slot.
  *
  * @note
  * Errors raised while a notification, AQ, HA, failover or error callback executes on an
  * Oracle/client-managed thread are stored in that callback thread's thread-local error slot.
  * They are not automatically propagated to another application thread. Inspect the error before
  * leaving the callback. If deferred processing is required, copy the needed fields into an
  * structure owned by the application; do not store the borrowed OCI_Error handle itself.
  *
  * @par Oracle Warnings
  *
  * Oracle warnings are raised through the OCI_Error API when warning handling is enabled.
  * Such error handles have their error type property (OCI_ErrorGetType()) set to OCI_ERR_TYPE_WARNING.
  * Warning handling is disabled by default. Disabled warnings are suppressed when raised:
  * no error handle is stored and the error handler is not invoked. To enable or disable
  * warning reporting, use OCI_EnvironmentEnableWarnings().
  *
  * @par Example with callbacks
  * @include err.c
  *
  * @par Example with thread context
  * @include err_ctx.c
  *
  * @par Example of warning handling
  * @include err_warning.c
  *
 */

/**
   * @brief
   * Set the global error user handler
   *
   * @param env - Environment handle
   * @param handler  - Pointer to the error handler procedure, or NULL to remove the current handler
   * @param ctx      - User context pointer passed back to the error handler (optional)
   *
   * @note
   * Use this function to change or remove the error handler callback initially installed by OCI_EnvironmentCreate().
   *
   * @note
   * The error handler runs synchronously on the thread that raised the error.
   * See @ref concurrency.
   *
   * @return
   * TRUE on success, otherwise FALSE.
   *
    */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_EnvironmentSetErrorHandler
(
    OCI_Environment *env,
    OCI_ErrorHandler handler,
    void            *ctx
);

/**
 * @brief
 * Return the localized error message string for the given OCILIB internal error code
 *
 * @param env - Environment handle
 * @param code - OCILIB internal error code
 *
 * @return
 * The localized error message string, or NULL if the code is invalid.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Environment handle. Do not free or modify it.
 * It remains valid until OCI_EnvironmentFree() is called on that environment.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_EnvironmentGetLocaleString
(
    OCI_Environment *env,
    OCI_LocaleCode   code
);

/**
 * @brief
 * Retrieve the last error or warning that occurred during the most recent OCILIB call
 *
 * @note
 * Errors are recorded in thread-local storage: this function returns the last error
 * raised on the calling thread, regardless of which environment raised it. It works
 * in all environment modes.
 *
 * @warning
 * OCILIB functions that return a OCI_Boolean value to indicate their success:
 * - Return TRUE if no error occurred OR if only a warning occurred.
 * - Return FALSE if an error occurred.
 *
 * @return
 * A pointer to the OCI_Error handle for the last error or warning, or NULL if none occurred.
 *
 * @par Returned object lifetime
 * Ownership: borrowed — the returned handle belongs to the calling thread's error slot
 * and remains valid until the next OCILIB call on that thread, or the thread exits. Do not free it.
 *
 * @note
 * Error reporting is thread-local: this function never reports an error raised
 * on another thread. See @ref concurrency.
 *
 */

OCI_SYM_PUBLIC OCI_Error* OCI_API OCI_GetLastError
(
    void
);

/**
 * @brief
 * Retrieve the composed error message string from an error handle
 *
 * @param err - Error handle
 *
 * @return
 * The composed error message string, including the error location and source message,
 * or NULL if the input handle is NULL.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Error handle. Do not free or modify it.
 * It remains valid until the next error is raised on the same error handle (or thread error slot), or the error/environment is freed.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ErrorGetString
(
    OCI_Error* err
);

/**
 * @brief
 * Retrieve the source error message string from an error handle
 *
 * @param err - Error handle
 *
 * @note
 * The source message is the error text emitted by the originating subsystem, without
 * the composed message location prefix. Oracle errors include their Oracle prefix
 * (for example `ORA-00942:`) and OCILIB errors include their library prefix
 * (for example `LIB-00007:`).
 *
 * @return
 * The source error message string. This function never returns NULL; it returns an
 * empty string if the input handle is NULL or if no error message is active.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Error handle. Do not free or modify it.
 * It remains valid until the next error is raised on the same error handle (or thread error slot), or the error/environment is freed.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ErrorGetMessage
(
    OCI_Error* err
);

/**
 * @brief
 * Retrieve the error type (error vs warning) from an error handle
 *
 * @param err - Error handle
 *
 * @return
 * One of the following values:
 * - OCI_ERR_TYPE_ERROR    : An error (OCI, OCILIB or JZN).
 * - OCI_ERR_TYPE_WARNING  : A warning.
 * - OCI_UNKNOWN           : If the input handle is NULL.
 *
 */

OCI_SYM_PUBLIC OCI_ErrorType OCI_API OCI_ErrorGetType
(
    OCI_Error* err
);

/**
 * @brief
 * Retrieve the error origin/category from an error handle
 *
 * @param err - Error handle
 *
 * @return
 * - OCI_ERR_CAT_LIB   : OCILIB internal error.
 * - OCI_ERR_CAT_OCI   : Oracle OCI layer error.
 * - OCI_ERR_CAT_JZN   : Oracle JSON DOM (JZN) error.
 * - OCI_UNKNOWN       : If the input handle is NULL.
 *
 */

OCI_SYM_PUBLIC OCI_ErrorCategory OCI_API OCI_ErrorGetCategory
(
    OCI_Error* err
);

/**
 * @brief
 * Retrieve the error code from an error handle, in the category's namespace
 * (ORA-XXXXX for OCI_ERR_CAT_OCI, OCILIB internal for OCI_ERR_CAT_LIB,
 *  JZN jsonerr for OCI_ERR_CAT_JZN)
 *
 * @param err - Error handle
 *
 * @return
 * The error code for the category's namespace, or 0 if the input handle is NULL.
 *
 */

OCI_SYM_PUBLIC OCI_ErrorCode OCI_API OCI_ErrorGetCode
(
    OCI_Error* err
);

/**
 * @brief
 * Retrieve the connection handle associated with the error
 *
 * @param err - Error handle
 *
 * @return
 * The connection handle, or NULL if the error did not occur within a connection context.
 * Also NULL once the environment the error belongs to has been destroyed: the object
 * links of an error are severed at environment teardown, while its diagnostic content
 * (code, message, row) remains available.
 *
 * @note
 * A non-NULL result certifies the object was alive when the accessor ran; it can still
 * be destroyed concurrently afterwards. Using the returned handle beyond the lifetime
 * of the source object remains forbidden.
 *
 * Ownership: borrowed — the returned source handle is non-owning; do not free it. It remains valid only while the source object itself is alive.
 */

OCI_SYM_PUBLIC OCI_Connection* OCI_API OCI_ErrorGetConnection
(
    OCI_Error* err
);

/**
 * @brief
 * Retrieve the statement handle associated with the error
 *
 * @param err - Error handle
 *
 * @return
 * The statement handle, or NULL if the error did not occur within a statement context.
 * Also NULL once the environment the error belongs to has been destroyed: the object
 * links of an error are severed at environment teardown, while its diagnostic content
 * (code, message, row) remains available.
 *
 * @note
 * A non-NULL result certifies the object was alive when the accessor ran; it can still
 * be destroyed concurrently afterwards. Using the returned handle beyond the lifetime
 * of the source object remains forbidden.
 *
 * Ownership: borrowed — the returned source handle is non-owning; do not free it. It remains valid only while the source object itself is alive.
 */

OCI_SYM_PUBLIC OCI_Statement* OCI_API OCI_ErrorGetStatement
(
    OCI_Error* err
);

/**
 * @brief
 * Return the row index that caused an error during array DML execution
 *
 * @param err - Error handle
 *
 * @warning
 * Row indices start at 0.
 *
 * @return
 * The 0-based index of the row that caused the error, or -1 if the error is not
 * related to an array DML operation.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_ErrorGetRow
(
    OCI_Error* err
);

/**
 * @brief
 * Return the location where the error occurred
 *
 * @param err - Error handle
 *
 * @return
 * The name of the OCILIB function in which the error was raised, or NULL if the input handle is NULL.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Error handle. Do not free or modify it.
 * It remains valid until the next error is raised on the same error handle (or thread error slot), or the error/environment is freed.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ErrorGetLocation
(
    OCI_Error* err
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiConnections Connecting to Database
  * @{
  *
  * Connecting to an Oracle database server is done with a single call to OCI_ConnectionCreate().
  *
  * OCI_ConnectionFree() closes the established connection and releases its resources.
  *
  * Connection properties are accessible through a set of dedicated functions.
  *
  * @par Example
  * @include conn.c
  *
 */

/**
 * @brief
 * Create an authentication information handle
 *
 * @param env - Environment handle
 *
 * @note
 * The handle carries authentication and connection routing material for
 * OCI_ConnectionCreate(), OCI_PoolCreate() and OCI_PoolGetConnection().
 * It is populated through the OCI_AuthInfoSet*() functions.
 * Ownership: retained copy — scalar values set on the handle are copied by the handle; memory passed to the
 * setters only needs to outlive the setter call. Proxy connections, sharding keys
 * and callback context pointers are retained borrowed references with the lifetimes
 * documented on their setters.
 *
 * @return
 * Authentication information handle on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with OCI_AuthInfoFree().
 *
 */

OCI_SYM_PUBLIC OCI_AuthInfo* OCI_API OCI_AuthInfoCreate
(
    OCI_Environment *env
);

/**
 * @brief
 * Clone an authentication information handle
 *
 * @param auth - Authentication information handle to clone
 *
 * @return
 * A new authentication information handle on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with OCI_AuthInfoFree().
 *
 * Ownership: retained copy — scalar authentication material is copied independently. Proxy connections and sharding
 * keys are retained borrowed references and must outlive the clone. Token renewal
 * callback context pointers are also retained borrowed references.
 *
 */

OCI_SYM_PUBLIC OCI_AuthInfo* OCI_API OCI_AuthInfoClone
(
    OCI_AuthInfo *auth
);

/**
 * @brief
 * Free an authentication information handle
 *
 * @param auth - Authentication information handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_AuthInfoFree
(
    OCI_AuthInfo *auth
);

/**
 * @brief
 * Set the primary database credentials
 *
 * @param auth - Authentication information handle
 * @param user - Oracle user name (NULL for external credentials)
 * @param pwd  - Oracle user password (NULL for external credentials)
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_AuthInfoSetCredentials
(
    OCI_AuthInfo   *auth,
    const OCI_Char *user,
    const OCI_Char *pwd
);

/**
 * @brief
 * Set the session mode
 *
 * @param auth - Authentication information handle
 * @param mode - Session mode
 *
 * Possible values (a freshly created handle defaults to OCI_SESSION_DEFAULT):
 * - OCI_SESSION_DEFAULT     : Standard user session.
 * - OCI_SESSION_SYSDBA      : SYSDBA privileged session.
 * - OCI_SESSION_SYSOPER     : SYSOPER privileged session.
 * - OCI_SESSION_SYSASM      : SYSASM privileged session.
 * - OCI_SESSION_SYSBKP      : SYSBKP privileged session.
 * - OCI_SESSION_SYSDGD      : SYSDGD privileged session.
 * - OCI_SESSION_SYSKMT      : SYSKMT privileged session.
 * - OCI_SESSION_SYSRAC      : SYSRAC privileged session.
 * - OCI_SESSION_PRELIM_AUTH : preliminary authentication for database
 *   startup/shutdown (combinable with OCI_SESSION_SYSDBA or OCI_SESSION_SYSOPER only).
 *
 * @note
 * Administrative privileges are mutually exclusive: at most one of them can
 * be set. Sharding keys and token based authentication material cannot be
 * combined with preliminary authentication or administrative modes other
 * than plain SYSDBA (validated at connection creation).
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_AuthInfoSetSessionMode
(
    OCI_AuthInfo   *auth,
    OCI_SessionMode mode
);

/**
 * @brief
 * Set the proxy client user name (middle tier applications)
 *
 * @param auth - Authentication information handle
 * @param name - End client user name
 *
 * @note
 * Setting a proxy client identity selects proxy authentication: the primary
 * credentials then name the application server (proxy) account.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_AuthInfoSetProxyClientName
(
    OCI_AuthInfo   *auth,
    const OCI_Char *name
);

/**
 * @brief
 * Set the proxy client X.509 distinguished name (middle tier applications)
 *
 * @param auth - Authentication information handle
 * @param name - End client distinguished name
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_AuthInfoSetProxyDistinguishedName
(
    OCI_AuthInfo   *auth,
    const OCI_Char *name
);

/**
 * @brief
 * Set the proxy client X.509 certificate (middle tier applications)
 *
 * @param auth - Authentication information handle
 * @param data - Binary X.509 certificate
 * @param size - Certificate size in bytes
 *
 * @warning
 * Deprecated: Oracle documents certificate based proxy authentication as not
 * supported in future releases. Use OCI_AuthInfoSetProxyDistinguishedName()
 * or OCI_AuthInfoSetProxyClientName() instead.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_AuthInfoSetProxyCertificate
(
    OCI_AuthInfo        *auth,
    const unsigned char *data,
    OCI_UInt32           size
);

/**
 * @brief
 * Set the initial roles of the proxy client session (middle tier applications)
 *
 * @param auth  - Authentication information handle
 * @param roles - Array of role names
 * @param count - Number of entries in the array
 *
 * @note
 * Only supported for n-tier shared sessions (OCI_AuthInfoSetProxyConnection()):
 * Oracle does not honor initial client roles on standalone or pooled logons.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_AuthInfoSetProxyInitialRoles
(
    OCI_AuthInfo    *auth,
    const OCI_Char **roles,
    OCI_UInt32       count
);

/**
 * @brief
 * Set the application server connection for n-tier shared sessions
 *
 * @param auth - Authentication information handle
 * @param con  - Application server (proxy) connection
 *
 * @note
 * Client sessions created with such a handle are lightweight sessions
 * multiplexed on the proxy connection physical connection.
 * The proxy connection must belong to the same environment as the
 * authentication information handle, be a regular standalone connection and
 * outlive all client sessions derived from it.
 * It cannot be combined with credentials, tokens or sharding keys.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_AuthInfoSetProxyConnection
(
    OCI_AuthInfo   *auth,
    OCI_Connection *con
);

/**
 * @brief
 * Set the sharding keys for shard routing
 *
 * @param auth  - Authentication information handle
 * @param skey  - Sharding key (optional, NULL otherwise)
 * @param sskey - Super sharding key (optional, NULL otherwise)
 *
 * @note
 * Ownership: retained borrowed reference — the handle stores the sharding key
 * references without owning them. Keys must belong to the same environment as
 * the authentication information handle and remain valid while referenced by
 * it; they are consumed during each connection creation or pool acquisition
 * call using the handle.
 * Requires Oracle 12cR2 or above.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_AuthInfoSetShardingKeys
(
    OCI_AuthInfo    *auth,
    OCI_ShardingKey *skey,
    OCI_ShardingKey *sskey
);

/**
 * @brief
 * Set an OAuth2 bearer token
 *
 * @param auth  - Authentication information handle
 * @param token - OAuth2 bearer token
 *
 * @note
 * Token based authentication is exclusive with password credentials.
 * Bearer tokens are short lived: use OCI_AuthInfoSetTokenCallback() to supply
 * fresh tokens when renewal is required.
 * Requires Oracle client 19.16+ or 23ai+ (not supported by Oracle client 21c).
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_AuthInfoSetBearerToken
(
    OCI_AuthInfo   *auth,
    const OCI_Char *token
);

/**
 * @brief
 * Set an IAM proof-of-possession token and its associated private key
 *
 * @param auth            - Authentication information handle
 * @param token           - IAM Proof-of-Possession token
 * @param iam_private_key - IAM PKCS#8 private key: full PEM content or its base64 body
 *
 * @note
 * The PEM armor lines and whitespaces are removed from the key.
 * Token based authentication is exclusive with password credentials.
 * IAM tokens are short lived: use OCI_AuthInfoSetTokenCallback() to supply
 * fresh tokens when renewal is required.
 * Requires Oracle client 19.13+, 21.5+ or 23ai+. Oracle documents full IAM
 * token support from 19.16 and 23ai, with a limited feature set on 21c.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_AuthInfoSetIAMToken
(
    OCI_AuthInfo   *auth,
    const OCI_Char *token,
    const OCI_Char *iam_private_key
);

/**
 * @brief
 * Set the token renewal callback
 *
 * @param auth     - Authentication information handle
 * @param callback - Renewal callback invoked when a fresh token is required
 * @param ctx      - User context passed to the callback
 *
 * @note
 * The callback receives an OCI_AuthTokenRenewal carrier in which it sets
 * the renewed token (and IAM private key when applicable). Renewal fails when
 * the callback returns without setting the token.
 * Only supported for session pools (OCI_POOL_SESSION): it is invoked when
 * the pool creates a new session and the current token has expired.
 * It requires an initial token (OCI_AuthInfoSetBearerToken() or
 * OCI_AuthInfoSetIAMToken()).
 *
 * Ownership: retained borrowed reference — the callback context is kept as a
 * non-owning reference and must remain valid for the pool lifetime.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_AuthInfoSetTokenCallback
(
    OCI_AuthInfo         *auth,
    OCI_AuthTokenCallback callback,
    void                 *ctx
);

/**
   * @brief
   * Create a physical connection to an Oracle database server
   *
   * @param auth - Authentication information handle. The connection is created in the
   *                 environment the handle belongs to
   * @param db   - Oracle Service Name (or NULL for the default local database)
   *
   * @note
   * The authentication information handle carries the complete session configuration:
   * - credentials or token based authentication material
   * - session mode (OCI_AuthInfoSetSessionMode()): standard, SYSDBA or SYSOPER
   *   privileged sessions, preliminary authentication
   * - proxy client identity (middle tier applications)
   * - proxy connection (n-tier shared sessions)
   * - sharding keys
   *
   * External credentials are supported by supplying an authentication information
   * handle without credentials.
   * If the 'db' parameter is NULL, a connection to the default local database is established.
   *
   * @note
   * On success, a local transaction is automatically created and started ONLY for regular
   * standalone connections and connections retrieved from connection pools.
   * No transaction is created for connections retrieved from session pools.
   *
   * @note
   * Ownership: retained copy — authentication material needed by the operation is copied independently:
   * the authentication information handle can be freed with OCI_AuthInfoFree()
   * as soon as this function returns.
   * Objects referenced by the handle have their own lifetime requirements:
   * sharding keys must remain valid until this function returns and a proxy
   * connection must outlive all client sessions derived from it.
   *
   * @return
   * Connection handle on success, or NULL on failure.
   *
   * Ownership: owned — release the returned handle with the matching
   * OCI_*Free() function when no longer needed.
    */

OCI_SYM_PUBLIC OCI_Connection* OCI_API OCI_ConnectionCreate
(
    OCI_AuthInfo   *auth,
    const OCI_Char *db
);

/**
 * @brief
 * Close a physical connection to an Oracle database server
 *
 * @param con - Connection handle
 *
 * @note
 * All resources (statements, type info objects, etc.) associated with the connection
 * are automatically freed.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ConnectionFree
(
    OCI_Connection* con
);

/**
 * @brief
 * Check if the given connection is still active
 *
 * @param con - Connection handle
 *
 * @return
 * TRUE if the connection is still active, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ConnectionIsAlive
(
    OCI_Connection* con
);

/**
 * @brief
 * Return the pointer to user data previously associated with the given handle
 *
 * @param handle - Handle to OCILIB object
 *
 * @return
 * The user data pointer, or NULL if none was previously set.
 *
 * Ownership: borrowed — the returned pointer is the non-owned application pointer previously stored on the handle.
 */

OCI_SYM_PUBLIC void* OCI_API OCI_HandleGetUserData
(
    void* handle
);

/**
 * @brief
 * Associate a pointer to user data with the given handle
 *
 * @param handle - Handle to OCILIB object
 * @param data   - User data pointer
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_HandleSetUserData
(
    void* handle,
    void* data
);

/**
 * @brief
 * Associate a tag with the given connection/session
 *
 * @param con - Connection handle
 * @param tag - User tag string
 *
 * @note
 * This function is intended for connections retrieved from a session pool.
 * See OCI_PoolGetConnection() for more details.
 *
 * @note
 * To remove the tag from a session, call OCI_ConnectionSetSessionTag() with the 'tag' parameter set to NULL.
 *
 * @warning
 * No error is raised if the connection is a standalone connection or was retrieved from a
 * connection pool.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ConnectionSetSessionTag
(
    OCI_Connection * con,
    const OCI_Char * tag
);

/**
 * @brief
 * Return the tag associated with the given connection
 *
 * @param con - Connection handle
 *
 * @return
 * The session tag string, or NULL if no tag has been set.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Connection handle. Do not free or modify it.
 * It remains valid until OCI_ConnectionSetSessionTag() is called on it or OCI_ConnectionFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ConnectionGetSessionTag
(
    OCI_Connection* con
);

/**
 * @brief
 * Return the name of the connected database or service name
 *
 * @param con - Connection handle
 *
 * @return
 * The database/service name string, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Connection handle. Do not free or modify it.
 * It remains valid until OCI_ConnectionFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ConnectionGetConnectionString
(
    OCI_Connection* con
);

/**
 * @brief
 * Return the user name of the currently logged-in session
 *
 * @param con - Connection handle
 *
 * @return
 * The user name string, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Connection handle. Do not free or modify it.
 * It remains valid until OCI_ConnectionFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ConnectionGetUserName
(
    OCI_Connection* con
);

/**
 * @brief
 * Change the password of the currently logged-in user
 *
 * @param con      - Connection handle
 * @param password - New password
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ConnectionChangePassword
(
    OCI_Connection * con,
    const OCI_Char * password
);

/**
 * @brief
 * Return the current session mode
 *
 * @param con - Connection handle
 *
 * @return
 * The session mode. See OCI_ConnectionCreate() for possible values.
 *
 */

OCI_SYM_PUBLIC OCI_SessionMode OCI_API OCI_ConnectionGetSessionMode
(
    OCI_Connection* con
);

/**
 * @brief
 * Return the connected database server version string (server banner), as reported by SQL*Plus
 *
 * @param con - Connection handle
 *
 * @return
 * The server version banner string, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Connection handle. Do not free or modify it.
 * It remains valid until OCI_ConnectionFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ConnectionGetServerVersionString
(
    OCI_Connection* con
);

/**
 * @brief
 * Return the major version number of the connected database server
 *
 * @param con - Connection handle
 *
 * @return
 * Version number or 0 on failure
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ConnectionGetServerMajorVersion
(
    OCI_Connection* con
);

/**
 * @brief
 * Return the minor version number of the connected database server
 *
 * @param con - Connection handle
 *
 * @return
 * Version number or 0 on failure
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ConnectionGetServerMinorVersion
(
    OCI_Connection* con
);

/**
 * @brief
 * Return the revision version number of the connected database server
 *
 * @param con - Connection handle
 *
 * @return
 * Version number or 0 on failure
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ConnectionGetServerRevisionVersion
(
    OCI_Connection* con
);

/**
 * @brief
 * Set the format string for implicit string conversions of the given type
 *
 * @param env    - Environment handle
 * @param type   - Type of format
 * @param format - Format string
 *
 * When a string conversion is needed, OCILIB searches for a valid format in the following order:
 * 1. Library-level format.
 * 2. Built-in default format.
 *
 * @note
 * Possible values for parameter 'type':
 *
 * - OCI_FMT_DATE          : Format for converting DATE to string.
 * - OCI_FMT_TIMESTAMP     : Format for converting TIMESTAMP and TIMESTAMP WITH LOCAL TIME ZONE to string.
 * - OCI_FMT_TIMESTAMP_TZ  : Format for converting TIMESTAMP WITH TIME ZONE to string.
 * - OCI_FMT_NUMERIC       : Format for converting numeric types to string.
 * - OCI_FMT_BINARY_DOUBLE : Format for converting BINARY_DOUBLE to string.
 * - OCI_FMT_BINARY_FLOAT  : Format for converting BINARY_FLOAT to string.
 *
 * @note
 * Default format values:
 * - OCI_FMT_DATE          : OCI_STRING_FORMAT_DATE
 * - OCI_FMT_TIMESTAMP     : OCI_STRING_FORMAT_TIMESTAMP
 * - OCI_FMT_TIMESTAMP_TZ  : OCI_STRING_FORMAT_TIMESTAMP_TZ
 * - OCI_FMT_NUMERIC       : OCI_STRING_FORMAT_NUMERIC
 * - OCI_FMT_BINARY_DOUBLE : OCI_STRING_FORMAT_BINARY_DOUBLE
 * - OCI_FMT_BINARY_FLOAT  : OCI_STRING_FORMAT_BINARY_FLOAT
 *
 * @note
 * Conversions are performed by Oracle built-in functions whenever possible.
 * For DATE, TIMESTAMP, and numeric types, refer to the Oracle SQL TO_CHAR() function documentation.
 * For BINARY_DOUBLE and BINARY_FLOAT, refer to the C Standard Library printf() family documentation.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_EnvironmentSetFormat
(
    OCI_Environment *env,
    OCI_FormatType   type,
    const OCI_Char  *format
);

/**
 * @brief
 * Return the format string for implicit string conversions of the given type
 *
 * @param env    - Environment handle
 * @param type   - Type of format
 *
 * @note
 * See OCI_EnvironmentSetFormat() for possible values of the 'type' parameter.
 *
 * @return
 * The format string for the specified type, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Environment handle. Do not free or modify it.
 * It remains valid until OCI_EnvironmentSetFormat() is called for the same format type or OCI_EnvironmentFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_EnvironmentGetFormat
(
    OCI_Environment *env,
    OCI_FormatType   type
);

/**
 * @brief
 * Return the current transaction associated with the connection
 *
 * @param con - Connection handle
 *
 * @note
 * Since version 3.9.4, no default transaction object is created for new connections.
 *
 * @return
 * The transaction handle, or NULL if no transaction is associated with the connection.
 *
 * Ownership: borrowed — the returned handle belongs to its parent or owner object; do not free it. It remains valid only while that owner is alive.
 */

OCI_SYM_PUBLIC OCI_Transaction* OCI_API OCI_ConnectionGetTransaction
(
    OCI_Connection* con
);

/**
 * @brief
 * Associate a transaction with a connection
 *
 * @param con   - Connection handle
 * @param trans - Transaction handle to assign
 *
 * @note
 * The current transaction (if any) is automatically stopped, but the newly assigned
 * transaction is not started or resumed.
 *
 * @warning
 * Do not assign a transaction object to a connection retrieved from a session pool.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ConnectionSetTransaction
(
    OCI_Connection * con,
    OCI_Transaction* trans
);

/**
 * @brief
 * Return the highest Oracle version supported by the connection
 *
 * @param con - Connection handle
 *
 * @note
 * The highest supported version is the lower of the client and server versions.
 *
 * @return
 * One of the OCI version constants (e.g., OCI_8_0, OCI_9_2, OCI_10_1, OCI_11_2,
 * OCI_12_1, OCI_18_3, etc.), or OCI_UNKNOWN on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ConnectionGetVersion
(
    OCI_Connection* con
);

/**
 * @brief
 * Set tracing information on the session of the given connection
 *
 * @param con   - Connection handle
 * @param trace - Trace type
 * @param value - Trace content string
 *
 * Stores trace information on the given connection session.
 * This information:
 * - Is recorded in the system views V$SESSION and/or V$SQL_MONITOR.
 * - Can be used for application monitoring and diagnostics.
 *
 * @note
 * Possible values for parameter 'trace':
 *
 * - OCI_TRC_IDENTITY  : User-defined identifier. Recorded in V$SESSION.CLIENT_IDENTIFIER.
 * - OCI_TRC_MODULE    : Current module name. Recorded in V$SESSION.MODULE.
 * - OCI_TRC_ACTION    : Current action within the module. Recorded in V$SESSION.ACTION.
 * - OCI_TRC_DETAIL    : Additional client information. Recorded in V$SESSION.CLIENT_INFO.
 * - OCI_TRC_OPERATION : Database operation name. Recorded in V$SQL_MONITOR.DBOP_NAME.
 *
 * @warning
 * The V$SESSION view is updated on Oracle versions >= 10gR1.
 * The V$SQL_MONITOR view is updated on Oracle versions >= 12cR1.
 *
 * @warning
 * Oracle limits the size of trace content:
 *
 * - OCI_TRC_IDENTITY  : 64 bytes
 * - OCI_TRC_MODULE    : 48 bytes
 * - OCI_TRC_ACTION    : 32 bytes
 * - OCI_TRC_DETAIL    : 64 bytes
 * - OCI_TRC_OPERATION : 32 bytes
 *
 * OCILIB truncates input values to match these limits.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ConnectionSetTrace
(
    OCI_Connection * con,
    OCI_TraceType    trace,
    const OCI_Char * value
);

/**
 * @brief
 * Return the current trace value for the given trace type from the connection
 *
 * @param con   - Connection handle
 * @param trace - Trace type
 *
 * @note
 * See OCI_ConnectionSetTrace() for possible values of the 'trace' parameter.
 *
 * @return
 * The trace string value, or NULL if not set or on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Connection handle. Do not free or modify it.
 * It remains valid until OCI_ConnectionSetTrace() is called on it or OCI_ConnectionFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ConnectionGetTrace
(
    OCI_Connection* con,
    OCI_TraceType   trace
);

/**
 * @brief
 * Perform a round-trip call to the server to verify that the connection and server are active
 *
 * @param con - Connection handle
 *
 * @warning
 * This feature requires Oracle 10g or later.
 * For earlier versions, the function returns FALSE without raising an exception.
 *
 * @return
 * TRUE if the connection is still alive, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ConnectionPing
(
    OCI_Connection* con
);

/**
 * @brief
 * Set a given timeout for OCI calls that require server round-trips to the given database
 *
 * @param con   - Connection handle
 * @param type  - Type of timeout to set
 * @param value - Timeout in milliseconds
 *
 * Possible values for parameter 'type':
 * - OCI_NTO_SEND
 *   - Time to wait for send operations completion to the database server
 *   - Requires Oracle 12cR1 client
 * - OCI_NTO_RECEIVE
 *   - Time to wait for read operations completion from the database server
 *   - Requires Oracle 12cR1 client
 * - OCI_NTO_CALL
 *   - Time to wait for a database round-trip to complete ( Client processing is not taken into account)
 *   - Requires Oracle 18c client
 *
 * The OCI client raises a timeout-related error when a given timeout is reached.
 *
 * @note
 * To disable a given timeout, pass the value 0.
 *
 * @warning
 * The OCI client applies the following precedence rules for timeouts:
 *   - 1. Timeout set using OCI_NTO_CALL (all other timeouts are discarded).
 *   - 2. Timeouts set using OCI_NTO_SEND and/or OCI_NTO_RECEIVE.
 *   - 3. Timeouts set in the sqlnet.ora file.
 *
 * Summary:
 *
 * FLAG            | Min. Version | OCI Error raised | OCI Error description          | sqlnet.ora equivalent |
 * --------------- | ------------ | ---------------- | ------------------------------ | --------------------- |
 * OCI_NTO_SEND    | OCI_12_1     | ORA-12608        | TNS: Send timeout occurred     | SQLNET.SEND_TIMEOUT   |
 * OCI_NTO_RECEIVE | OCI_12_1     | ORA-12609        | TNS: Receive timeout occurred  | SQLNET.RECV_TIMEOUT   |
 * OCI_NTO_CALL    | OCI_18_1     | ORA-03136        | Inbound connection timed out   |         ---           |
 *
 * @warning
 * Returns FALSE without raising an exception if the Oracle client does not support the given flag.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ConnectionSetTimeout
(
    OCI_Connection* con,
    OCI_TimeoutType type,
    OCI_UInt32      value
);

/**
 * @brief
 * Return the requested timeout value for OCI calls that require server round-trips
 *
 * @param con   - Connection handle
 * @param type  - Type of timeout
 *
 * @note
 * See OCI_ConnectionSetTimeout() for possible values of the 'type' parameter.
 *
 * @return
 * The timeout value in milliseconds if supported, otherwise 0.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ConnectionGetTimeout
(
    OCI_Connection* con,
    OCI_TimeoutType type
);

/**
 * @brief
 * Return the Oracle server database name of the connected database
 *
 * @param con - Connection handle
 *
 * @warning
 * This feature requires Oracle 10gR2 or later.
 * For earlier versions, the function returns NULL without raising an exception.
 *
 * @return
 * The database name string, or NULL on failure or if not supported.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Connection handle. Do not free or modify it.
 * It remains valid until OCI_ConnectionFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ConnectionGetDatabaseName
(
    OCI_Connection* con
);

/**
 * @brief
 * Return the Oracle server instance name of the connected database
 *
 * @param con - Connection handle
 *
 * @warning
 * This feature requires Oracle 10gR2 or later.
 * For earlier versions, the function returns NULL without raising an exception.
 *
 * @return
 * The instance name string, or NULL on failure or if not supported.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Connection handle. Do not free or modify it.
 * It remains valid until OCI_ConnectionFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ConnectionGetInstanceName
(
    OCI_Connection* con
);

/**
 * @brief
 * Return the Oracle server service name of the connected database
 *
 * @param con - Connection handle
 *
 * @warning
 * This feature requires Oracle 10gR2 or later.
 * For earlier versions, the function returns NULL without raising an exception.
 *
 * @return
 * The service name string, or NULL on failure or if not supported.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Connection handle. Do not free or modify it.
 * It remains valid until OCI_ConnectionFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ConnectionGetServiceName
(
    OCI_Connection* con
);

/**
 * @brief
 * Return the Oracle server machine name of the connected database
 *
 * @param con - Connection handle
 *
 * @warning
 * This feature requires Oracle 10gR2 or later.
 * For earlier versions, the function returns NULL without raising an exception.
 *
 * @return
 * The server machine name string, or NULL on failure or if not supported.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Connection handle. Do not free or modify it.
 * It remains valid until OCI_ConnectionFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ConnectionGetServerName
(
    OCI_Connection* con
);

/**
 * @brief
 * Return the Oracle server domain name of the connected database
 *
 * @param con - Connection handle
 *
 * @warning
 * This feature requires Oracle 10gR2 or later.
 * For earlier versions, the function returns NULL without raising an exception.
 *
 * @return
 * The domain name string, or NULL on failure or if not supported.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Connection handle. Do not free or modify it.
 * It remains valid until OCI_ConnectionFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ConnectionGetDomainName
(
    OCI_Connection* con
);

/**
 * @brief
 * Return the date and time (Timestamp) at which the server instance was started
 *
 * @param con - Connection handle
 *
 * @warning
 * This feature requires Oracle 10gR2 or later.
 * For earlier versions, the function returns NULL without raising an exception.
 *
 * @return
 * A timestamp handle representing the instance start time, or NULL on failure or if not supported.
 *
 * Ownership: borrowed — the returned timestamp belongs to the connection; do not free it. It remains valid until the connection is freed.
 */

OCI_SYM_PUBLIC OCI_Timestamp* OCI_API OCI_ConnectionGetInstanceStartTime
(
    OCI_Connection* con
);

/**
 * @brief
 * Check if the given connection supports Transparent Application Failover (TAF) events
 *
 * @param con - Connection handle
 *
 * @warning
 * This feature requires Oracle 10gR2 or later.
 * For earlier versions, the function returns FALSE without raising an exception.
 *
 * @return
 * TRUE if the connection supports TAF events, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ConnectionIsTAFCapable
(
    OCI_Connection* con
);

/**
 * @brief
 * Set the Transparent Application Failover (TAF) user handler
 *
 * @param con     - Connection handle
 * @param handler - Pointer to the TAF handler procedure (see OCI_TAFHandler)
 * @param ctx     - User context pointer passed back to the TAF handler (optional)
 *
 * @warning
 * This feature requires Oracle 10gR2 or later.
 * For earlier versions, the function returns FALSE without raising an exception.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ConnectionSetTAFHandler
(
    OCI_Connection * con,
    OCI_TAFHandler   handler,
    void            *ctx
);

/**
 * @brief
 * Return the maximum number of statements to keep in the statement cache
 *
 * @param con  - Connection handle
 *
 * @note
 * The default value is 20 (as documented by Oracle).
 *
 * @warning
 * Requires Oracle Client 9.2 or later.
 *
 * @return
 * The maximum number of cached statements.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ConnectionGetStatementCacheSize
(
    OCI_Connection* con
);

/**
 * @brief
 * Set the maximum number of statements to keep in the statement cache
 *
 * @param con   - Connection handle
 * @param value - Maximum number of statements in the cache
 *
 * @warning
 * Requires Oracle Client 9.2 or later.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ConnectionSetStatementCacheSize
(
    OCI_Connection* con,
    OCI_UInt32      value
);

/**
 * @brief
 * Return the default LOB prefetch buffer size for the connection
 *
 * @param con  - Connection handle
 *
 * @warning
 * Requires Oracle Client AND Server 11gR1 or later.
 *
 * @note
 * The prefetch size unit is:
 * - Number of bytes for BLOBs and BFILEs.
 * - Number of characters for CLOBs.
 *
 * @note
 * The default value is 0 (prefetching disabled).
 *
 * @return
 * The prefetch buffer size, or 0 if prefetching is disabled.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ConnectionGetDefaultLobPrefetchSize
(
    OCI_Connection* con
);

/**
 * @brief
 * Enable or disable prefetching for all LOBs fetched in the connection
 *
 * @param con   - Connection handle
 * @param value - Default prefetch buffer size
 *
 * @note
 * If parameter 'value':
 * - Is 0, prefetching is disabled for all LOBs fetched in the connection.
 * - Is greater than 0, prefetching is enabled with the specified buffer size.
 *
 * @note
 * LOB prefetching is disabled by default.
 *
 * @warning
 * Requires Oracle Client AND Server 11gR1 or later.
 *
 * @note
 * The prefetch size unit is:
 * - Number of bytes for BLOBs and BFILEs.
 * - Number of characters for CLOBs.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ConnectionSetDefaultLobPrefetchSize
(
    OCI_Connection* con,
    OCI_UInt32      value
);

/**
 * @brief
 * Return the maximum number of SQL statements that can be opened in one session
 *
 * @param con  - Connection handle
 *
 * @warning
 * Requires Oracle Client AND Server 12cR1 or later.
 *
 * @note
 * The returned value corresponds to the 'open_cursors' database parameter from the server's parameter file.
 *
 * @return
 * The maximum number of open cursors, or 0 if the client and server versions are earlier than 12cR1.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ConnectionGetMaxCursors
(
    OCI_Connection* con
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiPools Oracle Pools
  * @{
  *
  * OCILIB supports the connection and session pooling features introduced
  * in Oracle 9i.
  *
  * The following descriptions are adapted from the Oracle Call Interface Programmer's Guide:
  *
  * @par Connection pools (from Oracle Call Interface Programmer's Guide)
  *
  * Connection pooling is the use of a group (the pool) of reusable physical connections
  * by several sessions, in order to balance loads. The management of the pool is done
  * by OCI, not the application. Applications that can use connection pooling include
  * middle-tier applications for Web application servers and e-mail servers.
  *
  * @par Session Pools (from Oracle Call Interface Programmer's Guide)
  *
  * Session pooling means that the application will create and maintain a group of stateless
  * sessions to the database. These sessions will be handed over to thin clients as requested.
  * If no sessions are available, a new one may be created. When the client is done with
  * the session, the client will release it to the pool. Thus, the number of sessions in
  * the pool can increase dynamically.
  *
  * @note
  * OCILIB supports homogeneous session pools and heterogeneous acquisition through
  * session pools created without base credentials. Per acquisition credentials,
  * proxy identities, and sharding keys are validated as documented for
  * OCI_PoolGetConnection().
  *
  * @par When using Pools (from Oracle Call Interface Programmer's Guide)
  *
  * If database sessions are not reusable by mid-tier threads (that is, they are stateful)
  * and the number of back-end server processes may cause scaling problems on the database,
  * use OCI connection pooling.
  *
  * If database sessions are reusable by mid-tier threads (that is, they are stateless)
  * and the number of back-end server processes may cause scaling problems on the database,
  * use OCI session pooling.
  *
  * If database sessions are not reusable by mid-tier threads (that is, they are stateful)
  * and the number of back-end server processes will never be large enough to potentially
  * cause any scaling issue on the database, there is no need to use any pooling mechanism.
  *
  * @par Example
  * @include pool.c
  *
 */

/**
   * @brief
   * Create an Oracle pool of connections or sessions
   *
   * @param auth - Authentication information handle providing the pool base credentials.
   *                 The pool is created in the environment the handle belongs to
   * @param db   - Oracle Service Name (or NULL for the default local database)
   * @param type     - Type of pool
   * @param min_con  - Minimum number of connections/sessions that can be opened
   * @param max_con  - Maximum number of connections/sessions that can be opened
   * @param incr_con - Increment for connections/sessions to be opened when the pool needs to grow
   *
   * Possible values for parameter 'type':
   * - OCI_POOL_CONNECTION : Connection pool.
   * - OCI_POOL_SESSION    : Session pool.
   *
   * The session mode is a pool wide property supplied on the authentication
   * information handle (OCI_AuthInfoSetSessionMode()):
   * - OCI_SESSION_DEFAULT : Standard user session.
   * - OCI_SESSION_SYSDBA  : SYSDBA privileged session (session pools only).
   *
   * @note
   * External credentials are supported by supplying an authentication information
   * handle without credentials.
   *
   * @note
   * The pool copies the base credentials during the call:
   * the authentication information handle can be freed with OCI_AuthInfoFree()
   * as soon as this function returns.
   * Sharding keys and proxy client identity are supplied per acquired connection
   * through OCI_PoolGetConnection(), not at pool creation.
   *
   * @return
   * Pool handle on success, or NULL on failure.
   *
   * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Pool* OCI_API OCI_PoolCreate
(
    OCI_AuthInfo   *auth,
    const OCI_Char *db,
    OCI_PoolType    type,
    OCI_UInt32      min_con,
    OCI_UInt32      max_con,
    OCI_UInt32      incr_con
);

/**
 * @brief
 * Destroy a pool object
 *
 * @param pool - Pool handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_PoolFree
(
    OCI_Pool *pool
);

/**
 * @brief
 * Get a connection from the pool
 *
 * @param pool - Pool handle
 * @param tag  - User tag string (optional, NULL for untagged session)
 * @param auth - Per connection authentication material (optional, NULL to use
 *               the pool base credentials)
 *
 * @par Session Tagging
 *
 * Session pools support session tagging, which allows sessions to be labeled
 * with a string identifier. When a session is returned to the pool, it retains
 * its tag. When requesting a connection from the pool, you can request a session
 * with a specific tag. If a matching tagged session is available, it is returned.
 * Otherwise, an untagged session is returned if available.
 * Use OCI_ConnectionGetSessionTag() to determine whether the returned connection is tagged.
 *
 * As described in the Oracle Call Interface Programmer's Guide:
 *
 *  "The tags provide a way for users to customize sessions in the pool.
 *   A client may get a default or untagged session from a pool, set certain
 *   attributes on the session (such as NLS settings), and return the session
 *   to the pool, labeling it with an appropriate tag.
 *   The user may request a session with the same tags in order to have a
 *   session with the same attributes."
 *
 * @par Per acquisition authentication material
 *
 * The authentication information handle is the complete session configuration
 * object: the pool carries the shared part (base credentials, session mode)
 * while the per acquisition handle carries the session specific part. When
 * provided, its material is merged over the pool base configuration. Three
 * kinds of material are meaningful at acquisition time:
 *
 * - proxy client identity (OCI_AuthInfoSetProxyClientName() and related):
 *   the core n-tier pattern. The pool holds the application server physical
 *   connections and each acquired session multiplexes a different end-user
 *   identity. This is the primary purpose of heterogeneous session pools,
 *   which is why proxy client identity cannot be set at pool creation
 * - sharding keys (OCI_AuthInfoSetShardingKeys()): shard routing directives
 *   are inherently per acquisition, each acquired session can target
 *   different shards
 * - user/password overrides (OCI_AuthInfoSetCredentials()): heterogeneous
 *   identity acquisition. Only meaningful for session pools created without
 *   base credentials: connection pools are homogeneous, and session pools
 *   created with base credentials ignore acquisition credentials (Oracle
 *   silently connects as the pool base user instead), both rejected with an
 *   error
 *
 * Any other material (token authentication, session mode, proxy connection)
 * is pool wide or unsupported for pooled sessions and must not be set on the
 * per acquisition handle.
 *
 * @note
 * Ownership: retained copy — authentication material needed by the operation is copied independently:
 * the authentication information handle can be freed with OCI_AuthInfoFree()
 * as soon as this function returns.
 * Sharding keys referenced by the handle must remain valid until this
 * function returns.
 *
 * @note
 * In a threaded environment, distinct connections may be checked out and used
 * concurrently by different threads; checkout/return is also the idiomatic
 * cross-thread handoff mechanism. See @ref concurrency.
 *
 * @return
 * Connection handle on success, or NULL on failure.
 *
 */

OCI_SYM_PUBLIC OCI_Connection* OCI_API OCI_PoolGetConnection
(
    OCI_Pool       *pool,
    const OCI_Char *tag,
    OCI_AuthInfo   *auth
);

/**
 * @brief
 * Get the idle timeout for connections/sessions in the pool
 *
 * @param pool - Pool handle
 *
 * @note
 * Connections/sessions that remain idle for more than this time value (in seconds) are terminated.
 *
 * @note
 * Timeout is not available for the internal pooling implementation (client < 9i).
 *
 * @return
 * The idle timeout value in seconds.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_PoolGetTimeout
(
    OCI_Pool* pool
);

/**
 * @brief
 * Set the connections/sessions idle timeout
 *
 * @param pool  - Pool handle
 * @param value - Timeout value in seconds
 *
 * @note
 * Connections/sessions that remain idle for more than this time value (in seconds) are terminated.
 *
 * @note
 * This function has no effect if pooling is internally implemented (client < 9i).
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_PoolSetTimeout
(
    OCI_Pool * pool,
    OCI_UInt32 value
);

/**
 * @brief
 * Get the waiting mode used when no more connections/sessions are available
 * from the pool
 *
 * @param pool - Pool handle
 *
 * @return
 * - FALSE to wait for an available object if the pool is saturated
 * - TRUE to not wait for an available object
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_PoolGetNoWait
(
    OCI_Pool* pool
);

/**
 * @brief
 * Set the waiting mode used when no more connections/sessions are available
 * from the pool
 *
 * @param pool  - Pool handle
 * @param value - Wait mode
 *
 * @note
 * Possible values:
 * - FALSE : Wait for an available connection/session if the pool is saturated.
 * - TRUE  : Return immediately with an error if no connection/session is available.
 *
 * @note
 * The default pool behavior is to wait for available connections.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_PoolSetNoWait
(
    OCI_Pool  * pool,
    OCI_Boolean value
);

/**
 * @brief
 * Return the current number of busy connections/sessions
 *
 * @param pool - Pool handle
 *
 * @return
 * The number of connections/sessions currently in use.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_PoolGetBusyCount
(
    OCI_Pool* pool
);

/**
 * @brief
 * Return the current number of opened connections/sessions
 *
 * @param pool - Pool handle
 *
 * @return
 * The total number of connections/sessions currently opened (busy + idle).
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_PoolGetOpenedCount
(
    OCI_Pool* pool
);

/**
 * @brief
 * Return the minimum number of connections/sessions that can be opened to the database
 *
 * @param pool - Pool handle
 *
 * @return
 * The minimum pool size.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_PoolGetMin
(
    OCI_Pool* pool
);

/**
 * @brief
 * Return the maximum number of connections/sessions that can be opened to the database
 *
 * @param pool - Pool handle
 *
 * @return
 * The maximum pool size.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_PoolGetMax
(
    OCI_Pool* pool
);

/**
 * @brief
 * Return the increment for connections/sessions to be opened to the database when the pool
 * needs to grow
 *
 * @param pool - Pool handle
 *
 * @return
 * The pool increment value.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_PoolGetIncrement
(
    OCI_Pool* pool
);

/**
 * @brief
 * Return the maximum number of statements to keep in the pool statement cache
 *
 * @param pool - Pool handle
 *
 * @note
 * The default value is 20 (as documented by Oracle).
 *
 * @return
 * The maximum number of cached statements.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_PoolGetStatementCacheSize
(
    OCI_Pool* pool
);

/**
 * @brief
 * Set the maximum number of statements to keep in the pool statement cache
 *
 * @param pool  - Pool handle
 * @param value - Maximum number of statements in the cache
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_PoolSetStatementCacheSize
(
    OCI_Pool * pool,
    OCI_UInt32 value
);

/**
 * @}
 */

/**
 * @defgroup OcilibCApiSharding Oracle Sharding
 * @{
 *
 * Oracle Sharding (Oracle 12cR2 and later) is a database scaling technique
 * based on horizontal partitioning of data across multiple databases
 * (shards). Each shard holds a portion of the data and the set of shards
 * appears to the application as a single logical database.
 *
 * When connecting to a sharded database, an application can supply a
 * sharding key (and an optional super sharding key) so that the OCI client
 * routes the connection request to the shard(s) holding the data matching
 * the key values.
 *
 * A sharding key is built using an OCI_ShardingKey object:
 *
 * - Create it with OCI_ShardingKeyCreate()
 * - Append key column values, in key declaration order, using the
 *   OCI_ShardingKeyAdd*() functions
 * - Pass it through OCI_AuthInfo (sharding_key / sharding_super_key fields)
 *   to OCI_ConnectionCreate() or OCI_PoolGetConnection()
 * - Release it with OCI_ShardingKeyFree()
 *
 * The routing itself is performed by Oracle during connection establishment;
 * OCILIB only supplies the key values.
 *
 * Key column values are supplied using the OCILIB type matching the Oracle
 * key column family:
 *
 * - character key columns: OCI_ShardingKeyAddString()
 * - numeric key columns: OCI_ShardingKeyAddNumber() (all numeric key column
 *   types are supplied as Oracle NUMBER values)
 * - DATE key columns: OCI_ShardingKeyAddDate()
 * - TIMESTAMP key columns: OCI_ShardingKeyAddTimestamp()
 * - RAW key columns: OCI_ShardingKeyAddRaw()
 *
 * @note
 * Sharding key objects are independent from connections: they are created
 * against an environment handle, can be reused across multiple connections
 * and reset with OCI_ShardingKeyReset().
 *
 * @note
 * Ownership: owned — release the sharding key handle with
 * OCI_ShardingKeyFree() when no longer needed.
 *
 */

/**
 * @brief
 * Create a sharding key object
 *
 * @param env - Environment handle
 *
 * @note
 * Ownership: owned — release the returned object with OCI_ShardingKeyFree().
 *
 * @return
 * A new sharding key handle on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 *
 */

OCI_SYM_PUBLIC OCI_ShardingKey* OCI_API OCI_ShardingKeyCreate
(
    OCI_Environment *env
);

/**
 * @brief
 * Free a sharding key object
 *
 * @param skey - Sharding key handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ShardingKeyFree
(
    OCI_ShardingKey *skey
);

/**
 * @brief
 * Reset a sharding key object
 *
 * @param skey - Sharding key handle
 *
 * @note
 * All column values previously added to the key are discarded.
 * The key object can then be populated again and reused across
 * subsequent sharded connections.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ShardingKeyReset
(
    OCI_ShardingKey *skey
);

/**
 * @brief
 * Add a string column value to a sharding key
 *
 * @param skey  - Sharding key handle
 * @param value - String value
 *
 * @note
 * Columns must be added in the declaration order of the sharding key.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ShardingKeyAddString
(
    OCI_ShardingKey *skey,
    const OCI_Char  *value
);

/**
 * @brief
 * Add a NUMBER column value to a sharding key
 *
 * @param skey  - Sharding key handle
 * @param value - OCI_Number value
 *
 * @note
 * Columns must be added in the declaration order of the sharding key.
 * All numeric key column types (NUMBER, INTEGER, FLOAT, ...) are mapped
 * to Oracle NUMBER values.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ShardingKeyAddNumber
(
    OCI_ShardingKey *skey,
    OCI_Number      *value
);

/**
 * @brief
 * Add a DATE column value to a sharding key
 *
 * @param skey  - Sharding key handle
 * @param value - OCI_Date value
 *
 * @note
 * Columns must be added in the declaration order of the sharding key.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ShardingKeyAddDate
(
    OCI_ShardingKey *skey,
    OCI_Date        *value
);

/**
 * @brief
 * Add a TIMESTAMP column value to a sharding key
 *
 * @param skey  - Sharding key handle
 * @param value - OCI_Timestamp value
 *
 * @note
 * Columns must be added in the declaration order of the sharding key.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ShardingKeyAddTimestamp
(
    OCI_ShardingKey *skey,
    OCI_Timestamp   *value
);

/**
 * @brief
 * Add a RAW column value to a sharding key
 *
 * @param skey  - Sharding key handle
 * @param value - Buffer containing the raw value
 * @param size  - Size in bytes of the buffer
 *
 * @note
 * Columns must be added in the declaration order of the sharding key.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ShardingKeyAddRaw
(
    OCI_ShardingKey *skey,
    const void      *value,
    OCI_UInt32       size
);

/**
 * @brief
 * Return the base64 representation of a sharding key
 *
 * @param skey - Sharding key handle
 *
 * @return
 * The base64 encoded representation of the sharding key values, or NULL
 * on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_ShardingKey handle. Do not free or modify it.
 * It remains valid until the next OCI_ShardingKeyToText(), OCI_ShardingKeyReset() or OCI_ShardingKeyFree() call on the same handle.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ShardingKeyToText
(
    OCI_ShardingKey *skey
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiTransactions Managing transactions
  * @{
  *
  * OCILIB supports both local and global transactions.
  *
  * Local transactions are implicit within connection objects and require no
  * specific API call or programming step to use.
  *
  * To control changes made in the database:
  *
  * - OCI_ConnectionCommit() validates current pending modifications.
  * - OCI_ConnectionRollback() discards current pending modifications.
  *
  * OCILIB also supports an 'Auto Commit' mode that performs an implicit commit
  * after every statement execution.
  *
  * @note
  * Commit and rollback operations are executed within a connection context, not directly
  * on a transaction object.
  *
  * @warning
  * Global transactions are optional and are designed for distributed or global
  * transaction environments.
  *
  * OCILIB supports them by:
  *
  * - Explicitly creating/destroying transaction objects.
  * - Explicitly starting/stopping/resuming transactions.
  * - Preparing transactions for two-phase commit.
  *
 */

/**
   * @brief
   * Commit current pending changes
   *
   * @param con - Connection handle
   *
   * @return
   * TRUE on success, otherwise FALSE.
   *
    */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ConnectionCommit
(
    OCI_Connection* con
);

/**
 * @brief
 * Roll back current pending changes
 *
 * @param con - Connection handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ConnectionRollback
(
    OCI_Connection* con
);

/**
 * @brief
 * Enable or disable auto-commit mode
 *
 * When enabled, all pending changes are automatically committed after every
 * successful statement execution.
 *
 * @param con    - Connection handle
 * @param enable - TRUE to enable auto-commit, FALSE to disable it
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ConnectionSetAutoCommit
(
    OCI_Connection* con,
    OCI_Boolean     enable
);

/**
 * @brief
 * Return the current auto-commit mode status
 *
 * @param con - Connection handle
 *
 * @return
 * TRUE if auto-commit mode is enabled, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ConnectionGetAutoCommit
(
    OCI_Connection* con
);

/**
 * @brief
 * Create a new global transaction or a serializable/read-only local transaction
 *
 * @param con     - Connection handle
 * @param timeout - Time (in seconds) that a transaction stays inactive after being stopped
 * @param mode    - Transaction mode
 * @param pxid    - Pointer to a global transaction identifier structure (XID)
 *
 * @note
 * Possible values for parameter 'mode':
 *
 * - Global transactions:
 *      - OCI_TRS_NEW          : Start a new, tightly coupled and migratable branch (default).
 *      - OCI_TRS_TIGHT        : Explicitly specify a tightly coupled branch.
 *      - OCI_TRS_LOOSE        : Specify a loosely coupled branch.
 *
 * - Global and local transactions:
 *      - OCI_TRS_READONLY     : Start a read-only transaction.
 *      - OCI_TRS_READWRITE    : Start a read-write transaction.
 *      - OCI_TRS_SERIALIZABLE : Start a serializable transaction.
 *
 * @note
 * For local transactions, pass NULL for the 'pxid' parameter.
 *
 * @return
 * Transaction handle on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Transaction* OCI_API OCI_TransactionCreate
(
    OCI_Connection    * con,
    OCI_UInt32          timeout,
    OCI_TransactionMode mode,
    OCI_XID           * pxid
);

/**
 * @brief
 * Free a transaction object
 *
 * @param trans - Transaction handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TransactionFree
(
    OCI_Transaction* trans
);

/**
 * @brief
 * Start a global transaction
 *
 * @param trans - Transaction handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TransactionStart
(
    OCI_Transaction* trans
);

/**
 * @brief
 * Stop a global transaction
 *
 * @param trans - Transaction handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TransactionStop
(
    OCI_Transaction* trans
);

/**
 * @brief
 * Resume a stopped global transaction
 *
 * @param trans - Transaction handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TransactionResume
(
    OCI_Transaction* trans
);

/**
 * @brief
 * Prepare a global transaction for two-phase commit validation
 *
 * @param trans - Transaction handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TransactionPrepare
(
    OCI_Transaction* trans
);

/**
 * @brief
 * Cancel a previously prepared global transaction validation
 *
 * @param trans - Transaction handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TransactionForget
(
    OCI_Transaction* trans
);

/**
 * @brief
 * Return the global transaction mode
 *
 * @param trans - Transaction handle
 *
 * @note
 * See OCI_TransactionCreate() for possible values.
 *
 * @return
 * The transaction mode, or OCI_UNKNOWN if the input handle is NULL.
 *
 */

OCI_SYM_PUBLIC OCI_TransactionMode OCI_API OCI_TransactionGetMode
(
    OCI_Transaction* trans
);

/**
 * @brief
 * Return the global transaction timeout
 *
 * @param trans - Transaction handle
 *
 * @return
 * The transaction timeout in seconds, or 0 if the input handle is NULL.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_TransactionGetTimeout
(
    OCI_Transaction* trans
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiStatements Executing statements
  * @{
  *
  * Executing SQL statements or PL/SQL blocks with OCILIB follows a simple workflow:
  *
  * 1. Call OCI_StatementCreate() to allocate a statement handle.
  * 2. Prepare the SQL with OCI_StatementPrepare().
  * 3. Execute it with OCI_StatementExecutePrepared().
  *
  * Steps 2 and 3 can be combined into a single call using OCI_StatementExecute(),
  * which prepares and executes in one operation.
  *
  * To determine the number of rows affected by a DML statement, call OCI_StatementGetAffectedRows().
  *
  * When finished, release the statement and its resources with OCI_StatementFree().
  *
  * @note
  * A statement can be prepared once and executed multiple times (see the
  * Binding variables section for parameterized queries).
  *
  * @note
  * An OCI_Statement handle can be reused to prepare and execute different SQL and PL/SQL
  * statements as many times as needed.
  * For sequential SQL processing, a single statement handle is sufficient.
  *
  * @note
  * OCILIB supports nested levels of SQL statement processing.
  * An application can loop through the result set of statement A while executing
  * statement B and fetching from statement C at every iteration.
  *
  * @par Example
  * @include exec.c
  *
 */

/**
   * @brief
   * Create a statement object and return its handle
   *
   * @param con - Connection handle
   *
   * @return
   * A statement handle on success, or NULL on failure.
   *
   * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Statement* OCI_API OCI_StatementCreate
(
    OCI_Connection* con
);

/**
 * @brief
 * Free a statement and all resources associated with it (result sets, bind variables, etc.)
 *
 * @param stmt - Statement handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementFree
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Prepare a SQL statement or PL/SQL block
 *
 * @param stmt - Statement handle
 * @param sql  - SQL statement or PL/SQL block
 *
 * @note
 * Do not call this function for fetched statements (REF cursors).
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementPrepare
(
    OCI_Statement  * stmt,
    const OCI_Char * sql
);

/**
 * @brief
 * Execute a prepared SQL statement or PL/SQL block
 *
 * @param stmt - Statement handle
 *
 * @warning
 * If a SQL warning occurs while warnings are enabled on the environment:
 * - The function still returns TRUE.
 * - The warning triggers the global error handler with an OCI_Error whose OCI_ErrorGetType()
 *   returns OCI_ERR_TYPE_WARNING.
 * - OCI_GetLastError() returns the corresponding OCI_Error object.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementExecutePrepared
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Prepare and execute a SQL statement or PL/SQL block in a single call
 *
 * @param stmt - Statement handle
 * @param sql  - SQL statement or PL/SQL block
 *
 * @warning
 * If a SQL warning occurs while warnings are enabled on the environment:
 * - The function still returns TRUE.
 * - The warning triggers the global error handler with an OCI_Error whose OCI_ErrorGetType()
 *   returns OCI_ERR_TYPE_WARNING.
 * - OCI_GetLastError() returns the corresponding OCI_Error object.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementExecute
(
    OCI_Statement  * stmt,
    const OCI_Char * sql
);

/**
 * @brief
 * Execute the previously prepared statement and return its result set
 *
 * @param stmt - Statement handle
 *
 * @note
 * This call is equivalent to calling OCI_StatementExecutePrepared() followed by OCI_StatementGetResultset().
 *
 * @return
 * - The result set handle if the statement produces one.
 * - NULL if the execution failed or if the statement does not produce a result
 *   set. Call OCI_GetLastError() to distinguish an error from a statement
 *   legitimately returning no result set.
 *
 * Ownership: borrowed — the returned result set belongs to the statement; do not free it. It remains valid until the statement is freed or the result set is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Resultset* OCI_API OCI_StatementExecutePreparedAndGetResultset
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Prepare, execute a SQL statement or PL/SQL block and return its result set
 *
 * @param stmt - Statement handle
 * @param sql  - SQL statement or PL/SQL block
 *
 * @note
 * This call is equivalent to calling OCI_StatementExecute() followed by
 * OCI_StatementGetResultset().
 *
 * @return
 * - The result set handle if the statement produces one.
 * - NULL if the execution failed or if the statement does not produce a result
 *   set. Call OCI_GetLastError() to distinguish an error from a statement
 *   legitimately returning no result set.
 *
 * Ownership: borrowed — the returned result set belongs to the statement; do not free it. It remains valid until the statement is freed or the result set is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Resultset* OCI_API OCI_StatementExecuteAndGetResultset
(
    OCI_Statement  * stmt,
    const OCI_Char * sql
);

/**
 * @brief
 * Parse a SQL statement or PL/SQL block without executing it
 *
 * @param stmt - Statement handle
 * @param sql  - SQL statement or PL/SQL block
 *
 * @note
 * This function sends the SQL or PL/SQL command to the server for parsing only.
 * The command is not executed.
 * It is useful to validate whether a command is syntactically correct.
 *
 * @note
 * Internally, this function prepares the statement (via OCI_StatementPrepare()) and then
 * requests the Oracle server to parse it.
 * Calling OCI_StatementExecutePrepared() after OCI_StatementParse() will cause the server to re-parse the command.
 *
 * @warning
 * Avoid using OCI_StatementParse() unless you are only interested in the parsing result,
 * as the statement will be parsed again upon execution, resulting in unnecessary
 * server round-trips and reduced performance.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementParse
(
    OCI_Statement  * stmt,
    const OCI_Char * sql
);

/**
 * @brief
 * Describe the select list of a SQL SELECT statement without executing it
 *
 * @param stmt - Statement handle
 * @param sql  - SQL SELECT statement
 *
 * @note
 * This function sends the SELECT statement to the server to retrieve the
 * description of the select list only. The command is not executed.
 * Call OCI_StatementGetResultset() after OCI_StatementDescribe() to access the column
 * information of the SELECT list.
 *
 * @note
 * Internally, this function prepares the statement (via OCI_StatementPrepare()) and then
 * requests the Oracle server to describe the output SELECT list.
 * Calling OCI_StatementExecutePrepared() after OCI_StatementDescribe() will cause the server to parse
 * and describe the SQL statement again.
 *
 * @warning
 * Avoid using OCI_StatementDescribe() unless you are only interested in the result set
 * metadata, as the statement will be parsed again upon execution, resulting in
 * unnecessary server round-trips and reduced performance.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementDescribe
(
    OCI_Statement  * stmt,
    const OCI_Char * sql
);

/**
 * @brief
 * Return the last SQL or PL/SQL statement prepared or executed by the statement
 *
 * @param stmt - Statement handle
 *
 * @return
 * The SQL text string, or NULL if no statement has been prepared.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Statement handle. Do not free or modify it.
 * It remains valid until OCI_StatementPrepare(), OCI_StatementExecutePrepared() or OCI_StatementExecute() is called on it, or OCI_StatementFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_StatementGetSql
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Return the SQL_ID of the statement as assigned by the server
 *
 * @param stmt - Statement handle
 *
 * @note
 * The statement must be executed before calling this function.
 *
 * @warning
 * Requires Oracle 12cR2 or later (both client and server).
 * For earlier versions, the function returns NULL.
 *
 * @return
 * The SQL_ID string, or NULL if not available.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Statement handle. Do not free or modify it.
 * It remains valid until OCI_StatementPrepare(), OCI_StatementExecutePrepared() or OCI_StatementExecute() is called on it, or OCI_StatementFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_StatementGetSqlIdentifier
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Return the character position in the SQL statement where a parsing error occurred
 *
 * @param stmt - Statement handle
 *
 * @note
 * Positions are 0-based.
 *
 * @return
 * The 0-based character position of the error, or -1 if no parsing error occurred.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_StatementGetSqlErrorPos
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Return the number of rows affected by the SQL statement
 *
 * @param stmt - Statement handle
 *
 * @note
 * The returned value depends on the statement type:
 *  - UPDATE : Number of rows updated.
 *  - INSERT : Number of rows inserted.
 *  - DELETE : Number of rows deleted.
 *
 * @note
 * For SELECT statements, use OCI_ResultsetGetRowCount() instead.
 *
 * @warning
 * This function returns 0 both when no rows were affected and on failure
 * (invalid handle, OCI error). Use OCI_GetLastError() to
 * distinguish a legitimate 0 result from an error.
 *
 * @return
 * The number of affected rows.
 *
 */

OCI_SYM_PUBLIC OCI_UInt64 OCI_API OCI_StatementGetAffectedRows
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Return the Oracle SQL command code for the statement
 *
 * @param stmt - Statement handle
 *
 * @warning
 * This function must be called after the statement has been executed,
 * as the SQL command code is computed by the server.
 *
 * @return
 * The SQL command code of the statement, or OCI_UNKNOWN if not available.
 *
 */

OCI_SYM_PUBLIC OCI_SQLCommand OCI_API OCI_StatementGetSqlCommand
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Return the verb of the SQL command held by the statement handle
 *
 * @param stmt - Statement handle
 *
 * @warning
 * This function must be called after the statement has been executed,
 * as the SQL verb is computed by the server.
 *
 * @note
 * The list of SQL verbs is available in Oracle documentation.
 *
 * @return
 * The SQL command verb string (e.g., "SELECT", "INSERT", "UPDATE"), or NULL if not available.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer is a string constant with static
 * storage duration. Do not free or modify it; it remains valid for the lifetime
 * of the program.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_StatementGetSqlVerb
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Return the list of parsed bind names after an OCI_StatementPrepare() or OCI_StatementParse() call
 *
 * @param stmt - Statement handle
 *
 * @warning
 * Returned names are uppercase and do not contain the leading ':' character.
 *
 * @warning
 * OCI_StatementGetParseBindNames() returns information computed by the OCI client library, not by OCILIB.
 * The result is independent of any bind operation performed by the application.
 *
 * @return
 * A string list handle holding the bind names on success, NULL on failure.
 * The list is a snapshot independent of the statement lifetime.
 * Ownership: owned — release with OCI_StringListFree().
 *
 */

OCI_SYM_PUBLIC OCI_StringList* OCI_API OCI_StatementGetParseBindNames
(
    OCI_Statement * stmt
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiBinding Binding variables and arrays
  * @{
  *
  * OCILIB supports the OCI data binding APIs.
  *
  * Program variables can be bound to an Oracle SQL or PL/SQL statement in order to:
  *
  * - Provide input data for SQL statements.
  * - Provide input/output data for PL/SQL blocks.
  *
  * OCILIB provides a set of binding functions for the following data types:
  *
  * - Basic data types: string (char/wchar_t *), OCI_Int32, OCI_Float, OCI_Double, raw.
  * - Object data types: LOBs, files, longs, dates, cursors, statements,
  *                      timestamps, intervals, objects.
  *
  * To use binding:
  *
  * 1. Prepare a statement with OCI_StatementPrepare() (see Executing statements).
  * 2. Bind variables by calling the appropriate OCI_StatementBindXXX() function for every
  *    variable referenced by the SQL statement, passing the bind direction.
  * 3. Set the values of the program variables.
  * 4. Call OCI_StatementExecutePrepared() as many times as needed.
  * 5. Each OCI_StatementExecutePrepared() call may be preceded by an update of the program
  *    variables (for INSERTs, for example).
  *
  * @warning
  * Between re-executions of the same SQL statement, use OCI_BindSetNull() / OCI_BindSetNullAtPos()
  * and OCI_BindSetNotNull() / OCI_BindSetNotNullAtPos() to update the NULL / NOT NULL status of host variables.
  *
  * Bindings can be:
  *  - IN: Host variable is used as input only; not updated after statement execution.
  *  - OUT: Host variable is set during statement execution; its initial value is ignored.
  *  - IN/OUT: Host variable is both read before and updated after statement execution.
  *
  * Pass the direction to the OCI_StatementBindXXX() call. The direction is fixed
  * for the lifetime of the bind.
  * Each direction mode may have a slight overhead depending on the SQL type, as OCILIB
  * may need to perform checks, conversions, or mappings between host variables and internal buffers.
  * To maximize performance:
  *  - Set direction mode to OCI_BDM_IN if the host variable is not updated by statement execution.
  *  - Set direction mode to OCI_BDM_OUT if the host variable value is irrelevant prior to execution.
  *  - Set direction mode to OCI_BDM_IN_OUT when the host variable is used for execution and updated afterward.
  *
  * OCILIB supports the OCI array interface by binding arrays of C scalar types
  * and OCILIB object types.
  *
  * - All types supported by the library can be used for array binding, except
  *   OCI_Statement and OCI_Long.
  * - Array binding is highly efficient for bulk DML operations.
  * - For string/RAW arrays, the input array MUST be a contiguous block of data,
  *   not an array of pointers. For example, to bind an array of 10 elements for a
  *   VARCHAR2(30) column, the bound variable should be declared as array[10][31].
  *
  * OCILIB does not pre-parse statements (unlike other frameworks such as JDBC)
  * and lets Oracle recognize input variables embedded within the SQL statements.
  *
  * Bind variables must be preceded in the SQL code by the ':' character.
  *
  * Oracle and OCILIB support two binding modes:
  *
  * - By name (default): Oracle identifies variables by their names as provided
  *   to the binding function. A variable can be bound once and referenced
  *   multiple times in the statement.
  * - By position: Oracle binds variables by their ordinal position.
  *
  * The default binding mode is OCI_BIND_BY_NAME.
  *
  * When using binding by position, provide the position to OCI_BindXXX() calls
  * through the name parameter. The bind name must be the position preceded by
  * a colon, e.g., ':1', ':2', etc.
  *
  * @par Internal Bind Allocation Mode
  *
  * Bind variables or arrays can be internally allocated by OCILIB.
  * Instead of allocating variables or arrays on the stack/heap in the user program,
  * bind contents can be allocated internally, which:
  * - Minimizes the number of program variables.
  * - Optimizes internal memory management for arrays.
  *
  * To use internal bind allocation:
  * - Call OCI_StatementSetBindAllocation() with the mode OCI_BAM_INTERNAL.
  * - Pass NULL for the variable or array parameter in OCI_BindXXX() calls.
  * - Retrieve the bind content allocated by OCILIB with OCI_BindGetData().
  *
  * Internal bind allocation IS compatible with ALL array binding OCI_BindArrayOfXXX() methods.
  *
  * Internal bind allocation IS NOT compatible with the following single variable bind calls:
  * - OCI_StatementBindTimestamp()
  * - OCI_StatementBindInterval()
  * - OCI_StatementBindLob()
  * - OCI_StatementBindFile()
  * - OCI_StatementBindObject()
  * - OCI_StatementBindCollection()
  * - OCI_StatementBindReference()
  * - OCI_StatementBindCursor()
  * - OCI_StatementBindLong()
  *
  * These methods require the data sub-type (e.g., OCI_CLOB/OCI_BLOB for LOBs) to internally
  * create variables. Since their prototypes do not include the sub-type parameter, calling them
  * with the bind mode set to OCI_BAM_INTERNAL will raise an OCILIB error of type OCI_ERR_NULL_POINTER.
  *
  * @note
  * Rebinding is disabled by default (see OCI_StatementAllowRebinding()).
  * When using the rebinding feature, a host variable re-bound to a previously allocated
  * bind MUST be of the same data type.
  *
  * @par Basic input bind example
  * @include bind.c
  *
  * @par Array interface example
  * @include array.c
  *
  * @par Internal array interface example
  * @include array_internal.c
  *
 */

/**
   * @brief
   * Set the input array size for bulk operations
   *
   * @param stmt - Statement handle
   * @param size - Array size
   *
   * @warning
   * Do not use OCI_StatementBindArraySetSize() for PL/SQL tables binding
   *
   * @note
   * OCI_StatementBindArraySetSize() is used to set the size of the input bind array when using
   * arrays for DML statements.
   * It MUST be called to set the maximum array size before any statement execution.
   * This initial call must be made AFTER OCI_StatementPrepare() and BEFORE any OCI_BindArrayOfXXX() call.
   *
   * @warning
   * Once bind arrays are registered, OCI_StatementBindArraySetSize() can only be called
   * before subsequent OCI_StatementExecutePrepared() calls to specify the exact number of elements
   * populating the input arrays for the next execution, and the size passed
   * cannot exceed the initial size set before binding - otherwise an error is
   * raised (OCI_ERR_BIND_ARRAY_SIZE) and the function returns FALSE.
   *
   * @return
   * TRUE on success, otherwise FALSE.
   *
    */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementBindArraySetSize
(
    OCI_Statement* stmt,
    OCI_UInt32     size
);

/**
 * @brief
 * Return the current input array size for bulk operations
 *
 * @param stmt - Statement handle
 *
 * @return
 * The array size value, or 0 if OCI_StatementBindArraySetSize() has not been called.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_StatementBindArrayGetSize
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Allow different host variables to be bound using the same bind name or
 * position between executions of a prepared statement
 *
 * @param stmt  - Statement handle
 * @param value - Rebinding mode allowed
 *
 * @note
 * Default value is FALSE
 *
 * @warning
 * When using rebinding feature, host variable re-bound to a previously allocated
 * bind MUST be of the same data type !
 *
 * @return
 * TRUE on success, otherwise FALSE.
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementAllowRebinding
(
    OCI_Statement* stmt,
    OCI_Boolean    value
);

/**
 * @brief
 * Indicate if rebinding is allowed on the given statement
 *
 * @param stmt - Statement handle
 *
 * @note
 * See OCI_StatementAllowRebinding() for more details
 *
 * @return
 * TRUE if allowed otherwise FALSE
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementIsRebindingAllowed
(
    OCI_Statement* stmt
);

/**
* @brief
* Bind a OCI_Boolean variable
*
* @param stmt - Statement handle
* @param name - Variable name
* @param data - Pointer to OCI_Boolean variable
* @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
*
* @note
* Parameter 'data' can be NULL if the statement bind allocation mode
* has been set to OCI_BAM_INTERNAL.
*
* @note
* Boolean values are supported in PL/SQL since Oracle 12.1 and in SQL
* (SQL BOOLEAN type) since Oracle 23ai. OCILIB gates this call at Oracle 12.1
* because it cannot know at bind time whether the target is SQL or PL/SQL.
* Consequently, when running against Oracle 12.1 up to 21c, using this call
* to bind a boolean within a SQL statement is not rejected by OCILIB but
* fails later with an Oracle server error. On Oracle 23ai or later, the same
* call binds SQL BOOLEAN values used in queries and PL/SQL blocks.
*
* @warning
* - OCI_StatementBindBoolean() can only be used for boolean type variables when calling PL/SQL procedures/functions or, on Oracle 23ai+, statements using SQL BOOLEAN values
* - ONLY supported by Oracle 12c and above !
*
* @return
* The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindBoolean
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Boolean     * data,
    OCI_BindDirection direction
);

/**
* @brief
* Bind an array of OCI_Boolean
*
* @param stmt   - Statement handle
* @param name   - Variable name
* @param data   - Array of booleans
* @param nbelem - Number of elements in the array (must be 0, see notes)
* @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
*
* @warning
* Parameter 'nbelem' is kept for consistency with other array bind calls.
* It must be passed 0 because boolean arrays cannot be used for PL/SQL
* tables (see notes below).
*
* @note
* Parameter 'data' can be NULL if the statement bind allocation mode
* has been set to OCI_BAM_INTERNAL.
*
* @note
* Boolean values are supported in PL/SQL since Oracle 12.1 and in SQL
* (SQL BOOLEAN type) since Oracle 23ai. OCILIB gates this call at Oracle 12.1
* because it cannot know at bind time whether the target is SQL or PL/SQL.
* Consequently, when running against Oracle 12.1 up to 21c, using this call
* to bind booleans within a SQL statement is not rejected by OCILIB but
* fails later with an Oracle server error. On Oracle 23ai or later, the same
* call binds SQL BOOLEAN values used in queries and PL/SQL blocks.
*
* @note
* Oracle does not support arrays of booleans for PL/SQL index-by table
* parameters (the server fails such executions with an internal error
* ORA-06544). This call is therefore only usable for SQL DML array
* operations on Oracle 23ai or later.
*
* @warning
* - OCI_StatementBindBooleanArray() can only be used for boolean type variables in statements using SQL BOOLEAN values
* - ONLY supported by Oracle 23ai and above for SQL DML array operations !
*
* @return
* The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindBooleanArray
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Boolean     * data,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
* @brief
* Bind a Number variable
*
* @param stmt - Statement handle
* @param name - Variable name
* @param data - Pointer to OCI_Int16 variable
* @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
*
* @note
* Parameter 'data' can be NULL if the statement bind allocation mode
* has been set to OCI_BAM_INTERNAL.
*
* @return
* The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindNumber
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Number      * data,
    OCI_BindDirection direction
);

/**
* @brief
* Bind an array of Number
*
* @param stmt   - Statement handle
* @param name   - Variable name
* @param data   - Array of numbers
* @param nbelem - Number of elements in the array (PL/SQL table only)
* @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
*
* @warning
* Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
* For regular DML array operations, pass the value 0.
*
* @note
* Parameter 'data' can be NULL if the statement bind allocation mode
* has been set to OCI_BAM_INTERNAL.
*
* @return
* The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindNumberArray
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Number     ** data,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind a OCI_Int16 variable
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - Pointer to OCI_Int16 variable
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindInt16
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Int16       * data,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an array of shorts
 *
 * @param stmt   - Statement handle
 * @param name   - Variable name
 * @param data   - Array of shorts
 * @param nbelem - Number of elements in the array (PL/SQL table only)
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @warning
 * Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
 * For regular DML array operations, pass the value 0.
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindInt16Array
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Int16       * data,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an OCI_UInt16 variable
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - Pointer to OCI_UInt16 variable
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindUInt16
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_UInt16      * data,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an array of OCI_UInt16s
 *
 * @param stmt   - Statement handle
 * @param name   - Variable name
 * @param data   - Array of OCI_UInt16s
 * @param nbelem - Number of elements in the array (PL/SQL table only)
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @warning
 * Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
 * For regular DML array operations, pass the value 0.
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindUInt16Array
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_UInt16      * data,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an integer variable
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - Pointer to OCI_Int32 variable
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindInt32
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Int32       * data,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an array of integers
 *
 * @param stmt   - Statement handle
 * @param name   - Variable name
 * @param data   - Array of OCI_Int32
 * @param nbelem - Number of elements in the array (PL/SQL table only)
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @warning
 * Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
 * For regular DML array operations, pass the value 0.
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindInt32Array
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Int32       * data,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an OCI_UInt32eger variable
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - Pointer to OCI_UInt32 variable
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindUInt32
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_UInt32      * data,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an array of OCI_UInt32egers
 *
 * @param stmt   - Statement handle
 * @param name   - Variable name
 * @param data   - Array of OCI_UInt32
 * @param nbelem - Number of elements in the array (PL/SQL table only)
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @warning
 * Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
 * For regular DML array operations, pass the value 0.
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindUInt32Array
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_UInt32      * data,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind a big integer variable
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - Pointer to OCI_Int64 variable
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindInt64
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Int64       * data,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an array of big integers
 *
 * @param stmt   - Statement handle
 * @param name   - Variable name
 * @param data   - Array of OCI_Int64
 * @param nbelem - Number of elements in the array (PL/SQL table only)
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @warning
 * Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
 * For regular DML array operations, pass the value 0.
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindInt64Array
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Int64       * data,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an unsigned big integer variable
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - Pointer to OCI_UInt64 variable
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindUInt64
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_UInt64      * data,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an array of unsigned big integers
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - Array of OCI_UInt64
 * @param nbelem - Number of elements in the array (PL/SQL table only)
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @warning
 * Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
 * For regular DML array operations, pass the value 0.
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindUInt64Array
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_UInt64      * data,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind a string variable
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - String to bind
 * @param len  - Max length of the string (in character without
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *               the zero null terminal character)
 *
 * @note
 * if len == 0, len is set to the string size
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindString
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Char        * data,
    OCI_UInt32        len,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an array of strings
 *
 * @param stmt   - Statement handle
 * @param name   - Variable name
 * @param data   - Array of string
 * @param len    - Max length of a single string element (in character without
 *                 the zero null terminal character)
 * @param nbelem - Number of elements in the array (PL/SQL table only)
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @warning
 * Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
 * For regular DML array operations, pass the value 0.
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @warning
 * if len <= 0, it returns FALSE
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindStringArray
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Char        * data,
    OCI_UInt32        len,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind a raw buffer
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - buffer to bind
 * @param len  - Max length of the buffer
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * if len <= 0, it returns false
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindRaw
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    void            * data,
    OCI_UInt32        len,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an array of raw buffers
 *
 * @param stmt   - Statement handle
 * @param name   - Variable name
 * @param data   - Array of buffers
 * @param len    - Size in bytes on a single RAW array element
 * @param nbelem - Number of elements in the array (PL/SQL table only)
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @warning
 * Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
 * For regular DML array operations, pass the value 0.
 *
 * @note
 * The buffer must be a contiguous block of data elements
 *
 * @note
 * If len <= 0, it returns FALSE
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindRawArray
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    void            * data,
    OCI_UInt32        len,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind a OCI_Double variable
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - Pointer to OCI_Double variable
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindDouble
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Double      * data,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an array of doubles
 *
 * @param stmt   - Statement handle
 * @param name   - Variable name
 * @param data   - Array of OCI_Double
 * @param nbelem - Number of elements in the array (PL/SQL table only)
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @warning
 * Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
 * For regular DML array operations, pass the value 0.
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindDoubleArray
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Double      * data,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind a OCI_Float variable
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - Pointer to OCI_Float variable
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindFloat
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Float       * data,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an array of floats
 *
 * @param stmt   - Statement handle
 * @param name   - Variable name
 * @param data   - Array of OCI_Float
 * @param nbelem - Number of elements in the array (PL/SQL table only)
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @warning
 * Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
 * For regular DML array operations, pass the value 0.
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindFloatArray
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Float       * data,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind a date variable
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - Date handle
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindDate
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Date        * data,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an array of dates
 *
 * @param stmt   - Statement handle
 * @param name   - Variable name
 * @param data   - Array of date handle
 * @param nbelem - Number of elements in the array (PL/SQL table only)
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @warning
 * Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
 * For regular DML array operations, pass the value 0.
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindDateArray
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Date       ** data,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind a timestamp variable
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - Timestamp handle
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * Parameter 'data' CANNOT be NULL; the OCI_BAM_INTERNAL bind allocation mode is NOT supported for this function.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindTimestamp
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Timestamp   * data,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an array of timestamp handles
 *
 * @param stmt   - Statement handle
 * @param name   - Variable name
 * @param data   - Array of Timestamp handle
 * @param type   - Timestamp type
 * @param nbelem - Number of elements in the array (PL/SQL table only)
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @warning
 * Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
 * For regular DML array operations, pass the value 0.
 *
 * @note
 * See OCI_TimestampCreate() for possible values of parameter 'type'
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindTimestampArray
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Timestamp  ** data,
    OCI_TimestampType type,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an interval variable
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - Interval handle
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * Parameter 'data' CANNOT be NULL; the OCI_BAM_INTERNAL bind allocation mode is NOT supported for this function.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindInterval
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Interval    * data,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an array of interval handles
 *
 * @param stmt   - Statement handle
 * @param name   - Variable name
 * @param data   - Array of Interval handle
 * @param type   - Interval type
 * @param nbelem - Number of elements in the array (PL/SQL table only)
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @warning
 * Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
 * For regular DML array operations, pass the value 0.
 *
 * @note
 * See OCI_IntervalCreate() for possible values of parameter 'type'
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindIntervalArray
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Interval   ** data,
    OCI_IntervalType  type,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind a Lob variable
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - Lob handle
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * Parameter 'data' CANNOT be NULL; the OCI_BAM_INTERNAL bind allocation mode is NOT supported for this function.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindLob
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Lob         * data,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind a JSON handle
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - JSON handle
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * Parameter 'data' CANNOT be NULL; the OCI_BAM_INTERNAL bind allocation mode is NOT supported for this function.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindJson
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Json        * data,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an array of JSON handles
 *
 * @param stmt   - Statement handle
 * @param name   - Variable name
 * @param data   - Array of JSON handle
 * @param nbelem - Number of elements in the array (PL/SQL table only)
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @warning
 * Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
 * For regular DML array operations, pass the value 0.
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindJsonArray
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Json       ** data,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an array of Lob handles
 *
 * @param stmt   - Statement handle
 * @param name   - Variable name
 * @param data   - Array of Lob handle
 * @param type   - Lob type
 * @param nbelem - Number of elements in the array (PL/SQL table only)
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @warning
 * Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
 * For regular DML array operations, pass the value 0.
 *
 * @note
 * See OCI_LobCreate() for possible values of parameter 'type'
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindLobArray
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Lob        ** data,
    OCI_LobType       type,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind a File variable
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - File handle
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * Parameter 'data' CANNOT be NULL; the OCI_BAM_INTERNAL bind allocation mode is NOT supported for this function.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindFile
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_File        * data,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an array of File handles
 *
 * @param stmt   - Statement handle
 * @param name   - Variable name
 * @param data   - Array of File handle
 * @param type   - File type
 * @param nbelem - Number of elements in the array (PL/SQL table only)
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @warning
 * Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
 * For regular DML array operations, pass the value 0.
 *
 * @note
 * See OCI_FileCreate() for possible values of parameter 'type'
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindFileArray
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_File       ** data,
    OCI_FileType      type,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an object (named type) variable
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - Object handle
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * Parameter 'data' CANNOT be NULL; the OCI_BAM_INTERNAL bind allocation mode is NOT supported for this function.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindObject
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Object      * data,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an array of object handles
 *
 * @param stmt   - Statement handle
 * @param name   - Variable name
 * @param data   - Array of object handle
 * @param typinf - type info handle
 * @param nbelem - Number of elements in the array (PL/SQL table only)
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @warning
 * Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
 * For regular DML array operations, pass the value 0.
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindObjectArray
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Object     ** data,
    OCI_TypeInfo    * typinf,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind a Vector variable
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - Vector handle
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * Parameter 'data' CANNOT be NULL; the OCI_BAM_INTERNAL bind allocation mode is NOT supported for this function.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindVector
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Vector      * data,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an array of Vector handles
 *
 * @param stmt   - Statement handle
 * @param name   - Variable name
 * @param data   - Array of Vector handle
 * @param nbelem - Number of elements in the array (PL/SQL table only)
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @warning
 * Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
 * For regular DML array operations, pass the value 0.
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindVectorArray
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Vector     ** data,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind a Collection variable
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - Collection handle to bind
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * Parameter 'data' CANNOT be NULL; the OCI_BAM_INTERNAL bind allocation mode is NOT supported for this function.
 *
 * @warning
 * Oracle client defect: a string-indexed collection (INDEX BY VARCHAR2) bound
 * as an IN OUT or OUT PL/SQL parameter makes OCIStmtExecute() fail with
 * ORA-22141 when the environment runs in UTF-16 (OCI_CHARSET_WIDE).
 * IN binds and numeric-keyed index-by tables are unaffected.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindCollection
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Collection  * data,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an array of Collection handles
 *
 * @param stmt   - Statement handle
 * @param name   - Variable name
 * @param data   - Array of Collection handle
 * @param typinf - Type info handle
 * @param nbelem - Number of elements in the array (PL/SQL table only)
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @warning
 * Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
 * For regular DML array operations, pass the value 0.
 *
 * @note
 * See OCI_CollectionCreate() for possible values of parameter 'type'
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @warning
 * Oracle client defect: string-indexed collections (INDEX BY VARCHAR2) bound
 * as IN OUT or OUT PL/SQL parameters make OCIStmtExecute() fail with
 * ORA-22141 when the environment runs in UTF-16 (OCI_CHARSET_WIDE).
 * See OCI_StatementBindCollection().
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindCollectionArray
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Collection ** data,
    OCI_TypeInfo    * typinf,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind a Ref variable
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - Ref handle to bind
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * Parameter 'data' CANNOT be NULL; the OCI_BAM_INTERNAL bind allocation mode is NOT supported for this function.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindReference
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Reference   * data,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind an array of Ref handles
 *
 * @param stmt   - Statement handle
 * @param name   - Variable name
 * @param data   - Array of Ref handle
 * @param typinf - type info handle
 * @param nbelem - Number of elements in the array (PL/SQL table only)
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @warning
 * Parameter 'nbelem' SHOULD ONLY be USED for PL/SQL tables.
 * For regular DML array operations, pass the value 0.
 *
 * @note
 * Parameter 'data' can be NULL if the statement bind allocation mode
 * has been set to OCI_BAM_INTERNAL.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindReferenceArray
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Reference  ** data,
    OCI_TypeInfo    * typinf,
    OCI_UInt32        nbelem,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind a Statement variable (PL/SQL Ref Cursor)
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - Statement handle to bind
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * Parameter 'data' CANNOT be NULL; the OCI_BAM_INTERNAL bind allocation mode is NOT supported for this function.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindCursor
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Statement   * data,
    OCI_BindDirection direction
);

/**
 * @brief
 * Bind a Long variable
 *
 * @param stmt - Statement handle
 * @param name - Variable name
 * @param data - Long handle
 * @param size - Size of the long buffer in bytes or characters
 * @param direction - Bind direction (OCI_BDM_IN, OCI_BDM_OUT or OCI_BDM_IN_OUT)
 *
 * @note
 * Size is expressed in:
 * - Bytes for BLONGs
 * - Characters for CLONGs
 *
 * @note
 * Parameter 'data' CANNOT be NULL regardless of the statement bind allocation mode.
 *
 * @return
 * The bind handle on success, otherwise NULL.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementBindLong
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_Long        * data,
    OCI_UInt32        size,
    OCI_BindDirection direction
);

/**
 * @brief
 * Return the first or next error that occurred within a DML array statement execution
 *
 * @param stmt - Statement handle
 *
 * @return
 * The first or next error handle, or NULL when no more errors are available.
 *
 * Ownership: borrowed — the returned error handle belongs to the statement batch-error state; do not free it. It remains valid until the next batch execution or until the statement is freed.
 */

OCI_SYM_PUBLIC OCI_Error* OCI_API OCI_StatementGetBatchError
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Return the number of errors that occurred within the last DML array statement
 *
 * @param stmt - Statement handle
 *
 * @return
 * The number of errors.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_StatementGetBatchErrorCount
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Return the number of binds currently associated with a statement
 *
 * @param stmt - Statement handle
 *
 * @return
 * The number of bind variables.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_StatementGetBindCount
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Return the bind handle at the given index in the internal array of bind handles
 *
 * @param stmt  - Statement handle
 * @param index - Bind position (0-based)
 *
 * @note
 * Bind handles are created sequentially. For example, the third call to an
 * OCI_BindXXX() function generates a bind handle at index 3.
 *
 * @return
 * The bind handle, or NULL if the index is out of bounds.
 *
 * Ownership: borrowed — the returned handle belongs to its parent handle; do not free it (calling OCI_XxxFree() on it is a no-op).
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementGetBind
(
    OCI_Statement* stmt,
    OCI_UInt32     index
);

/**
 * @brief
 * Return a bind handle from its name
 *
 * @param stmt - Statement handle
 * @param name - Bind variable name
 *
 * @note
 * Bind names must include a colon at the beginning (e.g., ":name").
 *
 * @return
 * The bind handle, or NULL if not found.
 *
 * Ownership: borrowed — the returned bind handle belongs to the statement; do not free it. It remains valid until the statement is freed or the bind is released by the statement.
 */

OCI_SYM_PUBLIC OCI_Bind* OCI_API OCI_StatementGetBindByName
(
    OCI_Statement  * stmt,
    const OCI_Char * name
);

/**
 * @brief
 * Return the index of a bind from its name
 *
 * @param stmt - Statement handle
 * @param name - Bind variable name
 *
 * @warning
 * The bind name is case-insensitive.
 *
 * @note
 * Bind indexes are 0-based in OCILIB.
 *
 * @note
 * Registered binds created by OCI_RegisterXxx() are not binds and are
 * not reported by this function.
 *
 * @return
 * The 0-based bind index on success, or -1 if the bind does not exist or
 * if the statement is NULL.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_StatementGetBindIndex
(
    OCI_Statement  * stmt,
    const OCI_Char * name
);

/**
 * @brief
 * Return the name of the given bind
 *
 * @param bnd - Bind handle
 *
 * @return
 * The bind name string, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Bind handle. Do not free or modify it.
 * It remains valid until the bind is freed (explicitly or through its parent OCI_Statement).
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_BindGetName
(
    OCI_Bind* bnd
);

/**
 * @brief
 * Get the direction mode of a bind handle
 *
 * @param bnd - Bind handle
 *
 * @note
 * The direction is specified when the bind is created and cannot be changed.
 *
 * @return
 * The bind direction mode on success, or OCI_UNKNOWN on failure.
 *
 */

OCI_SYM_PUBLIC OCI_BindDirection OCI_API OCI_BindGetDirection
(
    OCI_Bind* bnd
);

/**
 * @brief
 * Return the OCILIB type of the given bind
 *
 * @param bnd - Bind handle
 *
 * @note
 * Possible values are :
 *
 * - OCI_CDT_NUMERIC     : OCI_Int16, OCI_UInt16, OCI_Int32, OCI_UInt32, OCI_Int64, OCI_UInt64, OCI_Float, OCI_Double, OCI_Number*
 * - OCI_CDT_DATETIME    : OCI_Date *
 * - OCI_CDT_TEXT        : OCI_Char *
 * - OCI_CDT_LONG        : OCI_Long *
 * - OCI_CDT_CURSOR      : OCI_Statement *
 * - OCI_CDT_LOB         : OCI_Lob  *
 * - OCI_CDT_FILE        : OCI_File *
 * - OCI_CDT_TIMESTAMP   : OCI_Timestamp *
 * - OCI_CDT_INTERVAL    : OCI_Interval *
 * - OCI_CDT_RAW         : void *
 * - OCI_CDT_OBJECT      : OCI_Object *
 * - OCI_CDT_COLLECTION  : OCI_Collection *
 * - OCI_CDT_REF         : OCI_Reference *
 * - OCI_CDT_BOOLEAN     : OCI_Boolean
 *
 * @return
 * The column type or OCI_CDT_UNKNOWN on error
 *
 */

OCI_SYM_PUBLIC OCI_SqlType OCI_API OCI_BindGetType
(
    OCI_Bind* bnd
);

/**
 * @brief
 * Return the OCILIB object subtype of the given bind
 *
 * @param bnd - Bind handle
 *
 * @note
 * * This call is valid for the following OCILIB types:
 * - OCI_CDT_NUMERIC
 * - OCI_CDT_LONG
 * - OCI_CDT_LOB
 * - OCI_CDT_FILE
 * - OCI_CDT_TIMESTAMP
 * - OCI_CDT_INTERVAL
 *
 * For numeric binds the possible values are:
 * - OCI_NUM_INT16
 * - OCI_NUM_INT32
 * - OCI_NUM_INT64
 * - OCI_NUM_UINT16
 * - OCI_NUM_UINT32
 * - OCI_NUM_UINT64
 * - OCI_NUM_DOUBLE
 * - OCI_NUM_FLOAT
 * - OCI_NUM_NUMBER
 *
 * For OCI_Long type the possible values are:
 * - OCI_BLONG
 * - OCI_CLONG
 *
 * For OCI_Lob type the possible values are:
 * - OCI_BLOB
 * - OCI_CLOB
 * - OCI_NCLOB
 *
 * For OCI_File type the possible values are:
 * - OCI_BFILE
 * - OCI_CFILE
 *
 * For OCI_Timestamp type the possible values are:
 * - OCI_TIMESTAMP
 * - OCI_TIMESTAMP_TZ
 * - OCI_TIMESTAMP_LTZ
 *
 * For OCI_Interval type the possible values are:
 * - OCI_INTERVAL_YM
 * - OCI_INTERVAL_DS
 *
 * @note
 * For all other OCILIB types, it returns OCI_UNKNOWN.
 *
 * @return
 * The bind subtype, or OCI_UNKNOWN if not applicable.
 *
 */

OCI_SYM_PUBLIC OCI_SubType OCI_API OCI_BindGetSubtype
(
    OCI_Bind* bnd
);

/**
 * @brief
 * Return the number of elements of the bind handle
 *
 * @param bnd - Bind handle
 *
 * @return
 * - For single binds, returns 1.
 * - For array binds, returns the number of elements in the array.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_BindGetDataCount
(
    OCI_Bind* bnd
);

/**
 * @brief
 * Return the user defined data associated with a bind handle
 *
 * @param bnd - Bind handle
 *
 * @return
 * - The pointer to variable/array passed to an OCI_BindXXX() or
 *   OCI_BindArrayOfXXX() call
 *
 * Ownership: borrowed — the returned pointer is the bind data buffer; do not free it through the bind API. Its storage is owned either by the application or by the bind according to the bind allocation mode.
 */

OCI_SYM_PUBLIC void* OCI_API OCI_BindGetData
(
    OCI_Bind* bnd
);

/**
 * @brief
 * Return the statement handle associated with a bind handle
 *
 * @param bnd - Bind handle
 *
 * @return
 * The statement handle, or NULL on failure.
 *
 * Ownership: borrowed — the returned handle belongs to its parent or owner object; do not free it. It remains valid only while that owner is alive.
 */

OCI_SYM_PUBLIC OCI_Statement* OCI_API OCI_BindGetStatement
(
    OCI_Bind* bnd
);

/**
 * @brief
 * Set the actual size of the element held by the given bind handle
 *
 * @param bnd  - bind handle
 * @param size - data size
 *
 * @note
 * This call is not mandatory and should ONLY be used for RAW binds to set
 * the actual data size when it differs from the expected column or parameter size.
 *
 * @note
 * It also works with string-based PL/SQL tables (IN or IN/OUT, but NOT OUT),
 * although it is not required.
 *
 * @warning
 * For binds of type OCI_CDT_TEXT (strings), the parameter 'size' is expressed in
 * number of characters.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_BindSetDataSize
(
    OCI_Bind * bnd,
    OCI_UInt32 size
);

/**
 * @brief
 * Set the size of the element at the given position in
 * the bind input array
 *
 * @param bnd      - Bind handle
 * @param position - Position in the array (0-based)
 * @param size     - Data size
 *
 * @note
 * See OCI_BindSetDataSize() for supported data types.
 *
 * @warning
 * Before execution, returns the maximum default size for the bind, not the actual
 * data size, unless a custom size has been set with OCI_BindSetDataSize() or OCI_BindSetDataSizeAtPos().
 * After execution, returns the actual data size.
 *
 * @warning
 * For binds of type OCI_CDT_TEXT (strings), the parameter 'size' is expressed in
 * number of characters.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_BindSetDataSizeAtPos
(
    OCI_Bind * bnd,
    OCI_UInt32 position,
    OCI_UInt32 size
);

/**
 * @brief
 * Return the actual size of the element held by the given bind handle
 *
 * @param bnd - Bind handle
 *
 * @note
 * See OCI_BindSetDataSize() for supported data types.
 *
 * @warning
 * For binds of type OCI_CDT_TEXT (strings), the returned value is expressed in
 * number of characters.
 *
 * @return
 * The data size, or 0 if the bind type is not supported for this operation.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_BindGetDataSize
(
    OCI_Bind* bnd
);

/**
 * @brief
 * Return the actual size of the element at the given position in
 * the bind input array
 *
 * @param bnd      - Bind handle
 * @param position - Position in the array (0-based)
 *
 * @note
 * See OCI_BindSetDataSize() for supported data types.
 *
 * @warning
 * For binds of type OCI_CDT_TEXT (strings), the returned value is expressed in
 * number of characters.
 *
 * @return
 * The data size, or 0 if the bind type is not supported for this operation.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_BindGetDataSizeAtPos
(
    OCI_Bind * bnd,
    OCI_UInt32 position
);

/**
 * @brief
 * Set the bind variable to null
 *
 * @param bnd   - Bind handle
 *
 * @note
 * There is no notion of null value in C.
 * It is necessary to explicitly tell Oracle that the bind has a null value.
 * This must be done before calling OCI_StatementExecutePrepared().
 *
 * @note
 * For handle-based data types (non-scalar types), OCILIB performs an extra
 * check on handles and sets the bind status to null if the handle is null.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_BindSetNull
(
    OCI_Bind* bnd
);

/**
 * @brief
 * Set to null the entry in the bind variable input array
 *
 * @param bnd      - Bind handle
 * @param position - Position in the array
 *
 * @note
 * There is no notion of null value in C.
 * It is necessary to explicitly tell Oracle that the bind has a null value.
 * This must be done before calling OCI_StatementExecutePrepared().
 *
 * @warning
 * Position is 0-based.
 *
 * @note
 * For handle-based data types (non-scalar types), OCILIB performs an extra
 * check on handles and sets the bind status to null if the handle is null.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_BindSetNullAtPos
(
    OCI_Bind * bnd,
    OCI_UInt32 position
);

/**
 * @brief
 * Set the bind variable to NOT null
 *
 * @param bnd   - Bind handle
 *
 * @note
 * There is no notion of null value in C.
 * It is necessary to explicitly tell Oracle that the bind has a non-null value.
 * This must be done before calling OCI_StatementExecutePrepared().
 *
 * @note
 * For handle-based data types (non-scalar types), OCILIB performs an extra
 * check on handles and sets the bind status to null if the handle is null.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_BindSetNotNull
(
    OCI_Bind* bnd
);

/**
 * @brief
 * Set to NOT null the entry in the bind variable input array
 *
 * @param bnd      - Bind handle
 * @param position - Position in the array
 *
 * @note
 * There is no notion of null value in C.
 * It is necessary to explicitly tell Oracle that the bind has a non-null value.
 * This must be done before calling OCI_StatementExecutePrepared().
 *
 * @warning
 * Position is 0-based.
 *
 * @note
 * For handle-based data types (non-scalar types), OCILIB performs an extra
 * check on handles and sets the bind status to null if the handle is null.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_BindSetNotNullAtPos
(
    OCI_Bind * bnd,
    OCI_UInt32 position
);

/**
 * @brief
 * Check if the current value of the bound variable is marked as NULL
 *
 * @param bnd - Bind handle
 *
 * @return
 * TRUE if the value is null, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_BindIsNull
(
    OCI_Bind* bnd
);

/**
 * @brief
 * Check if the current entry value at the given position in the bound array
 * is marked as NULL
 *
 * @param bnd      - Bind handle
 * @param position - Position in the array (0-based)
 *
 * @return
 * TRUE if the value at the given position is null, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_BindIsNullAtPos
(
    OCI_Bind * bnd,
    OCI_UInt32 position
);

/**
 * @brief
 * Set the charset form of the given character based bind variable
 *
 * @param bnd   - Bind handle
 * @param csfrm - charset form
 *
 * @note
 * Possible values are:
 *
 * - OCI_CSF_DEFAULT  : The column uses the default character set.
 * - OCI_CSF_NATIONAL : The column uses the national character set.
 *
 * @note
 * This call must be made after OCI_StatementPrepare() but before OCI_StatementExecutePrepared().
 *
 * @warning
 * This call has no effect:
 *  - If the charset form value is out of range.
 *  - If the bind type is not OCI_CDT_TEXT or OCI_CDT_LONG.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_BindSetCharsetForm
(
    OCI_Bind      * bnd,
    OCI_CharsetForm csfrm
);

/**
 * @brief
 * Get the allocation mode of a bind handle
 *
 * @param bnd - Bind handle
 *
 * @note
 * Possible values are:
 *  - OCI_BAM_EXTERNAL : Bind variable is allocated by user code.
 *  - OCI_BAM_INTERNAL : Bind variable is allocated internally by OCILIB.
 *
 * @return
 * The allocation mode on success, or OCI_UNKNOWN on failure.
 *
 */

OCI_SYM_PUBLIC OCI_BindAllocationMode OCI_API OCI_BindGetAllocationMode
(
    OCI_Bind* bnd
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiFetching Fetching data
  * @{
  *
  * OCILIB provides a simple and efficient mechanism to fetch data from SQL statements,
  * similar to what is found in JDBC and other object-oriented database frameworks.
  *
  * Only the following statements can return result sets that can be fetched by host programs:
  * - Statements executing SQL SELECT.
  * - Statements executing SQL INSERT/UPDATE/DELETE with a RETURNING INTO clause.
  * - Statements bound to PL/SQL OPEN FOR arguments.
  * - Statements bound to PL/SQL procedure OUT variables.
  * - Statements implicitly returned from PL/SQL procedures or blocks (Oracle 12cR1+)
  *   using DBMS_SQL.RETURN_RESULT().
  *
  * These result sets are encapsulated in OCILIB by OCI_Resultset objects.
  *
  * After any successful call to an OCI_ExecuteXXX() function that executed
  * a fetchable statement or filled output bind variables, the result set can be
  * retrieved by calling OCI_StatementGetResultset().
  *
  * The creation of an OCI_Resultset object consists of:
  *
  * - Describing the output columns of the result set.
  * - Allocating memory to hold the content data.
  *
  * OCILIB supports multi-row fetching for improved performance. Instead of
  * fetching data row by row from the server (which induces many round-trips
  * between the client and the server), the library prefetches data in chunks
  * (default is 20 rows), resulting in less network traffic and better performance.
  * This mechanism is completely transparent to the application, which fetches the
  * result set row by row.
  *
  * Once the result set handle is retrieved:
  *
  * - It can be fetched by calling OCI_ResultsetFetchNext() as long as it returns TRUE.
  * - To retrieve the value of a column, call OCI_GetXXX() where XXX is the
  *   type of data you want to fetch.
  *
  * @note
  * Ownership: borrowed — handles returned by OCI_GetXXX() calls on a result set
  * (OCI_Object, OCI_Collection, OCI_Reference, OCI_File, OCI_Lob, OCI_Interval,
  * OCI_Date, OCI_Timestamp, OCI_Long, OCI_Element, ...) belong to the result set
  * and are released when it is freed. Do not free them. Calling OCI_XxxFree() on
  * such handles is harmless — the call is a no-op. Only handles created by
  * OCI_XxxCreate()/OCI_XxxCreateFromXxx() functions are owned by the caller and
  * must be released. Scalar getters (OCI_ResultsetGetString(),
  * OCI_ResultsetGetRaw(), ...) also return borrowed pointers that must not be freed.
  *
  * @note
  * For statements that execute PL/SQL calls or blocks returning implicit result sets:
  * - OCI_StatementGetResultset() returns the first available result set.
  * - OCI_StatementGetNextResultset() returns the next available result set until none remain.
  *
  * @par Scrollable Result Sets
  *
  * Oracle 9i introduced scrollable cursors (result sets in OCILIB) that can be
  * fetched:
  *
  * - Sequentially in both directions: OCI_ResultsetFetchPrev() and OCI_ResultsetFetchNext().
  * - To a relative position in the result set: OCI_ResultsetFetchSeek() with OCI_SFD_RELATIVE.
  * - To an absolute position in the result set: OCI_ResultsetFetchSeek() with OCI_SFD_ABSOLUTE.
  * - To the first or last row in the result set: OCI_ResultsetFetchFirst() and OCI_ResultsetFetchLast().
  *
  * Scrollable statements use more server and client resources and should only
  * be used when necessary.
  *
  * Result sets are 'forward only' by default. Call OCI_StatementSetFetchMode() with
  * OCI_SFM_SCROLLABLE to enable scrollable result sets for a given statement.
  *
  * @warning
  * Any use of scrollable fetching functions with a result set that depends on a
  * statement with fetch mode set to OCI_SFM_DEFAULT will fail.
  *
  * @warning
  * If you intend to use OCI_ResultsetFetchSeek() on a scrollable statement and if any of the
  * selected columns is a REF CURSOR or a nested table, OCILIB will internally set the
  * result set internal array size to 1 and thus ignore any values set using OCI_StatementSetFetchSize().
  * This is performed due to an Oracle bug.
  *
  * @note
  * If the column's internal data does not match the requested type, OCILIB tries
  * to convert the data when possible and throws an error if not.
  *
  * The properties (column names, types, etc.) of the result set are accessible
  * through a set of APIs.
  *
  * @par Implicit Conversion to String Types
  *
  * OCI_ResultsetGetString() performs an implicit conversion from any Oracle type:
  *
  * - Numerics (based on the current connection handle numeric format).
  * - Binary doubles and floats (using the standard C library functions).
  * - OCI_Date      : Uses OCI_DateToText() with current connection date format.
  * - OCI_Timestamp : Uses OCI_TimestampToText() with current connection date format.
  * - OCI_Interval  : Uses OCI_IntervalToText() with Oracle default format.
  * - OCI_Collection      : Uses OCI_CollectionToText().
  * - OCI_Object    : Uses OCI_ObjectToText().
  * - OCI_Reference       : Uses OCI_ReferenceToText().
  * - OCI_XmlType   : Uses OCI_XmlTypeGetContent().
  * - OCI_File      : Returns "$(folder)/$(filename)" (no content returned).
  * - OCI_Lob       : See note below for binary types.
  * - OCI_Long      : See note below for binary types.
  * - RAWs          : See note below for binary types.
  *
  * @note
  * For RAWs and BLOBs, their binary values are converted to hexadecimal strings.
  * For LONGs and CLOBs/NCLOBs, the entire string content is returned.
  *
  * @note
  * The following OCILIB types are not supported for implicit conversion:
  * - OCI_Statement
  *
  * @warning
  * For date and numeric types, OCILIB uses OCI client calls to perform
  * the conversion.
  * For binary OCI_Double and binary OCI_Float data types, OCI client functions cannot
  * handle the full OCI_Double range of values. Therefore, OCILIB uses the
  * standard C library to convert these data types to strings.
  *
  * @warning
  * The conversion is performed on every call, for every row and every
  * non-string column accessed through OCI_ResultsetGetString(). On large result sets,
  * this per-row cost adds up. On performance-critical fetch loops, prefer the
  * typed getters (OCI_ResultsetGetInt32(), OCI_ResultsetGetDate(), OCI_ResultsetGetInt64(), ...) and
  * convert to text once, explicitly, only where needed.
  *
  * @note
  * The produced text depends on session settings: numeric, date and timestamp
  * formats are taken from the current connection formats (see OCI_EnvironmentSetFormat()
  * and OCI_EnvironmentGetFormat()), and other types rely on Oracle default/NLS conversion
  * rules. The same data can therefore stringify differently across sessions or
  * configuration changes. Do not rely on OCI_ResultsetGetString() output as a stable
  * serialized form of a value.
  *
  * @par Fetching Rows into User Structures
  *
  * It is possible to fetch a complete row into a user-defined structure.
  * Each column of the result set is mapped to a structure member.
  * The mapping rules are:
  *   - LOBs (CLOB, NCLOB, BLOB) : OCI_Lob *
  *   - DATE                     : OCI_Date *
  *   - TIMESTAMPS               : OCI_Timestamp *
  *   - INTERVALS                : OCI_Interval *
  *   - LONG, LONG RAW           : OCI_Long *
  *   - REFs                     : OCI_Reference *
  *   - CURSOR, RESULTSET        : OCI_Statement *
  *   - OBJECTS, UDT             : OCI_Object *
  *   - Character columns (CHAR, VARCHAR, etc.) : OCI_Char *
  *   - All NUMERIC types:
  *        - Default : OCI_Int64
  *        - User-defined (see OCI_ResultsetSetStructNumericType())
  *
  * See OCI_ResultsetGetStruct() and OCI_ResultsetSetStructNumericType() for more details.
  *
  * @par Fetch example
  * @include fetch.c
  *
  * @par Fetch rows into user structures example
  * @include fetch_struct.c
  *
  * @par Meta data example
  * @include meta.c
  *
  * @par Ref cursor example
  * @include cursor.c
  *
  * @par Implicit result set example
  * @include implicit_resultset.c
  *
  * @par Scrollable result set example
  * @include scroll.c
  *
 */

/**
   * @brief
   * Retrieve the result set handle from an executed statement
   *
   * @param stmt - Statement handle
   *
   * @note
   * See @ref OcilibCApiFetching for more details about which statements can return result sets.
   *
   * @warning
   * If the statement has not been prepared and executed, no result set will be returned.
   *
   * @return
   * A result set handle on success, or NULL on failure.
   *
    */

OCI_SYM_PUBLIC OCI_Resultset* OCI_API OCI_StatementGetResultset
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Free the statement result sets
 *
 * @param stmt - Statement handle
 *
 * @note
 * This call is optional. Result sets are automatically freed when the
 * statement is destroyed or when it is reused.
 *
 * @note
 * This function is useful for releasing large result sets when the
 * application wants to keep the statement alive and does not know when it
 * will be destroyed.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementReleaseResultsets
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Fetch the next row of the result set
 *
 * @param rs - Result set handle
 *
 * @note
 * OCI_ResultsetFetchNext() works for both forward-only and scrollable result sets.
 *
 * @return
 * TRUE on success, or FALSE if:
 * - The result set is empty.
 * - The last row has already been fetched.
 * - An error occurred.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ResultsetFetchNext
(
    OCI_Resultset* rs
);

/**
 * @brief
 * Fetch the previous row of the result set
 *
 * @param rs - Result set handle
 *
 * @note
 * OCI_ResultsetFetchPrev() works ONLY for scrollable result sets.
 *
 * @return
 * TRUE on success, or FALSE if:
 * - The result set is empty.
 * - The first row has already been fetched.
 * - An error occurred.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ResultsetFetchPrev
(
    OCI_Resultset* rs
);

/**
 * @brief
 * Fetch the first row of the result set
 *
 * @param rs - Result set handle
 *
 * @note
 * OCI_ResultsetFetchFirst() works ONLY for scrollable result sets.
 *
 * @return
 * TRUE on success, or FALSE if:
 * - The result set is empty.
 * - An error occurred.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ResultsetFetchFirst
(
    OCI_Resultset* rs
);

/**
 * @brief
 * Fetch the last row of the result set
 *
 * @param rs - Result set handle
 *
 * @note
 * OCI_ResultsetFetchLast() works ONLY for scrollable result sets.
 *
 * @return
 * TRUE on success, or FALSE if:
 * - The result set is empty.
 * - An error occurred.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ResultsetFetchLast
(
    OCI_Resultset* rs
);

/**
 * @brief
 * Fetch the result set at a specific position
 *
 * @param rs      - Result set handle
 * @param mode    - Fetch direction
 * @param offset  - Fetch offset
 *
 * @note
 * Possible values for the 'mode' parameter are:
 *  - OCI_SFD_ABSOLUTE : Seek to an absolute row position.
 *  - OCI_SFD_RELATIVE : Seek relative to the current row.
 *
 * @note
 * OCI_ResultsetFetchSeek() works ONLY for scrollable result sets.
 *
 * @warning
 * If you intend to use OCI_ResultsetFetchSeek() on a scrollable statement and if any of the
 * selected columns is a REF CURSOR or a nested table, you must set the fetch size
 * to 1 using OCI_StatementSetFetchSize() before calling OCI_StatementGetResultset().
 * Otherwise, OCI_ResultsetFetchSeek() will fail with an OCI-10002 error.
 *
 * @return
 * TRUE on success, or FALSE if:
 * - The result set is empty.
 * - An error occurred.
 * - OCI_StatementSetFetchMode() has not been called with OCI_SFM_SCROLLABLE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ResultsetFetchSeek
(
    OCI_Resultset   * rs,
    OCI_FetchSeekMode mode,
    OCI_Int32         offset
);

/**
 * @brief
 * Retrieve the number of rows fetched so far
 *
 * @param rs - Result set handle
 *
 * @warning
 * This function returns 0 both when no rows have been fetched yet and on
 * failure (invalid handle). Use OCI_GetLastError() to
 * distinguish a legitimate 0 result from an error.
 *
 * @return
 * The number of rows fetched.
 *
 */

OCI_SYM_PUBLIC OCI_UInt64 OCI_API OCI_ResultsetGetRowCount
(
    OCI_Resultset* rs
);

/**
 * @brief
 * Retrieve the current row number
 *
 * @param rs - Result set handle
 *
 * @note
 * - OCI_ResultsetGetCurrentRow() returns the current row index starting from 0.
 * - If the result set has not been fetched or is empty, it returns -1.
 * - If the result set has been fully fetched, it returns the last fetched row index.
 *
 * @return
 * The current row index (0-based), or -1 as described above.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_ResultsetGetCurrentRow
(
    OCI_Resultset* rs
);

/**
 * @brief
 * Return the number of columns in the result set
 *
 * @param rs - Result set handle
 *
 * @return
 * The number of columns.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ResultsetGetColumnCount
(
    OCI_Resultset* rs
);

/**
 * @brief
 * Return the column object handle at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column index (0-based)
 *
 * @return
 * The column handle on success, or NULL if the index is out of bounds.
 *
 * Ownership: borrowed — the returned handle belongs to its parent handle; do not free it (calling OCI_XxxFree() on it is a no-op).
 */

OCI_SYM_PUBLIC OCI_Column* OCI_API OCI_ResultsetGetColumn
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the column object handle from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @note
 * The column name is case-insensitive.
 *
 * @return
 * The column handle on success, or NULL if no column is found with the given name.
 *
 * Ownership: borrowed — the returned handle belongs to the result set; do not free it. It remains valid until the result set is freed, while its content follows the current row.
 */

OCI_SYM_PUBLIC OCI_Column* OCI_API OCI_ResultsetGetColumnByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the index of a column in the result set from its name
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @note
 * The column name is case-insensitive.
 *
 * @note
 * Column indexes are 0-based in OCILIB.
 *
 * @return
 * The 0-based column index on success, or -1 if not found.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_ResultsetGetColumnIndex
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the name of the given column
 *
 * @param col   - Column handle
 *
 * @return
 * The column name string, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Column handle. Do not free or modify it.
 * It remains valid until the column is freed (explicitly or through its parent describe/type-info object).
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ColumnGetName
(
    OCI_Column* col
);

/**
 * @brief
 * Return the type of the given column
 *
 * @param col   - Column handle
 *
 * @note
 * Possible values are :
 *
 * - OCI_CDT_NUMERIC     : OCI_Int16, OCI_UInt16, OCI_Int32, OCI_UInt32, OCI_Int64, OCI_UInt64, OCI_Float, OCI_Double, OCI_Number*
 * - OCI_CDT_DATETIME    : OCI_Date *
 * - OCI_CDT_TEXT        : OCI_Char *
 * - OCI_CDT_LONG        : OCI_Long *
 * - OCI_CDT_CURSOR      : OCI_Statement *
 * - OCI_CDT_LOB         : OCI_Lob  *
 * - OCI_CDT_FILE        : OCI_File *
 * - OCI_CDT_TIMESTAMP   : OCI_Timestamp *
 * - OCI_CDT_INTERVAL    : OCI_Interval *
 * - OCI_CDT_RAW         : void *
 * - OCI_CDT_OBJECT      : OCI_Object *
 * - OCI_CDT_COLLECTION  : OCI_Collection *
 * - OCI_CDT_REF         : OCI_Reference *
 * - OCI_CDT_BOOLEAN     : OCI_Boolean
 * - OCI_CDT_XMLTYPE     : OCI_XmlType *
 * - OCI_CDT_VECTOR      : OCI_Vector *
 * - OCI_CDT_JSON        : OCI_Json *
 *
 * @return
 * The column type, or OCI_CDT_UNKNOWN on error.
 *
 */

OCI_SYM_PUBLIC OCI_SqlType OCI_API OCI_ColumnGetType
(
    OCI_Column* col
);

/**
 * @brief
 * Return the charset form of the given column
 *
 * @param col   - Column handle
 *
 * @note
 * Possible values are:
 * - OCI_CSF_NONE     : The column is not a character or LOB column.
 * - OCI_CSF_DEFAULT  : The column uses the server default character set.
 * - OCI_CSF_NATIONAL : The column uses the national server character set.
 *
 * @return
 * The charset form value.
 *
 */

OCI_SYM_PUBLIC OCI_CharsetForm OCI_API OCI_ColumnGetCharsetForm
(
    OCI_Column* col
);

/**
 * @brief
 * Return the Oracle SQL type name of the column data type
 *
 * @param col   - Column handle
 *
 * @note
 * For possible values, consult Oracle documentation.
 *
 * @return
 * The SQL type name string, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer is a string constant with static
 * storage duration. Do not free or modify it; it remains valid for the lifetime
 * of the program.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ColumnGetSqlType
(
    OCI_Column* col
);

/**
 * @brief
 * Return the Oracle SQL Full name including precision and size of the
 * column data type
 *
 * @param col    - Column handle
 * @param buffer - Buffer to store the full column type name and size
 * @param len    - Maximum size of the buffer in characters
 *
 * @note
 * This function returns a description that matches the one given by SQL*Plus.
 *
 * @return
 * The number of characters written into the buffer.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ColumnGetFullSqlType
(
    OCI_Column * col,
    OCI_Char   * buffer,
    OCI_UInt32   len
);

/**
 * @brief
 * Return the size of the column
 *
 * @param col   - Column handle
 *
 * @note
 * For all types, the size is expressed in bytes, except for character-based
 * columns that were created with a character-based size or of type NCHAR/NVARCHAR.
 *
 * @return
 * The column size.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ColumnGetSize
(
    OCI_Column* col
);

/**
 * @brief
 * Return the scale of the column for numeric columns
 *
 * @param col   - Column handle
 *
 * @return
 * The column scale.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_ColumnGetScale
(
    OCI_Column* col
);

/**
 * @brief
 * Return the precision of the column for numeric columns
 *
 * @param col   - Column handle
 *
 * @return
 * The column precision.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_ColumnGetPrecision
(
    OCI_Column* col
);

/**
 * @brief
 * Return the fractional precision of the column for timestamp and interval columns
 *
 * @param col   - Column handle
 *
 * @return
 * The fractional precision.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_ColumnGetFractionalPrecision
(
    OCI_Column* col
);

/**
 * @brief
 * Return the leading precision of the column for interval columns
 *
 * @param col   - Column handle
 *
 * @return
 * The leading precision.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_ColumnGetLeadingPrecision
(
    OCI_Column* col
);

/**
 * @brief
 * Return the nullable attribute of the column
 *
 * @param col   - Column handle
 *
 * @return
 * TRUE if the column is nullable, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ColumnGetNullable
(
    OCI_Column* col
);

/**
 * @brief
 * Return TRUE if the length of the column is character-length, or FALSE if
 * it is byte-length
 *
 * @param col - Column handle
 *
 * @note
 * This was introduced in Oracle 9i. For versions that do not support this
 * property, it always returns FALSE.
 *
 * @return
 * TRUE if the column uses character-length semantics, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ColumnGetCharUsed
(
    OCI_Column* col
);

/**
 * @brief
 * Return the column property flags
 *
 * @param col - Column handle
 *
 * @note
 * Possible flags are:
 * - OCI_CPF_NONE : The column has no flags or the OCI client does not support this call.
 * - OCI_CPF_IS_IDENTITY : The column is an IDENTITY column.
 * - OCI_CPF_IS_GEN_ALWAYS : The value is "ALWAYS GENERATED".
 * - OCI_CPF_IS_GEN_BY_DEFAULT_ON_NULL : The value is generated by default on NULL.
 * - OCI_CPF_IS_LPART : The column is an implicitly generated logical partitioning column
 *   for a container_map enabled object.
 * - OCI_CPF_IS_CONID : The column is a CON_ID column implicitly generated by CONTAINERS()
 *   or an ORIGIN_CON_ID column implicitly generated for Extended Data Link.
 *
 * @note
 * This was introduced in Oracle 12cR1.
 * For earlier versions, it always returns OCI_CPF_NONE.
 *
 * @return
 * The column property flags.
 *
 */

OCI_SYM_PUBLIC OCI_ColumnPropFlags OCI_API OCI_ColumnGetPropertyFlags
(
    OCI_Column* col
);

/**
* @brief
* Return the column collation ID
*
* @param col - Column handle
*
* Possible values:
*  - OCI_CCI_NONE
*  - OCI_CCI_NLS_COMP
*  - OCI_CCI_NLS_SORT
*  - OCI_CCI_NLS_SORT_CI
*  - OCI_CCI_NLS_SORT_AI
*  - OCI_CCI_NLS_SORT_CS
*  - OCI_CCI_NLS_SORT_VAR1
*  - OCI_CCI_NLS_SORT_VAR1_CI
*  - OCI_CCI_NLS_SORT_VAR1_AI
*  - OCI_CCI_NLS_SORT_VAR1_CS
*  - OCI_CCI_BINARY
*  - OCI_CCI_BINARY_CI
*  - OCI_CCI_BINARY_AI
*
* @note
* This was introduced in Oracle 12cR2.
* For earlier versions, it always returns OCI_CCI_NONE.
*
* @return
* The collation ID value.
*
 */

OCI_SYM_PUBLIC OCI_CollationID OCI_API OCI_ColumnGetCollationID
(
    OCI_Column* col
);

/**
* @brief
* Return the column dimension (for VECTOR type)
*
* @param col - Column handle
*
* @note
* This was introduced in Oracle 23.4.
* When the vector has a flexible dimension, it returns 0.
* For earlier versions or column types other than VECTOR, it always returns 0.
*
* @return
* The vector dimension, or 0 as described above.
*
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ColumnGetDimension
(
    OCI_Column* col
);

/**
 * @brief
 * Return the type information object associated with the column
 *
 * @param col - Column handle
 *
 * @note
 * This call is used only for Named Object typed and collection columns.
 *
 * @return
 * The type info handle, or NULL if the column is not a Named Object or a collection.
 *
 * Ownership: borrowed — the returned type-info handle belongs to the connection metadata cache; do not free it. It remains valid until the owning connection is freed.
 */

OCI_SYM_PUBLIC OCI_TypeInfo* OCI_API OCI_ColumnGetTypeInfo
(
    OCI_Column* col
);

/**
 * @brief
 * Check whether the column has a JSON schema constraint (23ai)
 *
 * @param col - Column
 *
 * @note
 * Requires Oracle client 23ai+.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ColumnHasJsonSchema
(
    OCI_Column * col
);

/**
 * @brief
 * Return whether a vector column is declared with SPARSE storage
 *
 * @param col - Column handle
 *
 * @note
 * Only relevant for vector columns (OCI_CDT_VECTOR).
 * Sparse vector storage requires Oracle 23ai RU 23.7.
 * For earlier versions and non-vector columns, it always returns FALSE.
 *
 * @return
 * TRUE if the column is declared VECTOR(n, format, SPARSE), otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ColumnIsVectorSparse
(
    OCI_Column * col
);

/**
 * @brief
 * Return the OCILIB object subtype of a column
 *
 * @param col - Column handle
 *
 * @note
 * This call is valid for the following OCILIB types:
 *
 * - OCI_CDT_LONG
 * - OCI_CDT_LOB
 * - OCI_CDT_FILE
 * - OCI_CDT_TIMESTAMP
 * - OCI_CDT_INTERVAL
 * - OCI_CDT_NUMERIC
 *
 * For OCI_Long type the possible values are:
 * - OCI_BLONG
 * - OCI_CLONG
 *
 * For OCI_Lob type the possible values are:
 * - OCI_BLOB
 * - OCI_CLOB
 * - OCI_NCLOB
 *
 * For OCI_File type the possible values are:
 * - OCI_BFILE
 * - OCI_CFILE
 *
 * For OCI_Timestamp type the possible values are:
 * - OCI_TIMESTAMP
 * - OCI_TIMESTAMP_TZ
 * - OCI_TIMESTAMP_LTZ
 *
 * For OCI_Interval type the possible values are:
 * - OCI_INTERVAL_YM
 * - OCI_INTERVAL_DS
 *
 * For numeric columns the possible values are:
 * - OCI_NUM_INT16
 * - OCI_NUM_INT32
 * - OCI_NUM_INT64
 * - OCI_NUM_UINT16
 * - OCI_NUM_UINT32
 * - OCI_NUM_UINT64
 * - OCI_NUM_DOUBLE
 * - OCI_NUM_FLOAT
 * - OCI_NUM_NUMBER
 *
 *  For vector columns the possible values are:
 * - OCI_VEC_FLEX
 * - OCI_VEC_FLOAT32
 * - OCI_VEC_FLOAT64
 * - OCI_VEC_INT8
 * - OCI_VEC_BINARY
 *
 * @warning
 * For numeric columns, the value may not be accurate.
 * OCI does not provide the exact SQL type of a numeric column (OCI_Int32, real, etc.).
 * OCI-based libraries can only infer some types in certain situations: OCI_Float, binary_float, binary_double, number.
 * For example:
 * - With the statement 'SELECT 101 FROM dual', OCI reports numeric type NUMBER.
 * - If a column is declared as "INT", OCI also reports NUMBER.
 *
 * @note
 * For all other OCILIB types, it returns OCI_UNKNOWN.
 *
 * @return
 * The column subtype, or OCI_UNKNOWN if not applicable.
 *
 */

OCI_SYM_PUBLIC OCI_SubType OCI_API OCI_ColumnGetSubType
(
    OCI_Column* col
);

/**
 * @brief
 * Set the numeric data type of the given structure member (identified by position in the
 * result set) to retrieve when calling OCI_ResultsetGetStruct()
 *
 * @param rs    - Result set handle
 * @param index - Column index (0-based)
 * @param type  - Numeric type
 *
 * @note
 * Possible values for parameter 'type':
 * - OCI_NUM_INT16
 * - OCI_NUM_UINT16
 * - OCI_NUM_INT32
 * - OCI_NUM_UINT32
 * - OCI_NUM_INT64
 * - OCI_NUM_UINT64
 * - OCI_NUM_DOUBLE
 * - OCI_NUM_FLOAT
 * - OCI_NUM_NUMBER
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ResultsetSetStructNumericType
(
    OCI_Resultset * rs,
    OCI_UInt32      index,
    OCI_NumericType type
);

/**
 * @brief
 * Set the numeric data type of the given structure member (identified by column name in the
 * result set) to retrieve when calling OCI_ResultsetGetStruct()
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 * @param type  - Numeric type
 *
 * @note
 * Possible values for parameter 'type':
 *   - OCI_NUM_INT16
 *   - OCI_NUM_UINT16
 *   - OCI_NUM_INT32
 *   - OCI_NUM_UINT32
 *   - OCI_NUM_INT64
 *   - OCI_NUM_UINT64
 *   - OCI_NUM_DOUBLE
 *   - OCI_NUM_FLOAT
 *   - OCI_NUM_NUMBER
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ResultsetSetStructNumericTypeByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name,
    OCI_NumericType  type
);

/**
 * @brief
 * Return the row column values into a single structure
 *
 * @param rs              - Result set handle
 * @param row_struct      - Pointer to user row structure
 * @param row_struct_ind  - Pointer to user indicator structure
 *
 * @note
 * Structure member values are contextual to the current row.
 * The returned values can go out of scope when the current row
 * changes by calling any OCI_FetchXXX() function.
 *
 * @par User row structure
 *
 * The user structure must have the same members as the result set.
 * Each column in the result set must have its equivalent in the structure.
 * Fields must be in the same order.
 *
 * The mapping rules are:
 *
 *   - LOBs (CLOB, NCLOB, BLOB) : OCI_Lob *
 *   - DATE                     : OCI_Date *
 *   - TIMESTAMPS               : OCI_Timestamp *
 *   - INTERVALS                : OCI_Interval *
 *   - LONG, LONG RAW           : OCI_Long *
 *   - REFs                     : OCI_Reference *
 *   - CURSOR, RESULTSET        : OCI_Statement *
 *   - OBJECTS, UDT             : OCI_Object *
 *   - Character columns (CHAR, VARCHAR, etc.) : OCI_Char *
 *   - All NUMERIC types:
 *        - Default : OCI_Int64
 *        - User-defined (see OCI_ResultsetSetStructNumericType())
 *
 * The user structure pointer is not mandatory.
 *
 * @par User row indicator structure
 *
 * This structure must have one OCI_Boolean field per column in
 * the result set and in the same member order.
 *
 * If the value of the given member is TRUE, it means the value in
 * the user row structure is NOT NULL; otherwise, it is NULL.
 *
 * The user indicator structure pointer is mandatory.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ResultsetGetStruct
(
    OCI_Resultset* rs,
    void         * row_struct,
    void         * row_struct_ind
);

/**
* @brief
* Return the current Number value of the column at the given index in the result set
*
* @param rs    - Result set handle
* @param index - Column position
*
* @note
* Column position is 0-based.
*
* @return
* The column current row value or 0 if index is out of bounds
*
* Ownership: borrowed — the returned handle belongs to the result set; do not free it. It remains valid until the result set is freed, while its content follows the current row.
 */

OCI_SYM_PUBLIC OCI_Number* OCI_API OCI_ResultsetGetNumber
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
* @brief
* Return the current number value of the column from its name in the result set
*
* @param rs    - Result set handle
* @param name  - Column name
*
* @note
* The column name is case-insensitive.
*
* @return
* The column current row value or 0 if no column found with the given name
*
* Ownership: borrowed — the returned handle belongs to the result set; do not free it. It remains valid until the result set is freed, while its content follows the current row.
 */

OCI_SYM_PUBLIC OCI_Number* OCI_API OCI_ResultsetGetNumberByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current OCI_Int16 value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or 0 if index is out of bounds
 *
 */

OCI_SYM_PUBLIC OCI_Int16 OCI_API OCI_ResultsetGetInt16
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current OCI_Int16 value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @note
 * The column name is case-insensitive.
 *
 * @return
 * The column current row value or 0 if no column found with the given name
 *
 */

OCI_SYM_PUBLIC OCI_Int16 OCI_API OCI_ResultsetGetInt16ByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current OCI_UInt16 value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or 0 if index is out of bounds
 *
 */

OCI_SYM_PUBLIC OCI_UInt16 OCI_API OCI_ResultsetGetUInt16
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current OCI_UInt16 value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @note
 * The column name is case-insensitive.
 *
 * @return
 * The column current row value or 0 if no column found with the given name
 *
 */

OCI_SYM_PUBLIC OCI_UInt16 OCI_API OCI_ResultsetGetUInt16ByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current integer value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or 0 if index is out of bounds
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_ResultsetGetInt32
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current integer value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @note
 * The column name is case-insensitive.
 *
 * @return
 * The column current row value or 0 if no column found with the given name
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_ResultsetGetInt32ByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current OCI_UInt32eger value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or 0 if index is out of bounds
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ResultsetGetUInt32
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current OCI_UInt32eger value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @note
 * The column name is case-insensitive.
 *
 * @return
 * The column current row value or 0 if no column found with the given name
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ResultsetGetUInt32ByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current big integer value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or 0 if index is out of bounds
 *
 */

OCI_SYM_PUBLIC OCI_Int64 OCI_API OCI_ResultsetGetInt64
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current big integer value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @note
 * The column name is case-insensitive.
 *
 * @return
 * The column current row value or 0 if no column found with the given name
 *
 */

OCI_SYM_PUBLIC OCI_Int64 OCI_API OCI_ResultsetGetInt64ByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current unsigned big integer value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or 0 if index is out of bounds
 *
 */

OCI_SYM_PUBLIC OCI_UInt64 OCI_API OCI_ResultsetGetUInt64
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current unsigned big integer value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @note
 * The column name is case-insensitive.
 *
 * @return
 * The column current row value or 0 if no column found with the given name
 *
 */

OCI_SYM_PUBLIC OCI_UInt64 OCI_API OCI_ResultsetGetUInt64ByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current boolean value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @note
 * SQL BOOLEAN columns (Oracle 23ai+) and PL/SQL BOOLEAN binds are both
 * supported through this getter.
 *
 * @warning
 * FALSE is returned for NULL columns as well. Use OCI_ResultsetIsColumnNull()
 * to distinguish NULL from a real FALSE value.
 *
 * @return
 * The column current row value or FALSE if index is out of bounds
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ResultsetGetBoolean
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current boolean value of the column from its name in the result set
 *
 * @param rs   - Result set handle
 * @param name - Column name
 *
 * @note
 * The column name is case-insensitive.
 *
 * @warning
 * FALSE is returned for NULL columns as well. Use
 * OCI_ResultsetIsColumnNullByName() to distinguish NULL from a real FALSE value.
 *
 * @return
 * The column current row value or FALSE if the column name is not found
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ResultsetGetBooleanByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current string value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @note
 * OCI_ResultsetGetString() performs an implicit conversion from the
 * following data types:
 *
 * - Numerics (based on the current connection handle numeric format).
 * - Binary doubles and floats (using the standard C library functions).
 * - OCI_Number (based on the current connection handle numeric format).
 * - OCI_Date (based on the current connection handle date format).
 * - OCI_Timestamp (based on the current connection handle date format).
 * - OCI_Interval (based on Oracle default conversion).
 * - OCI_Lob (for BLOBs, output is expressed in hexadecimal).
 * - OCI_Long (for BLONGs, output is expressed in hexadecimal).
 * - OCI_File ("[directory]/[name]" will be output).
 * - OCI_Object (textual SQL string representation).
 * - OCI_Collection (textual SQL string representation).
 * - RAW buffer (expressed in hexadecimal).
 * - OCI_Statement (SQL statement string or cursor name).
 *
 * @warning
 * For non-string columns, the conversion is performed on every call, for every
 * fetched row. On performance-critical fetch loops, prefer the typed getters
 * (OCI_ResultsetGetInt32(), OCI_ResultsetGetDate(), ...) and convert to text only where needed.
 * The produced text also depends on session settings: numeric, date and
 * timestamp formats come from the current connection formats (see
 * OCI_EnvironmentSetFormat() / OCI_EnvironmentGetFormat()); other types follow Oracle default/NLS
 * conversion rules. Do not rely on the output as a stable serialized form.
 *
 * @return
 * The column current row value or NULL if index is out of bounds
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Resultset handle. Do not free or modify it.
 * It remains valid until the next fetch call (OCI_ResultsetFetchNext(), OCI_ResultsetFetchPrev(), ...) or scroll on the resultset, or the resultset/statement is freed.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ResultsetGetString
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current string value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @note
 * The column name is case-insensitive.
 *
 * @note
 * Same conversion rules, costs and format dependencies as OCI_ResultsetGetString().
 * See OCI_ResultsetGetString() documentation for details.
 *
 * @return
 * The column current row value or NULL if no column found with the given name
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Resultset handle. Do not free or modify it.
 * It remains valid until the next fetch call (OCI_ResultsetFetchNext(), OCI_ResultsetFetchPrev(), ...) or scroll on the resultset, or the resultset/statement is freed.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ResultsetGetStringByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Copy the current raw value of the column at the given index into the specified buffer
 *
 * @param rs     - Result set handle
 * @param index  - Column position
 * @param buffer - Buffer to receive the raw value
 * @param len    - Maximum size of the buffer in bytes
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The number of bytes copied into the buffer on success, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ResultsetGetRaw
(
    OCI_Resultset* rs,
    OCI_UInt32     index,
    void         * buffer,
    OCI_UInt32     len
);

/**
 * @brief
 * Copy the current raw value of the column from its name into the specified buffer
 *
 * @param rs     - Result set handle
 * @param name   - Column name
 * @param buffer - Buffer to receive the raw value
 * @param len    - Maximum size of the buffer in bytes
 *
 * @note
 * The column name is case-insensitive.
 *
 * @return
 * The number of bytes copied into the buffer on success, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ResultsetGetRawByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name,
    void           * buffer,
    OCI_UInt32       len
);

/**
 * @brief
 * Return the current OCI_Double value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or 0.0 if index is out of bounds
 *
 */

OCI_SYM_PUBLIC OCI_Double OCI_API OCI_ResultsetGetDouble
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current OCI_Double value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @note
 * The column name is case-insensitive.
 *
 * @return
 * The column current row value or 0.0 if no column found with the given name
 *
 */

OCI_SYM_PUBLIC OCI_Double OCI_API OCI_ResultsetGetDoubleByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current OCI_Float value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or 0.0 if index is out of bounds
 *
 */

OCI_SYM_PUBLIC OCI_Float OCI_API OCI_ResultsetGetFloat
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current OCI_Float value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @note
 * The column name is case-insensitive.
 *
 * @return
 * The column current row value or 0.0 if no column found with the given name
 *
 */

OCI_SYM_PUBLIC OCI_Float OCI_API OCI_ResultsetGetFloatByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current date value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or NULL if index is out of bounds
 *
 * Ownership: borrowed — the returned handle belongs to the result set (or parent handle);
 * do not free it (OCI_XxxFree() is a no-op).
 */

OCI_SYM_PUBLIC OCI_Date* OCI_API OCI_ResultsetGetDate
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current date value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @return
 * The column current row value or NULL if no column found with the given name
 *
 * Ownership: borrowed — the returned handle belongs to the result set; do not free it. It remains valid until the result set is freed, while its content follows the current row.
 */

OCI_SYM_PUBLIC OCI_Date* OCI_API OCI_ResultsetGetDateByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current timestamp value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or NULL if index is out of bounds
 *
 * Ownership: borrowed — the returned handle belongs to the result set (or parent handle);
 * do not free it (OCI_XxxFree() is a no-op).
 */

OCI_SYM_PUBLIC OCI_Timestamp* OCI_API OCI_ResultsetGetTimestamp
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current timestamp value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @return
 * The column current row value or NULL if no column found with the given name
 *
 * Ownership: borrowed — the returned handle belongs to the result set; do not free it. It remains valid until the result set is freed, while its content follows the current row.
 */

OCI_SYM_PUBLIC OCI_Timestamp* OCI_API OCI_ResultsetGetTimestampByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current interval value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or NULL if index is out of bounds
 *
 * Ownership: borrowed — the returned handle belongs to the result set (or parent handle);
 * do not free it (OCI_XxxFree() is a no-op).
 */

OCI_SYM_PUBLIC OCI_Interval* OCI_API OCI_ResultsetGetInterval
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current interval value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @return
 * The column current row value or NULL if no column found with the given name
 *
 * Ownership: borrowed — the returned handle belongs to the result set; do not free it. It remains valid until the result set is freed, while its content follows the current row.
 */

OCI_SYM_PUBLIC OCI_Interval* OCI_API OCI_ResultsetGetIntervalByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current cursor value (Nested table) of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or NULL if index is out of bounds
 *
 * Ownership: borrowed — the returned handle belongs to its parent handle; do not free it (calling OCI_XxxFree() on it is a no-op).
 */

OCI_SYM_PUBLIC OCI_Statement* OCI_API OCI_ResultsetGetCursor
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current cursor value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @return
 * The column current row value or NULL if no column found with the given name
 *
 * Ownership: borrowed — the returned handle belongs to the result set; do not free it. It remains valid until the result set is freed, while its content follows the current row.
 */

OCI_SYM_PUBLIC OCI_Statement* OCI_API OCI_ResultsetGetCursorByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current lob value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or NULL if index is out of bounds
 *
 * Ownership: borrowed — the returned handle belongs to the result set (or parent handle);
 * do not free it (OCI_XxxFree() is a no-op).
 */

OCI_SYM_PUBLIC OCI_Lob* OCI_API OCI_ResultsetGetLob
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current lob value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @return
 * The column current row value or NULL if no column found with the given name
 *
 * Ownership: borrowed — the returned handle belongs to the result set; do not free it. It remains valid until the result set is freed, while its content follows the current row.
 */

OCI_SYM_PUBLIC OCI_Lob* OCI_API OCI_ResultsetGetLobByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current JSON value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or NULL if index is out of bounds
 *
 * Ownership: borrowed — the returned handle belongs to the result set; do not free it. It remains valid until the result set is freed, while its content follows the current row.
 */

OCI_SYM_PUBLIC OCI_Json* OCI_API OCI_ResultsetGetJson
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current JSON value of the column at the given name in the result set
 *
 * @param rs   - Result set handle
 * @param name - Column name
 *
 * @return
 * The column current row value or NULL if no column found with the given name
 *
 * Ownership: borrowed — the returned handle belongs to the result set; do not free it. It remains valid until the result set is freed, while its content follows the current row.
 */

OCI_SYM_PUBLIC OCI_Json* OCI_API OCI_ResultsetGetJsonByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current File value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or NULL if index is out of bounds
 *
 * Ownership: borrowed — the returned handle belongs to the result set (or parent handle);
 * do not free it (OCI_XxxFree() is a no-op).
 */

OCI_SYM_PUBLIC OCI_File* OCI_API OCI_ResultsetGetFile
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current File value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @return
 * The column current row value or NULL if no column found with the given name
 *
 * Ownership: borrowed — the returned handle belongs to the result set; do not free it. It remains valid until the result set is freed, while its content follows the current row.
 */

OCI_SYM_PUBLIC OCI_File* OCI_API OCI_ResultsetGetFileByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current Object value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or NULL if index is out of bounds
 *
 * Ownership: borrowed — the returned handle belongs to the result set (or parent handle);
 * do not free it (OCI_XxxFree() is a no-op).
 */

OCI_SYM_PUBLIC OCI_Object* OCI_API OCI_ResultsetGetObject
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current Object value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @return
 * The column current row value or NULL if no column found with the given name
 *
 * Ownership: borrowed — the returned handle belongs to the result set; do not free it. It remains valid until the result set is freed, while its content follows the current row.
 */

OCI_SYM_PUBLIC OCI_Object* OCI_API OCI_ResultsetGetObjectByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current Collection value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or NULL if index is out of bounds
 *
 * Ownership: borrowed — the returned handle belongs to the result set (or parent handle);
 * do not free it (OCI_XxxFree() is a no-op).
 */

OCI_SYM_PUBLIC OCI_Collection* OCI_API OCI_ResultsetGetCollection
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current Collection value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @return
 * The column current row value or NULL if no column found with the given name
 *
 * Ownership: borrowed — the returned handle belongs to the result set; do not free it. It remains valid until the result set is freed, while its content follows the current row.
 */

OCI_SYM_PUBLIC OCI_Collection* OCI_API OCI_ResultsetGetCollectionByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current Ref value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or NULL if index is out of bounds
 *
 * Ownership: borrowed — the returned handle belongs to the result set (or parent handle);
 * do not free it (OCI_XxxFree() is a no-op).
 */

OCI_SYM_PUBLIC OCI_Reference* OCI_API OCI_ResultsetGetReference
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current Ref value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @return
 * The column current row value or NULL if no column found with the given name
 *
 * Ownership: borrowed — the returned handle belongs to the result set; do not free it. It remains valid until the result set is freed, while its content follows the current row.
 */

OCI_SYM_PUBLIC OCI_Reference* OCI_API OCI_ResultsetGetReferenceByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current XmlType value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or NULL if index is out of bounds
 *
 * Ownership: borrowed — the returned handle belongs to the result set; do not free it. It remains valid until the result set is freed, while its content follows the current row.
 */

OCI_SYM_PUBLIC OCI_XmlType* OCI_API OCI_ResultsetGetXmlType
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current XmlType value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @return
 * The column current row value or NULL if no column found with the given name
 *
 * Ownership: borrowed — the returned handle belongs to the result set; do not free it. It remains valid until the result set is freed, while its content follows the current row.
 */

OCI_SYM_PUBLIC OCI_XmlType* OCI_API OCI_ResultsetGetXmlTypeByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current Vector value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or NULL if index is out of bounds
 *
 * Ownership: borrowed — the returned handle belongs to the result set; do not free it. It remains valid until the result set is freed, while its content follows the current row.
 */

OCI_SYM_PUBLIC OCI_Vector* OCI_API OCI_ResultsetGetVector
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current Vector value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @return
 * The column current row value or NULL if no column found with the given name
 *
 * Ownership: borrowed — the returned handle belongs to the result set; do not free it. It remains valid until the result set is freed, while its content follows the current row.
 */

OCI_SYM_PUBLIC OCI_Vector* OCI_API OCI_ResultsetGetVectorByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the current Long value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row value or NULL if index is out of bounds
 *
 * Ownership: borrowed — the returned handle belongs to the result set (or parent handle);
 * do not free it (OCI_XxxFree() is a no-op).
 */

OCI_SYM_PUBLIC OCI_Long* OCI_API OCI_ResultsetGetLong
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the current Long value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @return
 * The column current row value or NULL if no column found with the given name
 *
 * Ownership: borrowed — the returned handle belongs to the result set; do not free it. It remains valid until the result set is freed, while its content follows the current row.
 */

OCI_SYM_PUBLIC OCI_Long* OCI_API OCI_ResultsetGetLongByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Check if the current row value is null for the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * TRUE if the value is null, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ResultsetIsColumnNull
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the size of the value of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @warning
 * For binds of type OCI_CDT_TEXT (strings), the returned value is expressed in
 * number of characters.
 *
 * @return
 * The value size, or 0 if the value is NULL.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ResultsetGetDataSize
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @brief
 * Return the size of the value of the column from its name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @warning
 * For binds of type OCI_CDT_TEXT (strings), the returned value is expressed in
 * number of characters.
 *
 * @return
 * The value size, or 0 if the value is NULL.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ResultsetGetDataSizeByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Check if the current row value is null for the column of the given name in the result set
 *
 * @param rs    - Result set handle
 * @param name  - Column name
 *
 * @return
 * TRUE if the value is null, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ResultsetIsColumnNullByName
(
    OCI_Resultset  * rs,
    const OCI_Char * name
);

/**
 * @brief
 * Return the statement handle associated with a result set handle
 *
 * @param rs - Result set handle
 *
 * @return
 * The statement handle, or NULL on failure.
 *
 * Ownership: borrowed — the returned handle belongs to the result set; do not free it. It remains valid until the result set is freed, while its content follows the current row.
 */

OCI_SYM_PUBLIC OCI_Statement* OCI_API OCI_ResultsetGetStatement
(
    OCI_Resultset* rs
);

/**
 * @brief
 * Return the current row data length of the column at the given index in the result set
 *
 * @param rs    - Result set handle
 * @param index - Column position
 *
 * @note
 * Column position is 0-based.
 *
 * @return
 * The column current row data length, or 0 if the index is out of bounds.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ResultsetGetDataLength
(
    OCI_Resultset* rs,
    OCI_UInt32     index
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiPlSql PL/SQL Support
  * @{
  *
  * OCILIB has strong PL/SQL support:
  *
  * - Blocks, procedures, and functions can be used with OCILIB statements.
  * - REF CURSORs.
  * - Nested tables.
  * - Tables (indexed by integer types).
  * - Access to the server-side output generated by the DBMS_OUTPUT package.
  *
  * Stored procedure/function calls and block declarations are performed like regular
  * SQL calls using OCI_StatementPrepare(), OCI_StatementExecutePrepared(), OCI_StatementExecute(), and
  * OCI_StatementExecuteFormat() functions.
  *
  * All PL/SQL statements must:
  *
  * - Start with a 'BEGIN' or 'DECLARE' keyword.
  * - End with an 'END;' keyword.
  *
  * Binding host arrays to PL/SQL tables is done with OCI_BindArrayXXX() calls.
  *
  * @par Using a PL/SQL block with OCILIB
  * @include plsql_block.c
  *
  * @par Binding host arrays to PL/SQL table parameters of a stored procedure
  * @include plsql_table.c
  *
  * @par Retrieve the output generated by the DBMS_OUTPUT package on the server
  * @include output.c
  *
 */

/**
   * @brief
   * Enable the server output
   *
   * @param con     - Connection handle
   * @param bufsize - Server buffer maximum size (server side)
   * @param arrsize - Number of lines to retrieve per server round-trip
   * @param lnsize  - Maximum size of one line
   *
   * @note
   * This call is equivalent to the command 'SET SERVEROUTPUT ON' in SQL*Plus.
   *
   * @note
   * 'bufsize' minimum value is 2000, maximum is 1000000 with Oracle < 10.2g, and unlimited above.
   *
   * @note
   * 'lnsize' maximum value is 255 with Oracle < 10gR2, and 32767 above.
   *
   * @warning
   * If OCI_ConnectionEnableServerOutput() is not called, OCI_ConnectionGetServerOutput() will return NULL.
   *
   * @return
   * TRUE on success, otherwise FALSE.
   *
    */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ConnectionEnableServerOutput
(
    OCI_Connection* con,
    OCI_UInt32      bufsize,
    OCI_UInt32      arrsize,
    OCI_UInt32      lnsize
);

/**
 * @brief
 * Disable the server output
 *
 * @param con - Connection handle
 *
 * @note
 * After this call, OCI_ConnectionGetServerOutput() will return NULL.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ConnectionDisableServerOutput
(
    OCI_Connection* con
);

/**
 * @brief
 * Retrieve one line of the server buffer
 *
 * @param con   - Connection handle
 *
 * @note
 * Internally, OCILIB retrieves the server buffer through an array of lines in
 * order to minimize round-trips with the server.
 *
 * @return
 * A server output buffer line, or NULL if the server buffer is empty.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Connection handle. Do not free or modify it.
 * It remains valid until the next OCI_ConnectionGetServerOutput() call on it, or OCI_ConnectionDisableServerOutput()/OCI_ConnectionFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ConnectionGetServerOutput
(
    OCI_Connection* con
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiCollections Oracle collections (VARRAYS and Nested Tables)
  * @{
  *
  * OCILIB supports all Oracle collections:
  *
  * - PL/SQL Tables: Only available in PL/SQL, unbounded, sparse arrays of
  *                  homogeneous elements.
  * - VARRAYS      : Available in SQL and PL/SQL, bounded arrays of
  *                  homogeneous elements.
  * - Nested Tables: Available in SQL and PL/SQL, unbounded arrays of
  *                  homogeneous elements that can become sparse through deletions.
  *
  * PL/SQL tables are implemented by binding regular C arrays with the array
  * interface (using OCI_BindArrayOfXXX() calls).
  *
  * VARRAYS and Nested Tables are implemented in OCILIB with the type OCI_Collection.
  * It is possible to bind and fetch VARRAYS and Nested Tables using OCI_Collection handles.
  *
  * It is also possible to declare local collections based on a database type without using queries.
  *
  * OCI (and thus OCILIB) offers the ability to access collection elements:
  *
  * - Directly by index (OCI_CollectionGetElementByIndex() and OCI_CollectionSetElementByIndex()).
  * - Using an iterator (OCI_Iterator) to iterate through the collection
  *   (OCI_IteratorGetNext(), OCI_IteratorGetPrev()).
  *
  * Collection items are implemented through the type OCI_Element and use the series
  * of calls OCI_ElemGetXXX() and OCI_ElemSetXXX() to manipulate element
  * content values.
  *
  * @par Example
  * @include collection.c
  *
 */

/**
   * @brief
   * Create a local collection instance
   *
   * @param typinf - Type info handle of the collection type descriptor
   *
   * @return
   * The collection object handle on success, or NULL on failure.
   *
   * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Collection* OCI_API OCI_CollectionCreate
(
    OCI_TypeInfo* typinf
);

/**
 * @brief
 * Free a local collection
 *
 * @param coll - Collection handle
 *
 * @warning
 * Only collections created with OCI_CollectionCreate() should be freed
 * by OCI_CollectionFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_CollectionFree
(
    OCI_Collection* coll
);

/**
 * @brief
 * Create an array of Collection objects
 *
 * @param typinf - Object type (type info handle)
 * @param nbelem - Number of elements in the array
 *
 * @note
 * See OCI_ObjectCreate() for more details.
 *
 * @return
 * The Collection handle array on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Collection** OCI_API OCI_CollectionArrayCreate
(
    OCI_TypeInfo * typinf,
    OCI_UInt32     nbelem
);

/**
 * @brief
 * Free an array of Collection objects
 *
 * @param colls - Array of Collection objects
 *
 * @warning
 * Only arrays of Collections created with OCI_CollectionArrayCreate()
 * should be freed by OCI_CollectionArrayFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_CollectionArrayFree
(
    OCI_Collection** colls
);

/**
 * @brief
 * Copy a collection to another one
 *
 * @param coll     - Destination Collection handle
 * @param coll_src - Source Collection handle
 *
 * @note
 * Oracle performs a deep copy of the collection content.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_CollectionCopy
(
    OCI_Collection* coll,
    OCI_Collection* coll_src
);

/**
 * @brief
 * Clone a collection instance
 *
 * @param coll - Collection handle to clone
 *
 * @return
 * A new collection handle holding an independent copy of the source value on
 * success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with OCI_CollectionFree().

 * @note
 * The clone is created from the type descriptor of the source collection.
 *
 */

OCI_SYM_PUBLIC OCI_Collection* OCI_API OCI_CollectionClone
(
    OCI_Collection *coll
);

/**
 * @brief
 * Return the type info object associated with the collection
 *
 * @param coll - Collection handle
 *
 * @return
 * The type info handle, or NULL on failure.
 *
 * Ownership: borrowed — the returned type-info handle belongs to the connection metadata cache; do not free it. It remains valid until the owning connection is freed.
 */

OCI_SYM_PUBLIC OCI_TypeInfo* OCI_API OCI_CollectionGetTypeInfo
(
    OCI_Collection* coll
);

/**
 * @brief
 * Return the collection type
 *
 * @param coll - Collection handle
 *
 * @note
 * Current collection types are:
 *
 * - OCI_COLL_VARRAY: Oracle VARRAY
 * - OCI_COLL_NESTED_TABLE: Oracle Nested Table
 *
 * @return
 * The collection type, or OCI_UNKNOWN if the collection handle is NULL.
 *
 */

OCI_SYM_PUBLIC OCI_CollType OCI_API OCI_CollectionGetType
(
    OCI_Collection* coll
);

/**
 * @brief
 * Return the maximum number of elements of the given collection
 *
 * @param coll - Collection handle
 *
 * @return
 * The maximum number of elements.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_CollectionGetMax
(
    OCI_Collection* coll
);

/**
 * @brief
 * Return the total number of elements of the given collection
 *
 * @param coll - Collection handle
 *
 * @return
 * The total number of elements.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_CollectionGetSize
(
    OCI_Collection* coll
);

/**
 * @brief
 * Return the current number of elements of the given collection
 *
 * @param coll - Collection handle
 *
 * @note
 * - For VARRAYs, it returns the same value as OCI_CollectionGetSize() since VARRAYs cannot contain holes.
 * - For Nested Tables (sparse collections that can have holes), it returns the total number
 *   of elements minus the number of deleted elements.
 *
 * @return
 * The current number of elements.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_CollectionGetCount
(
    OCI_Collection* coll
);

/**
 * @brief
 * Trims the given number of elements from the end of the collection
 *
 * @param coll    - Collection handle
 * @param nb_elem - Number of elements to trim
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_CollectionTrim
(
    OCI_Collection * coll,
    OCI_UInt32       nb_elem
);

/**
 * @brief
 * Clear all items of the given collection
 *
 * @param coll - Collection handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_CollectionClear
(
    OCI_Collection* coll
);

/**
 * @brief
 * Return the element at the given position in the collection
 *
 * @param coll  - Collection handle
 * @param index - Index of the destination element
 *
 * @note
 * Collection indexes start at position 0.
 *
 * @warning
 * This call fails if the collection is a string-indexed associative array
 * (see OCI_CollectionGetKeyType()); use the ByKey() counterpart instead.
 *
 * @return
 * The element handle on success, or NULL on failure.
 *
 * Ownership: borrowed — the returned element belongs to the collection and is reused by subsequent element access on the same collection; do not free it.
 */

OCI_SYM_PUBLIC OCI_Element* OCI_API OCI_CollectionGetElementByIndex
(
    OCI_Collection * coll,
    OCI_UInt32       index
);

/**
 * @brief
 * Assign the given element value to the element at the given position in
 * the collection
 *
 * @param coll  - Collection handle
 * @param index - Index of the destination element
 * @param elem  - Source element handle to assign
 *
 * @note
 * Collection indexes start at position 0.
 *
 * @warning
 * This call fails if the collection is a string-indexed associative array
 * (see OCI_CollectionGetKeyType()); use the ByKey() counterpart instead.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_CollectionSetElementByIndex
(
    OCI_Collection * coll,
    OCI_UInt32       index,
    OCI_Element    * elem
);

/**
 * @brief
 * Append the given element at the end of the collection
 *
 * @param coll  - Collection handle
 * @param elem  - Element handle to add
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_CollectionAppend
(
    OCI_Collection* coll,
    OCI_Element   * elem
);

/**
 * @brief
 * Convert a collection handle value to a string
 *
 * @param coll   - Collection handle
 * @param buffer - Destination buffer (NULL to query the output length)
 * @param length - In: buffer capacity in characters, terminating NUL included
 *                 Out: number of characters written, or output length on query/failure, NUL excluded
 *
 * @note
 * Uses the unified text output convention: call it with a NULL buffer to get a length sufficient
 * to hold the output. The queried length is exact when it can be computed directly; otherwise it is
 * the smallest safe upper bound that can be determined without rendering the value.
 * If the buffer is too small, \p length receives the required length, the buffer is set to an
 * empty string and the call fails with OCI_ERR_BUFFER_TOO_SMALL.
 *
 * @note
 * The resulting string is similar to the SQL*Plus output for collections.
 * For RAW and BLOB attributes, their binary values are converted to hexadecimal strings.
 *
 * @warning
 * This convenience method should not be used when performance matters. It is usually called twice (for buffer length
 * computation) and must also handle quotes within strings.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_CollectionToText
(
    OCI_Collection *coll,
    OCI_Char       *buffer,
    OCI_Size       *length
);

/**
 * @brief
 * Delete the element at the given position in the Nested Table Collection
 *
 * @param coll  - Collection handle
 * @param index - Index of the element to delete
 *
 * @note
 * Collection indexes start at position 0.
 *
 * @warning
 * OCI_CollectionDeleteElementByIndex() is only valid for nested tables.
 *
 * @warning
 * This call fails if the collection is a string-indexed associative array
 * (see OCI_CollectionGetKeyType()); use the ByKey() counterpart instead.
 *
 * @return
 * - If the input collection is a Nested Table, it returns TRUE if the element
 *   is successfully deleted, or FALSE on error.
 * - If the input collection is a VARRAY, it always returns FALSE without raising an exception.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_CollectionDeleteElementByIndex
(
    OCI_Collection * coll,
    OCI_UInt32       index
);

/**
 * @brief
 * Return the key type of an associative array (index-by table) collection
 *
 * @param coll - Collection handle
 *
 * @note
 * Associative arrays (index-by tables) can be indexed either by numbers or by
 * strings. The key functions OCI_CollectionKeyExists(),
 * OCI_CollectionGetElementByKey(), OCI_CollectionSetElementByKey() and
 * OCI_CollectionDeleteElementByKey() only apply to string-indexed associative arrays
 * (aka IBVC - index-by varchar2 collections), for which this function returns
 * OCI_CKT_STRING.
 *
 * @note
 * This call works with any Oracle client version: OCI_CKT_NUMBER is returned
 * for numeric-indexed associative arrays even on clients predating 23.6, since
 * string-indexed collections cannot be manipulated by such clients anyway.
 * Detecting an actual string key type requires Oracle client 23.6 or higher.
 *
 * @return
 * - OCI_CKT_STRING if the collection is a string-indexed associative array.
 * - OCI_CKT_NUMBER if the collection is a numeric-indexed associative array.
 * - OCI_CKT_UNKNOWN for other collection types or on failure.
 *
 */

OCI_SYM_PUBLIC OCI_CollKeyType OCI_API OCI_CollectionGetKeyType
(
    OCI_Collection * coll
);

/**
 * @brief
 * Test whether the given string key exists in a string-indexed associative array
 *
 * @param coll - Collection handle
 * @param key  - Key string to look up
 *
 * @warning
 * This call requires Oracle client 23.6 or higher and a string-indexed
 * associative array (IBVC) collection.
 *
 * @return
 * TRUE if the key exists, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_CollectionKeyExists
(
    OCI_Collection * coll,
    const OCI_Char * key
);

/**
 * @brief
 * Return the element associated with the given string key in a string-indexed
 * associative array
 *
 * @param coll - Collection handle
 * @param key  - Key string of the element to retrieve
 *
 * @warning
 * This call requires Oracle client 23.6 or higher and a string-indexed
 * associative array (IBVC) collection (see OCI_CollectionGetKeyType());
 * it fails on numeric-indexed collections, varrays and nested tables.
 *
 * @return
 * The element handle on success, or NULL if the key does not exist or on
 * failure.
 *
 * Ownership: borrowed — the returned element belongs to the collection and is reused by subsequent element access on the same collection; do not free it.
 */

OCI_SYM_PUBLIC OCI_Element* OCI_API OCI_CollectionGetElementByKey
(
    OCI_Collection * coll,
    const OCI_Char * key
);

/**
 * @brief
 * Assign the given element value to the element associated with the given
 * string key in a string-indexed associative array
 *
 * @param coll - Collection handle
 * @param key  - Key string of the element to assign
 * @param elem - Source element handle to assign
 *
 * @note
 * If the key does not exist yet, it is created.
 *
 * @warning
 * This call requires Oracle client 23.6 or higher and a string-indexed
 * associative array (IBVC) collection (see OCI_CollectionGetKeyType());
 * it fails on numeric-indexed collections, varrays and nested tables.
 *
 * @warning
 * OCI does not preserve element null indicators in string-indexed associative
 * arrays: assigning an element whose indicator is OCI_IND_NULL creates the
 * key but the element reads back as NOT NULL with an undefined value.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_CollectionSetElementByKey
(
    OCI_Collection * coll,
    const OCI_Char * key,
    OCI_Element    * elem
);

/**
 * @brief
 * Delete the element associated with the given string key in a string-indexed
 * associative array
 *
 * @param coll - Collection handle
 * @param key  - Key string of the element to delete
 *
 * @warning
 * This call requires Oracle client 23.6 or higher and a string-indexed
 * associative array (IBVC) collection (see OCI_CollectionGetKeyType());
 * it fails on numeric-indexed collections, varrays and nested tables.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_CollectionDeleteElementByKey
(
    OCI_Collection * coll,
    const OCI_Char * key
);

/**
 * @brief
 * Create an iterator handle to iterate through a collection
 *
 * @param coll  - Collection handle
 *
 * @return
 * The iterator handle on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Iterator* OCI_API OCI_IteratorCreate
(
    OCI_Collection* coll
);

/**
 * @brief
 * Free an iterator handle
 *
 * @param iter - Iterator handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_IteratorFree
(
    OCI_Iterator* iter
);

/**
 * @brief
 * Get the next element in the collection
 *
 * @param iter - Iterator handle
 *
 * @return
 * The element handle on success, or NULL if:
 * - The collection is empty.
 * - The iterator is already positioned on the last element.
 * - An error occurred.
 *
 * Ownership: borrowed — the returned element belongs to the iterator and is reused by iterator navigation; do not free it.
 */

OCI_SYM_PUBLIC OCI_Element* OCI_API OCI_IteratorGetNext
(
    OCI_Iterator* iter
);

/**
 * @brief
 * Get the previous element in the collection
 *
 * @param iter - Iterator handle
 *
 * @return
 * The element handle on success, or NULL if:
 * - The collection is empty.
 * - The iterator is already positioned on the first element.
 * - An error occurred.
 *
 * Ownership: borrowed — the returned element belongs to the iterator and is reused by iterator navigation; do not free it.
 */

OCI_SYM_PUBLIC OCI_Element* OCI_API OCI_IteratorGetPrev
(
    OCI_Iterator* iter
);

/**
 * @brief
 * Get the current element in the collection
 *
 * @param iter - Iterator handle
 *
 * @return
 * The element handle on success, or NULL if:
 * - The collection is empty.
 * - An error occurred.
 *
 * Ownership: borrowed — the returned element belongs to the iterator and is reused by iterator navigation; do not free it.
 */

OCI_SYM_PUBLIC OCI_Element* OCI_API OCI_IteratorGetCurrent
(
    OCI_Iterator* iter
);

/**
 * @brief
 * Get the string key of the current element in a string-indexed associative array
 *
 * @param iter - Iterator handle
 *
 * @warning
 * This call requires Oracle client 23.6 or higher and a string-indexed
 * associative array (IBVC) collection.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Iterator handle.
 * Do not free or modify it. It remains valid until the next iterator navigation/key
 * call on the same iterator or until the iterator is freed.
 *
 * @return
 * The current key, or NULL if the iterator is not positioned on an element or
 * on error.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_IteratorGetCurrentKey
(
    OCI_Iterator* iter
);

/**
 * @brief
 * Create a local collection element instance based on a collection type
 * descriptor
 *
 * @param typinf  - Type info handle
 *
 * @return
 * The collection element handle on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Element* OCI_API OCI_ElementCreate
(
    OCI_TypeInfo* typinf
);

/**
 * @brief
 * Free a local collection element
 *
 * @param elem   - Element handle
 *
 * @warning
 * Only elements created with OCI_ElementCreate() should be freed
 * by OCI_ElementFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementFree
(
    OCI_Element* elem
);

/**
* @brief
* Return the OCI_Boolean value of the given collection element
*
* @param elem   - Element handle
*
* @warning
* OCI_ElementGetBoolean() returns a valid value only for collection elements of OCI_Boolean type (PL/SQL BOOLEAN and, on Oracle 23ai+, SQL BOOLEAN).
*
* @return
* The OCI_Boolean value, or FALSE on failure.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementGetBoolean
(
    OCI_Element* elem
);

/**
* @brief
* Return the Number value of the given collection element
*
* @param elem   - Element handle
*
* @return
* The Number handle, or NULL on failure.
*
* Ownership: borrowed — the returned handle belongs to the element; do not free it. It remains valid until the element is reused or freed.
 */

OCI_SYM_PUBLIC OCI_Number* OCI_API OCI_ElementGetNumber
(
    OCI_Element* elem
);

/**
 * @brief
 * Return the OCI_Int16 value of the given collection element
 *
 * @param elem   - Element handle
 *
 * @return
 * The OCI_Int16 value, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_Int16 OCI_API OCI_ElementGetInt16
(
    OCI_Element* elem
);

/**
 * @brief
 * Return the OCI_UInt16 value of the given collection element
 *
 * @param elem   - Element handle
 *
 * @return
 * The OCI_UInt16 value, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt16 OCI_API OCI_ElementGetUInt16
(
    OCI_Element* elem
);

/**
 * @brief
 * Return the OCI_Int32 value of the given collection element
 *
 * @param elem   - Element handle
 *
 * @return
 * The OCI_Int32 value, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_ElementGetInt32
(
    OCI_Element* elem
);

/**
 * @brief
 * Return the OCI_UInt32 value of the given collection element
 *
 * @param elem   - Element handle
 *
 * @return
 * The OCI_UInt32 value, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ElementGetUInt32
(
    OCI_Element* elem
);

/**
 * @brief
 * Return the OCI_Int64 value of the given collection element
 *
 * @param elem   - Element handle
 *
 * @return
 * The OCI_Int64 value, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_Int64 OCI_API OCI_ElementGetInt64
(
    OCI_Element* elem
);

/**
 * @brief
 * Return the OCI_UInt64 value of the given collection element
 *
 * @param elem   - Element handle
 *
 * @return
 * The OCI_UInt64 value, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt64 OCI_API OCI_ElementGetUInt64
(
    OCI_Element* elem
);

/**
 * @brief
 * Return the Double value of the given collection element
 *
 * @param elem   - Element handle
 *
 * @return
 * The OCI_Double value, or 0.0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_Double OCI_API OCI_ElementGetDouble
(
    OCI_Element* elem
);

/**
 * @brief
 * Return the OCI_Float value of the given collection element
 *
 * @param elem   - Element handle
 *
 * @return
 * The OCI_Float value, or 0.0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_Float OCI_API OCI_ElementGetFloat
(
    OCI_Element* elem
);

/**
 * @brief
 * Return the String value of the given collection element
 *
 * @param elem   - Element handle
 *
 * @return
 * The string value, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Element handle. Do not free or modify it.
 * It remains valid until the next getter call on the same element or the element is freed.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ElementGetString
(
    OCI_Element* elem
);

/**
 * @brief
 * Read the RAW value of the collection element into the given buffer
 *
 * @param elem   - Element handle
 * @param value  - Buffer to store the RAW value
 * @param len    - Size of the buffer
 *
 * @return
 * The number of bytes read from the RAW value, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ElementGetRaw
(
    OCI_Element * elem,
    void        * value,
    OCI_UInt32    len
);

/**
* @brief
* Return the raw attribute value size of the given element handle
*
* @param elem   - Element handle
*
* @return
* The size in bytes of the RAW value, or 0 on failure or wrong attribute type.
*
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ElementGetRawSize
(
    OCI_Element* elem
);

/**
 * @brief
 * Return the Date value of the given collection element
 *
 * @param elem   - Element handle
 *
 * @return
 * The Date handle, or NULL on failure.
 *
 * Ownership: borrowed — the returned handle belongs to the element; do not free it. It remains valid until the element is reused or freed.
 */

OCI_SYM_PUBLIC OCI_Date* OCI_API OCI_ElementGetDate
(
    OCI_Element* elem
);

/**
 * @brief
 * Return the Timestamp value of the given collection element
 *
 * @param elem   - Element handle
 *
 * @return
 * The Timestamp handle, or NULL on failure.
 *
 * Ownership: borrowed — the returned handle belongs to the element; do not free it. It remains valid until the element is reused or freed.
 */

OCI_SYM_PUBLIC OCI_Timestamp* OCI_API OCI_ElementGetTimestamp
(
    OCI_Element* elem
);

/**
 * @brief
 * Return the Interval value of the given collection element
 *
 * @param elem   - Element handle
 *
 * @return
 * The Interval handle, or NULL on failure.
 *
 * Ownership: borrowed — the returned handle belongs to the element; do not free it. It remains valid until the element is reused or freed.
 */

OCI_SYM_PUBLIC OCI_Interval* OCI_API OCI_ElementGetInterval
(
    OCI_Element* elem
);

/**
 * @brief
 * Return the Lob value of the given collection element
 *
 * @param elem   - Element handle
 *
 * @return
 * The Lob handle, or NULL on failure.
 *
 * Ownership: borrowed — the returned handle belongs to the element; do not free it. It remains valid until the element is reused or freed.
 */

OCI_SYM_PUBLIC OCI_Lob* OCI_API OCI_ElementGetLob
(
    OCI_Element* elem
);

/**
 * @brief
 * Return the File value of the given collection element
 *
 * @param elem   - Element handle
 *
 * @return
 * The File handle, or NULL on failure.
 *
 * Ownership: borrowed — the returned handle belongs to the element; do not free it. It remains valid until the element is reused or freed.
 */

OCI_SYM_PUBLIC OCI_File* OCI_API OCI_ElementGetFile
(
    OCI_Element* elem
);

/**
 * @brief
 * Return the object value of the given collection element
 *
 * @param elem   - Element handle
 *
 * @return
 * The Object handle, or NULL on failure.
 *
 * Ownership: borrowed — the returned handle belongs to the element; do not free it. It remains valid until the element is reused or freed.
 */

OCI_SYM_PUBLIC OCI_Object* OCI_API OCI_ElementGetObject
(
    OCI_Element* elem
);

/**
 * @brief
 * Return the collection value of the given collection element
 *
 * @param elem   - Element handle
 *
 * @return
 * The Collection handle, or NULL on failure.
 *
 * Ownership: borrowed — the returned handle belongs to the element; do not free it. It remains valid until the element is reused or freed.
 */

OCI_SYM_PUBLIC OCI_Collection* OCI_API OCI_ElementGetCollection
(
    OCI_Element* elem
);

/**
 * @brief
 * Return the Ref value of the given collection element
 *
 * @param elem   - Element handle
 *
 * @return
 * The Ref handle, or NULL on failure.
 *
 * Ownership: borrowed — the returned handle belongs to the element; do not free it. It remains valid until the element is reused or freed.
 */

OCI_SYM_PUBLIC OCI_Reference* OCI_API OCI_ElementGetReference
(
    OCI_Element* elem
);

/**
* @brief
* Set a OCI_Boolean value to a collection element
*
* @param elem   - Element handle
* @param value  - Boolean value
*
* @warning
* OCI_ElementSetBoolean() is only valid for collection elements of OCI_Boolean type (PL/SQL BOOLEAN and, on Oracle 23ai+, SQL BOOLEAN).
*
* @return
* TRUE on success, otherwise FALSE.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetBoolean
(
    OCI_Element * elem,
    OCI_Boolean   value
);

/**
* @brief
* Set a number value to a collection element
*
* @param elem   - Element handle
* @param value  - Number value
*
* @return
* TRUE on success, otherwise FALSE.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetNumber
(
    OCI_Element * elem,
    OCI_Number  * value
);

/**
 * @brief
 * Set a OCI_Int16 value to a collection element
 *
 * @param elem   - Element handle
 * @param value  - Short value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetInt16
(
    OCI_Element* elem,
    OCI_Int16    value
);

/**
 * @brief
 * Set an OCI_UInt16 value to a collection element
 *
 * @param elem   - Element handle
 * @param value  - Unsigned OCI_Int16 value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetUInt16
(
    OCI_Element * elem,
    OCI_UInt16    value
);

/**
 * @brief
 * Set an OCI_Int32 value to a collection element
 *
 * @param elem   - Element handle
 * @param value  - Int value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetInt32
(
    OCI_Element* elem,
    OCI_Int32    value
);

/**
 * @brief
 * Set an OCI_UInt32 value to a collection element
 *
 * @param elem   - Element handle
 * @param value  - Unsigned OCI_Int32 value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetUInt32
(
    OCI_Element * elem,
    OCI_UInt32    value
);

/**
 * @brief
 * Set a OCI_Int64 value to a collection element
 *
 * @param elem   - Element handle
 * @param value  - Big OCI_Int32 value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetInt64
(
    OCI_Element* elem,
    OCI_Int64    value
);

/**
 * @brief
 * Set an OCI_UInt64 value to a collection element
 *
 * @param elem   - Element handle
 * @param value  - Unsigned OCI_Int64 value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetUInt64
(
    OCI_Element * elem,
    OCI_UInt64    value
);

/**
 * @brief
 * Set a OCI_Double value to a collection element
 *
 * @param elem   - Element handle
 * @param value  - Double value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetDouble
(
    OCI_Element * elem,
    OCI_Double    value
);

/**
 * @brief
 * Set a OCI_Float value to a collection element
 *
 * @param elem   - Element handle
 * @param value  - Float value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetFloat
(
    OCI_Element* elem,
    OCI_Float    value
);

/**
 * @brief
 * Set a string value to a collection element
 *
 * @param elem   - Element handle
 * @param value  - String value
 *
 * @note
 * Passing a NULL pointer for value calls OCI_ElementSetNull().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetString
(
    OCI_Element    * elem,
    const OCI_Char * value
);

/**
 * @brief
 * Set a RAW value to a collection element
 *
 * @param elem   - Element handle
 * @param value  - Raw value
 * @param len    - Size of the raw value
 *
 * @note
 * Passing a NULL pointer for value calls OCI_ElementSetNull().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetRaw
(
    OCI_Element * elem,
    const void  * value,
    OCI_UInt32    len
);

/**
 * @brief
 * Assign a Date handle to a collection element
 *
 * @param elem   - Element handle
 * @param value  - Date handle
 *
 * @note
 * Passing a NULL pointer for value calls OCI_ElementSetNull().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetDate
(
    OCI_Element* elem,
    OCI_Date   * value
);

/**
 * @brief
 * Assign a Timestamp handle to a collection element
 *
 * @param elem   - Element handle
 * @param value  - Timestamp handle
 *
 * @note
 * Passing a NULL pointer for value calls OCI_ElementSetNull().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetTimestamp
(
    OCI_Element  * elem,
    OCI_Timestamp* value
);

/**
 * @brief
 * Assign an Interval handle to a collection element
 *
 * @param elem   - Element handle
 * @param value  - Interval handle
 *
 * @note
 * Passing a NULL pointer for value calls OCI_ElementSetNull().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetInterval
(
    OCI_Element * elem,
    OCI_Interval* value
);

/**
 * @brief
 * Assign a Collection handle to a collection element
 *
 * @param elem   - Element handle
 * @param value  - Collection handle
 *
 * @note
 * Passing a NULL pointer for value calls OCI_ElementSetNull().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetCollection
(
    OCI_Element   * elem,
    OCI_Collection* value
);

/**
 * @brief
 * Assign an Object handle to a collection element
 *
 * @param elem   - Element handle
 * @param value  - Object handle
 *
 * @warning
 * Ownership: retained copy — this function assigns a copy of the object to the
 * given attribute. Any further modifications of the object passed as the
 * parameter 'value' will not be reflected in the object's attribute set with this call.
 *
 * @note
 * Passing a NULL pointer for value calls OCI_ElementSetNull().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetObject
(
    OCI_Element * elem,
    OCI_Object  * value
);

/**
 * @brief
 * Assign a Lob handle to a collection element
 *
 * @param elem   - Element handle
 * @param value  - Lob handle
 *
 * @note
 * Passing a NULL pointer for value calls OCI_ElementSetNull().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetLob
(
    OCI_Element* elem,
    OCI_Lob    * value
);

/**
 * @brief
 * Assign a File handle to a collection element
 *
 * @param elem   - Element handle
 * @param value  - File handle
 *
 * @note
 * Passing a NULL pointer for value calls OCI_ElementSetNull().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetFile
(
    OCI_Element* elem,
    OCI_File   * value
);

/**
 * @brief
 * Assign a Ref handle to a collection element
 *
 * @param elem   - Element handle
 * @param value  - Ref handle
 *
 * @note
 * Passing a NULL pointer for value calls OCI_ElementSetNull().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetReference
(
    OCI_Element   * elem,
    OCI_Reference * value
);

/**
 * @brief
 * Check if the collection element value is null
 *
 * @param elem - Element handle
 *
 * @return
 * TRUE if the value is null, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementIsNull
(
    OCI_Element* elem
);

/**
 * @brief
 * Set a collection element value to null
 *
 * @param elem - Element handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ElementSetNull
(
    OCI_Element* elem
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiFeatureReturningInto Oracle Returning feature
  * @{
  *
  * OCILIB supports the Oracle 'RETURNING INTO' feature for DML statements.
  *
  * From Oracle documentation:
  *
  * @par
  * 'Using the RETURNING clause with a DML statement allows you to essentially
  * combine two SQL statements into one, possibly saving you a server round-trip.
  * This is accomplished by adding an extra clause to the traditional UPDATE,
  * INSERT, and DELETE statements. The extra clause effectively adds a query to
  * the DML statement. In the OCI, the values are returned to the application
  * through the use of OUT bind variables.'
  *
  * OCILIB implements this feature by providing a set of functions that allow
  * registering output placeholders for the returned values.
  * Once the DML is executed with OCI_StatementExecutePrepared(), the output returned data is
  * available through a regular result set object that can be fetched.
  *
  * @note
  * Array binding interface is also supported with 'RETURNING INTO' DML statements.
  * Every iteration (or row of given arrays) generates a result set object.
  * Once a result set is fetched, the next one can be retrieved with OCI_StatementGetNextResultset().
  *
  * @note
  * OCI_Long objects are not supported for the 'RETURNING INTO' clause. This is a limitation imposed by Oracle.
  *
  * @note
  * OCI_Column objects retrieved from output OCI_Resultset have the following
  * particularities:
  *
  * - Their names are the provided bind names to the DML statement
  *   (for example, ':out1'). Any call to the OCI_GetXXXByName() functions
  *   should be aware of this.
  * - The columns' detailed SQL attributes might not all be set or accurate. For
  *   example, the scale and precision are not set; the SQL type is the one
  *   chosen by OCILIB based on the OCILIB object data type and might be
  *   slightly different from the real one.
  *
  * @par Example
  * @include returning.c
  *
 */

/**
   * @brief
   * Retrieve the next available resultset
   *
   * @param stmt - Statement handle
   *
   * @note
   * It is only valid for the following statements:
   * - Statements executing SQL UPDATE/DELETE using a RETURNING INTO clause.
   * - Statements implicitly returned from PL/SQL procedures or blocks (Oracle 12cR1+) using
   *   DBMS_SQL.RETURN_RESULT().
   *
   * @note
   * SQL statements with a 'RETURNING' clause can return multiple result sets.
   * When arrays of program variables are bound to the statement, Oracle will
   * execute the statement for every row (iteration).
   * Each iteration generates a result set that can be fetched like regular ones.
   *
   * @note
   * Starting with Oracle 12cR1, PL/SQL procedures and blocks can return multiple implicit result sets.
   * Refer to Oracle documentation for more information.
   *
   * @return
   * A result set handle on success, or NULL on failure.
   *
   * Ownership: borrowed — the returned result set belongs to the statement; do not free it. It remains valid until the statement is freed or the result set is released by the statement.
    */

OCI_SYM_PUBLIC OCI_Resultset* OCI_API OCI_StatementGetNextResultset
(
    OCI_Statement* stmt
);

/**
* @brief
* Register a Number output bind placeholder
*
* @param stmt - Statement handle
* @param name - Output bind name
*
* @return
* TRUE on success, otherwise FALSE.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterNumber
(
    OCI_Statement  * stmt,
    const OCI_Char * name
);

/**
 * @brief
 * Register a OCI_Int16 output bind placeholder
 *
 * @param stmt - Statement handle
 * @param name - Output bind name
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterInt16
(
    OCI_Statement  * stmt,
    const OCI_Char * name
);

/**
 * @brief
 * Register an OCI_UInt16 output bind placeholder
 *
 * @param stmt - Statement handle
 * @param name - Output bind name
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterUInt16
(
    OCI_Statement  * stmt,
    const OCI_Char * name
);

/**
 * @brief
 * Register an integer output bind placeholder
 *
 * @param stmt - Statement handle
 * @param name - Output bind name
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterInt32
(
    OCI_Statement  * stmt,
    const OCI_Char * name
);

/**
 * @brief
 * Register an OCI_UInt32eger output bind placeholder
 *
 * @param stmt - Statement handle
 * @param name - Output bind name
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterUInt32
(
    OCI_Statement  * stmt,
    const OCI_Char * name
);

/**
 * @brief
 * Register a big integer output bind placeholder
 *
 * @param stmt - Statement handle
 * @param name - Output bind name
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterInt64
(
    OCI_Statement  * stmt,
    const OCI_Char * name
);

/**
 * @brief
 * Register an unsigned big integer output bind placeholder
 *
 * @param stmt - Statement handle
 * @param name - Output bind name
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterUInt64
(
    OCI_Statement  * stmt,
    const OCI_Char * name
);

/**
 * @brief
 * Register a boolean output bind placeholder
 *
 * @param stmt - Statement handle
 * @param name - Output bind name
 *
 * @note
 * Works for both PL/SQL BOOLEAN out parameters and, with an Oracle 23ai or
 * later server and client, SQL BOOLEAN values produced by queries and PL/SQL
 * blocks.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterBoolean
(
    OCI_Statement  * stmt,
    const OCI_Char * name
);

/**
 * @brief
 * Register a string output bind placeholder
 *
 * @param stmt - Statement handle
 * @param name - Output bind name
 * @param len  - Max length of single string (in characters)
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterString
(
    OCI_Statement  * stmt,
    const OCI_Char * name,
    OCI_UInt32       len
);

/**
 * @brief
 * Register a raw output bind placeholder
 *
 * @param stmt - Statement handle
 * @param name - Output bind name
 * @param len  - Max length of the buffer (in bytes)
 *
 * @return
 * TRUE on success, otherwise FALSE.
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterRaw
(
    OCI_Statement  * stmt,
    const OCI_Char * name,
    OCI_UInt32       len
);

/**
 * @brief
 * Register a OCI_Double output bind placeholder
 *
 * @param stmt - Statement handle
 * @param name - Output bind name
 *
 * @return
 * TRUE on success, otherwise FALSE.
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterDouble
(
    OCI_Statement  * stmt,
    const OCI_Char * name
);

/**
 * @brief
 * Register a OCI_Float output bind placeholder
 *
 * @param stmt - Statement handle
 * @param name - Output bind name
 *
 * @return
 * TRUE on success, otherwise FALSE.
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterFloat
(
    OCI_Statement  * stmt,
    const OCI_Char * name
);

/**
 * @brief
 * Register a date output bind placeholder
 *
 * @param stmt - Statement handle
 * @param name - Output bind name
 *
 * @return
 * TRUE on success, otherwise FALSE.
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterDate
(
    OCI_Statement  * stmt,
    const OCI_Char * name
);

/**
 * @brief
 * Register a timestamp output bind placeholder
 *
 * @param stmt - Statement handle
 * @param name - Output bind name
 * @param type - Timestamp type
 *
 * @note
 * See OCI_TimestampCreate() for possible values of parameter 'type'.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterTimestamp
(
    OCI_Statement   * stmt,
    const OCI_Char  * name,
    OCI_TimestampType type
);

/**
 * @brief
 * Register an interval output bind placeholder
 *
 * @param stmt - Statement handle
 * @param name - Output bind name
 * @param type - Interval type
 *
 * @note
 * See OCI_IntervalCreate() for possible values of parameter 'type'.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterInterval
(
    OCI_Statement  * stmt,
    const OCI_Char * name,
    OCI_IntervalType type
);

/**
 * @brief
 * Register an object output bind placeholder
 *
 * @param stmt   - Statement handle
 * @param name   - Output bind name
 * @param typinf - Type info handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterObject
(
    OCI_Statement  * stmt,
    const OCI_Char * name,
    OCI_TypeInfo   * typinf
);

/**
 * @brief
 * Register a lob output bind placeholder
 *
 * @param stmt - Statement handle
 * @param name - Output bind name
 * @param type - Lob type
 *
 * @note
 * See OCI_LobCreate() for possible values of parameter 'type'.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterLob
(
    OCI_Statement  * stmt,
    const OCI_Char * name,
    OCI_LobType      type
);

/**
 * @brief
 * Register a file output bind placeholder
 *
 * @param stmt - Statement handle
 * @param name - Output bind name
 * @param type - File type
 *
 * @note
 * See OCI_FileCreate() for possible values of parameter 'type'.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterFile
(
    OCI_Statement  * stmt,
    const OCI_Char * name,
    OCI_FileType     type
);

/**
 * @brief
 * Register a Ref output bind placeholder
 *
 * @param stmt   - Statement handle
 * @param name   - Output bind name
 * @param typinf - Type info handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterReference
(
    OCI_Statement  * stmt,
    const OCI_Char * name,
    OCI_TypeInfo   * typinf
);

/**
 * @brief
 * Register a Vector output bind placeholder
 *
 * @param stmt   - Statement handle
 * @param name   - Vector bind name
 *
 * @return
 * TRUE on success, otherwise FALSE.
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterVector
(
    OCI_Statement  * stmt,
    const OCI_Char * name
);

/**
 * @brief
 * Register a JSON output bind placeholder
 *
 * @param stmt   - Statement handle
 * @param name   - JSON bind name
 *
 * @return
 * TRUE on success, otherwise FALSE.
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementRegisterJson
(
    OCI_Statement  * stmt,
    const OCI_Char * name
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiRowIds Oracle Rowids
  * @{
  *
  * OCILIB supports the Oracle ROWID type through C scalar string types (OCI_Char).
  *
  * - ROWIDs can be retrieved from result sets with OCI_ResultsetGetString().
  * - ROWIDs can be bound to statements with OCI_StatementBindString().
  *
  * The maximum size of a ROWID buffer is defined by the constant OCI_SIZE_ROWID.
  *
  * @par Example
  * @include rowid.c
  *
  * @}
 */

/**
   * @defgroup OcilibCApiStatementControl Statements control
   * @{
   *
   * These functions provide extra information about OCILIB statements and can modify their behavior.
   *
   */

/**
    * @brief
    * Return the type of a SQL statement
    *
    * @param stmt - Statement handle
    *
    * @note
    * Possible values are:
    *
    * - OCI_CST_SELECT  : SELECT statement.
    * - OCI_CST_UPDATE  : UPDATE statement.
    * - OCI_CST_DELETE  : DELETE statement.
    * - OCI_CST_INSERT  : INSERT statement.
    * - OCI_CST_CREATE  : CREATE statement.
    * - OCI_CST_DROP    : DROP statement.
    * - OCI_CST_ALTER   : ALTER statement.
    * - OCI_CST_BEGIN   : BEGIN (PL/SQL) statement.
    * - OCI_CST_DECLARE : DECLARE (PL/SQL) statement.
    * - OCI_CST_CALL    : KPU call.
    * - OCI_CST_MERGE   : MERGE statement.
    *
    * @return
    * The statement type on success, or OCI_UNKNOWN on error.
    *
     */

OCI_SYM_PUBLIC OCI_StatementType OCI_API OCI_StatementGetType
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Set the fetch mode of a SQL statement
 *
 * @param stmt - Statement handle
 * @param mode - Fetch mode value
 *
 * @warning
 * OCI_StatementSetFetchMode() MUST be called before any OCI_ExecuteXXX() call.
 *
 * @note
 * Possible values are:
 *  - OCI_SFM_DEFAULT
 *  - OCI_SFM_SCROLLABLE
 *
 * @warning
 * If Oracle Client is 9iR1:
 *  - When setting OCI_SFM_SCROLLABLE, OCI_StatementSetPrefetchSize() is internally called with value 0
 *    to disable prefetching (to avoid an Oracle bug).
 *  - When re-setting OCI_SFM_DEFAULT after having set OCI_SFM_SCROLLABLE, OCI_StatementSetPrefetchSize()
 *    is internally called with value OCI_PREFETCH_SIZE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementSetFetchMode
(
    OCI_Statement* stmt,
    OCI_FetchMode  mode
);

/**
 * @brief
 * Return the fetch mode of a SQL statement
 *
 * @param stmt - Statement handle
 *
 * @note
 * See OCI_StatementSetFetchMode() for possible values.
 * Default value is OCI_SFM_DEFAULT.
 *
 * @return
 * The fetch mode value.
 *
 */

OCI_SYM_PUBLIC OCI_FetchMode OCI_API OCI_StatementGetFetchMode
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Set the binding mode of a SQL statement
 *
 * @param stmt - Statement handle
 * @param mode - Binding mode value
 *
 * @note
 * Possible values are:
 *  - OCI_BIND_BY_POS  : Position binding.
 *  - OCI_BIND_BY_NAME : Name binding.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementSetBindMode
(
    OCI_Statement* stmt,
    OCI_BindMode   mode
);

/**
 * @brief
 * Return the binding mode of a SQL statement
 *
 * @param stmt - Statement handle
 *
 * @note
 * See OCI_StatementSetBindMode() for possible values.
 * Default value is OCI_BIND_BY_NAME.
 *
 * @note
 * If stmt is NULL, the return value is OCI_UNKNOWN.
 *
 * @return
 * The binding mode value.
 *
 */

OCI_SYM_PUBLIC OCI_BindMode OCI_API OCI_StatementGetBindMode
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Set the current bind allocation mode that will be used for subsequent binding calls
 *
 * @param stmt - Statement handle
 * @param mode - Bind allocation mode value
 *
 * @note
 * Possible values are:
 *  - OCI_BAM_EXTERNAL : Bind variables are allocated by user code.
 *  - OCI_BAM_INTERNAL : Bind variables are allocated internally.
 *
 * @warning
 * This call must be made after preparing a statement, as OCI_StatementPrepare() resets it by default to OCI_BAM_EXTERNAL.
 * When calling an OCI_BindXXXX() function, this value is used and stored in the OCI_Bind object created during the bind call.
 * Each bind can have its own allocation mode, returned by OCI_BindGetAllocationMode().
 * OCI_StatementSetBindAllocation() can be called before each binding call if needed, resulting in some binds allocated externally and others internally.
 *
 * @note
 * Refer to the section "Binding variables and arrays" of the documentation about allocation mode, as OCI_BAM_INTERNAL is not compatible with all bind calls.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementSetBindAllocation
(
    OCI_Statement        * stmt,
    OCI_BindAllocationMode mode
);

/**
 * @brief
 * Return the current bind allocation mode used for subsequent binding calls
 *
 * @param stmt - Statement handle
 *
 * @note
 * See OCI_StatementSetBindAllocation() for possible values.
 * Default value is OCI_BAM_EXTERNAL.
 *
 * @warning
 * Each OCI_Bind object has its own allocation mode that may differ from the one returned by OCI_StatementGetBindAllocation().
 * The return value of OCI_StatementGetBindAllocation() is the mode that will be used for any subsequent OCI_BindXXXX() calls.
 *
 * @note
 * If stmt is NULL, the return value is OCI_UNKNOWN.
 *
 * @return
 * The bind allocation mode value.
 *
 */

OCI_SYM_PUBLIC OCI_BindAllocationMode OCI_API OCI_StatementGetBindAllocation
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Set the number of rows fetched per internal server fetch call
 *
 * @param stmt - Statement handle
 * @param size - Number of rows to fetch
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementSetFetchSize
(
    OCI_Statement* stmt,
    OCI_UInt32     size
);

/**
 * @brief
 * Return the number of rows fetched per internal server fetch call
 *
 * @param stmt - Statement handle
 *
 * @note
 * Default value is set to constant OCI_FETCH_SIZE.
 *
 * @return
 * The number of rows fetched per internal server fetch call.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_StatementGetFetchSize
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Set the number of rows pre-fetched by OCI Client
 *
 * @param stmt - Statement handle
 * @param size - Number of rows to pre-fetch
 *
 * @note
 * To turn off pre-fetching, set both attributes (size and memory) to 0.
 *
 * @warning
 * Prefetch does not work with scrollable cursors in Oracle 9iR1.
 * In that case, argument 'size' is not used and replaced by 0.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementSetPrefetchSize
(
    OCI_Statement* stmt,
    OCI_UInt32     size
);

/**
 * @brief
 * Return the number of rows pre-fetched by OCI Client
 *
 * @param stmt - Statement handle
 *
 * @note
 * Default value is set to constant OCI_PREFETCH_SIZE.
 *
 * @return
 * The number of rows pre-fetched.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_StatementGetPrefetchSize
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Set the amount of memory pre-fetched by OCI Client
 *
 * @param stmt - Statement handle
 * @param size - Amount of memory to fetch
 *
 * @note
 * Default value is 0 and the pre-fetch size attribute is used instead.
 * When both attributes are set (pre-fetch size and memory) and the pre-fetch memory
 * value can hold more rows than specified by pre-fetch size, OCI uses pre-fetch
 * size instead.
 *
 * @note
 * OCILIB sets the pre-fetch attribute to OCI_PREFETCH_SIZE when a statement is created.
 * To set a large value for OCI_StatementSetPrefetchMemory(), you must call
 * OCI_StatementSetPrefetchSize() with 0 to make OCI consider this attribute.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementSetPrefetchMemory
(
    OCI_Statement* stmt,
    OCI_UInt32     size
);

/**
 * @brief
 * Return the amount of memory used to retrieve rows pre-fetched by OCI Client
 *
 * @param stmt - Statement handle
 *
 * @note
 * Default value is 0.
 *
 * @return
 * The amount of memory used for pre-fetching.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_StatementGetPrefetchMemory
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Set the piece size for dynamic fetch operations (XMLTYPE, LONGs)
 *
 * @param stmt - Statement handle
 * @param size - Piece size
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementSetPieceSize
(
    OCI_Statement* stmt,
    OCI_UInt32     size
);

/**
 * @brief
 * Return the piece size for dynamic fetch operations (XMLTYPE, LONGs)
 *
 * @param stmt - Statement handle
 *
 * @note
 * Default value is set to constant OCI_SIZE_PIECE_DYNAMIC_FETCH.
 *
 * @return
 * The piece size value.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_StatementGetPieceSize
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Set the long data type handling mode of a SQL statement
 *
 * @param stmt - Statement handle
 * @param mode - Long mode value
 *
 * @note
 * Possible values are:
 *
 * - OCI_LONG_EXPLICIT : LONGs are explicitly handled by the OCI_Long type.
 * - OCI_LONG_IMPLICIT : LONGs are implicitly mapped to string type within
 *   the limits of VARCHAR2 size capacity.
 *
 * @warning
 * LONG RAWs cannot be handled with OCI_LONG_IMPLICIT.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_StatementSetLongMode
(
    OCI_Statement* stmt,
    OCI_LongMode   mode
);

/**
 * @brief
 * Return the long data type handling mode of a SQL statement
 *
 * @param stmt - Statement handle
 *
 * @note
 * See OCI_StatementSetLongMode() for possible values.
 *
 * @return
 * The long mode value.
 *
 */

OCI_SYM_PUBLIC OCI_LongMode OCI_API OCI_StatementGetLongMode
(
    OCI_Statement* stmt
);

/**
 * @brief
 * Return the connection handle associated with a statement handle
 *
 * @param stmt - Statement handle
 *
 * @return
 * The connection handle, or NULL on failure.
 *
 * Ownership: borrowed — the returned handle belongs to its parent or owner object; do not free it. It remains valid only while that owner is alive.
 */

OCI_SYM_PUBLIC OCI_Connection* OCI_API OCI_StatementGetConnection
(
    OCI_Statement* stmt
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiLobs Internal Large Objects (LOBs)
  * @{
  *
  * Large Objects (LOBs) were introduced with Oracle 8i to replace LONGs.
  *
  * Oracle OCI supplies a set of APIs to manipulate this data type.
  *
  * OCILIB encapsulates this API by supplying:
  *
  * - An OCI_Lob C type.
  * - A set of easy-to-use APIs to manipulate OCI_Lob objects.
  *
  * OCILIB currently supports 3 types of LOBs:
  *
  * - BLOB  : Binary LOBs (replacement for LONG RAW data type).
  * - CLOB  : Character LOBs (replacement for LONG data type).
  * - NCLOB : National Character LOBs.
  *
  * OCI_Lob objects can be:
  *
  * - Created as standalone instances.
  * - Used for in/out binding.
  * - Retrieved from SELECT statements.
  * - Manipulated (copy, append, etc.).
  *
  * @par LOBs > 4 GB
  *
  * Oracle 10g extended LOBs by increasing the maximum size from 4 GB to 128 TB.
  *
  * OCILIB, since version 2.1.0, supports this new limit.
  * For handling sizes and offsets up to 128 TB, 64-bit integers are required.
  *
  * A scalar integer type has been introduced: OCI_UInt64 (formerly lobsize_t).
  * This type can be a 32-bit or 64-bit integer depending on:
  * - Compiler support for 64-bit integers (C99 compiler, MS compilers).
  * - Oracle client version.
  *
  * OCI_UInt64 will be a 64-bit integer:
  * - If the compiler supports it.
  * - If OCILIB is built with option OCI_IMPORT_LINKAGE and the Oracle version is >= 10.1.
  * - Or OCILIB is built with option OCI_IMPORT_RUNTIME (Oracle version is not known at
  *   compilation stage).
  *
  * @par Example
  * @include lob.c
  *
 */

/**
   * @brief
   * Create a local temporary Lob instance
   *
   * @param con  - Connection handle
   * @param type - Lob type
   *
   * Supported LOB types:
   *
   * - OCI_BLOB  : Binary LOB.
   * - OCI_CLOB  : Character LOB.
   * - OCI_NCLOB : National Character LOB.
   *
   * @return
   * The LOB handle on success, or NULL on failure.
   *
   * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Lob* OCI_API OCI_LobCreate
(
    OCI_Connection* con,
    OCI_LobType     type
);

/**
 * @brief
 * Free a local temporary lob
 *
 * @param lob - Lob handle
 *
 * @warning
 * Only LOBs created with OCI_LobCreate() should be freed by OCI_LobFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_LobFree
(
    OCI_Lob* lob
);

/**
 * @brief
 * Create an array of LOB objects
 *
 * @param con    - Connection handle
 * @param type   - LOB type
 * @param nbelem - Number of elements in the array
 *
 * @note
 * See OCI_LobCreate() for more details.
 *
 * @return
 * The LOB handle array on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Lob** OCI_API OCI_LobArrayCreate
(
    OCI_Connection* con,
    OCI_LobType     type,
    OCI_UInt32      nbelem
);

/**
* @brief
* Free an array of LOB objects
*
* @param lobs - Array of LOB objects
*
* @warning
* Only arrays of LOBs created with OCI_LobArrayCreate() should be freed
* by OCI_LobArrayFree().
*
* @return
* TRUE on success, otherwise FALSE.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_LobArrayFree
(
    OCI_Lob** lobs
);

/**
 * @brief
 * Return the type of the given Lob object
 *
 * @param lob - Lob handle
 *
 * @note
 * For possible values, see OCI_LobCreate().
 *
 * @return
 * The LOB type, or OCI_UNKNOWN if the input handle is NULL.
 *
 */

OCI_SYM_PUBLIC OCI_LobType OCI_API OCI_LobGetType
(
    OCI_Lob* lob
);

/**
 * @brief
 * Perform a seek operation on the OCI_lob content buffer
 *
 * @param lob    - Lob handle
 * @param offset - Offset from current position (bytes or characters)
 * @param mode   - Seek mode
 *
 * Parameter 'mode' can be one of the following values:
 *
 * - OCI_SEEK_SET : Set the LOB current offset to the given absolute offset.
 * - OCI_SEEK_END : Set the LOB current offset to the end of the LOB.
 * - OCI_SEEK_CUR : Move the LOB current offset by the number of bytes or
 *                  characters given by parameter 'offset'.
 *
 * @note
 * - For CLOBs and NCLOBs, offset is in characters.
 * - For BLOBs and BFILEs, offset is in bytes.
 *
 * @note
 * Position in the LOB buffer starts at 0.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_LobSeek
(
    OCI_Lob    * lob,
    OCI_UInt64   offset,
    OCI_SeekMode mode
);

/**
 * @brief
 * Return the current position in the Lob content buffer
 *
 * @param lob - Lob handle
 *
 * @return
 * The LOB position (starting with 0), or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt64 OCI_API OCI_LobGetOffset
(
    OCI_Lob* lob
);

/**
 * @brief
 * Read a portion of a lob into the given buffer
 *
 * @param lob        - Lob handle
 * @param buffer     - Pointer to a buffer
 * @param char_count - [in/out] Pointer to maximum number of characters
 * @param byte_count - [in/out] Pointer to maximum number of bytes
 *
 * @note
 * On input, 'char_count' and 'byte_count' are values to read into the buffer.
 * On output, 'char_count' and 'byte_count' are values read into the buffer.
 *
 * @note
 * For BLOBs, only the parameter 'byte_count' is used.
 * For CLOBs, both parameters can be used:
 * On input:
 *  - If 'byte_count' is set to zero, it is computed from 'char_count'.
 *  - If 'char_count' is set to zero, it is computed from 'byte_count'.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_LobRead
(
    OCI_Lob   * lob,
    void      * buffer,
    OCI_UInt32* char_count,
    OCI_UInt32* byte_count
);

/**
 * @brief
 * Write a buffer into a LOB
 *
 * @param lob        - Lob handle
 * @param buffer     - Pointer to a buffer
 * @param char_count - [in/out] Pointer to maximum number of characters
 * @param byte_count - [in/out] Pointer to maximum number of bytes
 *
 * @note
 * On input, 'char_count' and 'byte_count' are values to write from the buffer.
 * On output, 'char_count' and 'byte_count' are values written from the buffer.
 *
 * @note
 * For BLOBs, only the parameter 'byte_count' is used.
 * For CLOBs, both parameters can be used:
 * On input:
 *  - If 'byte_count' is set to zero, it is computed from 'char_count'.
 *  - If 'char_count' is set to zero, it is computed from 'byte_count'.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_LobWrite
(
    OCI_Lob    * lob,
    const void * buffer,
    OCI_UInt32 * char_count,
    OCI_UInt32 * byte_count
);

/**
 * @brief
 * Truncate the given LOB to a shorter length
 *
 * @param lob  - Lob handle
 * @param size - New length (in bytes or characters)
 *
 * @note
 * Length is expressed in:
 * - Bytes for BLOBs.
 * - Characters for CLOBs/NCLOBs.
 *
 * @note
 * If the current offset was beyond the new size, it is updated to an EOF position so that further write calls append data.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_LobTruncate
(
    OCI_Lob  * lob,
    OCI_UInt64 size
);

/**
 * @brief
 * Return the actual length of a LOB
 *
 * @param lob - Lob handle
 *
 * @note
 * The returned value is in bytes for BLOBs and characters for CLOBs/NCLOBs.
 *
 * @return
 * The LOB length, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt64 OCI_API OCI_LobGetLength
(
    OCI_Lob* lob
);

/**
 * @brief
 * Return the chunk size of a LOB
 *
 * @param lob - Lob handle
 *
 * @note
 * This chunk size corresponds to the chunk size used by the LOB data layer
 * when accessing and modifying the LOB value. According to Oracle
 * documentation, performance will be improved if the application issues
 * read or write requests using a multiple of this chunk size.
 *
 * @note
 * The returned value is in bytes for BLOBs and characters for CLOBs/NCLOBs.
 *
 * @return
 * The chunk size, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_LobGetChunkSize
(
    OCI_Lob* lob
);

/**
 * @brief
 * Erase a portion of the LOB at a given position
 *
 * @param lob    - Lob handle
 * @param offset - Absolute position in source LOB
 * @param len    - Number of bytes or characters to erase
 *
 * @note
 * Absolute position starts at 0.
 * Erasing means "overwriting" the range of values at the given offset with:
 *   - Spaces for CLOBs/NCLOBs.
 *   - Zero bytes for BLOBs.
 *
 * @return
 * The number of bytes (BLOB) or characters (CLOB/NCLOB) erased on success,
 * or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt64 OCI_API OCI_LobErase
(
    OCI_Lob  * lob,
    OCI_UInt64 offset,
    OCI_UInt64 len
);

/**
 * @brief
 * Append a buffer at the end of a LOB
 *
 * @param lob        - Lob handle
 * @param buffer     - Pointer to a buffer
 * @param char_count - [in/out] Pointer to maximum number of characters
 * @param byte_count - [in/out] Pointer to maximum number of bytes
 *
 * @note
 * On input, 'char_count' and 'byte_count' are values to write from the buffer.
 * On output, 'char_count' and 'byte_count' are values written from the buffer.
 *
 * @note
 * For BLOBs, only the parameter 'byte_count' is used.
 * For CLOBs, both parameters can be used:
 * On input:
 *  - If 'byte_count' is set to zero, it is computed from 'char_count'.
 *  - If 'char_count' is set to zero, it is computed from 'byte_count'.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_LobAppend
(
    OCI_Lob    * lob,
    const void * buffer,
    OCI_UInt32 * char_count,
    OCI_UInt32 * byte_count
);

/**
 * @brief
 * Append a source LOB at the end of a destination LOB
 *
 * @param lob        - Destination Lob handle
 * @param lob_src    - Source Lob handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_LobAppendLob
(
    OCI_Lob* lob,
    OCI_Lob* lob_src
);

/**
 * @brief
 * Check if the given LOB is a temporary LOB
 *
 * @param lob - Lob handle
 *
 * @return
 * TRUE if it is a temporary LOB, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_LobIsTemporary
(
    OCI_Lob* lob
);

/**
 * @brief
 * Copy a portion of a source LOB into a destination LOB
 *
 * @param lob        - Destination Lob handle
 * @param lob_src    - Source Lob handle
 * @param offset_dst - Absolute position in destination LOB
 * @param offset_src - Absolute position in source LOB
 * @param count      - Number of bytes or characters to copy
 *
 * @note
 * For character LOBs (CLOBs/NCLOBs), the parameters count, offset_dst and
 * offset_src are expressed in characters and not in bytes.
 *
 * @note
 * Absolute position starts at 0.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_LobCopy
(
    OCI_Lob  * lob,
    OCI_Lob  * lob_src,
    OCI_UInt64 offset_dst,
    OCI_UInt64 offset_src,
    OCI_UInt64 count
);

/**
 * @brief
 * Copy a portion of a source FILE into a destination LOB
 *
 * @param lob        - Destination Lob handle
 * @param file       - Source File handle
 * @param offset_dst - Absolute position in destination LOB
 * @param offset_src - Absolute position in source file
 * @param count      - Number of bytes to copy
 *
 * @note
 * - For character LOBs (CLOBs/NCLOBs), the parameter offset_dst is expressed in
 *   characters and not in bytes.
 * - offset_src is always in bytes.
 *
 * @note
 * Absolute position starts at 0.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_LobCopyFromFile
(
    OCI_Lob  * lob,
    OCI_File * file,
    OCI_UInt64 offset_dst,
    OCI_UInt64 offset_src,
    OCI_UInt64 count
);

/**
 * @brief
 * Open explicitly a LOB
 *
 * @param lob  - Lob handle
 * @param mode - Open mode
 *
 * Possible values for mode are:
 *
 * - OCI_LOB_READONLY  : Read-only access.
 * - OCI_LOB_READWRITE : Read/write access.
 *
 * @note
 * - A call to OCI_LobOpen() is not necessary to manipulate a LOB.
 * - If a LOB has not been opened explicitly, triggers are fired and
 *   indexes updated at every read/write/append operation.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_LobOpen
(
    OCI_Lob   * lob,
    OCI_LobMode mode
);

/**
 * @brief
 * Close explicitly a LOB
 *
 * @param lob - Lob handle
 *
 * @note
 * - A call to OCI_LobClose() is not necessary to manipulate a LOB.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_LobClose
(
    OCI_Lob* lob
);

/**
 * @brief
 * Compare two LOB handles for equality
 *
 * @param lob  - Lob handle
 * @param lob2 - Lob handle to compare
 *
 * @return
 * TRUE if the LOBs are not null and equal, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_LobIsEqual
(
    OCI_Lob* lob,
    OCI_Lob* lob2
);

/**
 * @brief
 * Assign a LOB to another one
 *
 * @param lob     - Destination Lob handle
 * @param lob_src - Source Lob handle
 *
 * @note
 * This operation assigns the LOB locator, not the LOB content.
 * After a successful call, both locators refer to the same LOB value.
 * Use OCI_LobCopy() or OCI_LobAppendLob() to copy LOB content.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_LobAssign
(
    OCI_Lob* lob,
    OCI_Lob* lob_src
);

/**
 * @brief
 * Return the maximum size that the LOB can contain
 *
 * @param lob - Lob handle
 *
 * @return
 * The maximum LOB size, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt64 OCI_API OCI_LobGetMaxSize
(
    OCI_Lob* lob
);

/**
 * @brief
 * Flush LOB content to the server
 *
 * @param lob   - Lob handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_LobFlush
(
    OCI_Lob* lob
);

/**
 * @brief
 * Enable/disable buffering mode on the given LOB handle
 *
 * @param lob    - Lob handle
 * @param value  - Enable/disable buffering mode
 *
 * @note
 * Oracle "LOB Buffering Subsystem" allows client applications
 * to speed up read/write of small buffers on LOB objects.
 * Check Oracle documentation for more details on "LOB Buffering Subsystem".
 * This reduces the number of network round trips and LOB versions, thereby
 * improving LOB performance significantly.
 *
 * @warning
 * According to Oracle documentation, the following operations are not permitted
 * on LOBs when buffering is on: OCI_LobCopy(), OCI_LobAppend(), OCI_LobErase(),
 * OCI_LobGetLength(), OCI_LobTruncate().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_LobEnableBuffering
(
    OCI_Lob   * lob,
    OCI_Boolean value
);

/**
* @brief
* Retrieve the connection handle from the LOB handle
*
* @param lob - Lob handle
*
* @return
* The connection handle, or NULL on failure.
*
* Ownership: borrowed — the returned handle belongs to its parent or owner object; do not free it. It remains valid only while that owner is alive.
 */

OCI_SYM_PUBLIC OCI_Connection* OCI_API OCI_LobGetConnection
(
    OCI_Lob* lob
);

/**
* @brief
* Indicate if the given LOB belongs to a local or remote database table
*
* @param lob - Lob handle
*
* @warning
* Requires Oracle 12cR2 (both client and server side), otherwise it returns FALSE.
*
* @return
* TRUE if the LOB is remote, otherwise FALSE.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_LobIsRemote
(
    OCI_Lob* lob
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiFiles External Large Objects (FILEs)
  * @{
  *
  * External Large Objects (FILEs) were introduced with Oracle 8i.
  *
  * Oracle OCI supplies a set of APIs to manipulate this data type.
  *
  * OCILIB encapsulates this API by supplying:
  *
  * - An OCI_File C type.
  * - A set of easy-to-use APIs to manipulate OCI_File objects.
  *
  * OCILIB currently supports 2 types of files:
  *
  * - BFILE : Binary files.
  * - CFILE : Character files.
  *
  * @warning
  * FILEs are read-only.
  *
  * OCI_File objects can be:
  *
  * - Created as standalone instances.
  * - Used for in/out binding.
  * - Retrieved from SELECT statements.
  * - Used for reading server file content.
  *
  * @par Files > 4 GB
  *
  * - The new maximum file size limit (128 TB) applies to OCI_File objects.
  * - See Internal Large Objects (LOBs) section for files > 4 GB information.
  *
  * @par Example
  * @include file.c
  *
 */

/**
   * @brief
   * Create a file object instance
   *
   * @param con  - Connection handle
   * @param type - File type
   *
   * Supported file types:
   *
   * - OCI_BFILE : Binary file.
   * - OCI_CFILE : Character file.
   *
   * @return
   * The File handle on success, or NULL on failure.
   *
   * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_File* OCI_API OCI_FileCreate
(
    OCI_Connection* con,
    OCI_FileType    type
);

/**
 * @brief
 * Free a local File object
 *
 * @param file - File handle
 *
 * @warning
 * Only files created with OCI_FileCreate() should be freed by OCI_FileFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_FileFree
(
    OCI_File* file
);

/**
 * @brief
 * Create an array of File objects
 *
 * @param con    - Connection handle
 * @param type   - File type
 * @param nbelem - Number of elements in the array
 *
 * @note
 * See OCI_FileCreate() for more details.
 *
 * @return
 * The File handle array on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_File** OCI_API OCI_FileArrayCreate
(
    OCI_Connection* con,
    OCI_FileType    type,
    OCI_UInt32      nbelem
);

/**
* @brief
* Free an array of file objects
*
* @param files - Array of file objects
*
* @warning
* Only arrays of files created with OCI_FileArrayCreate() should be freed by OCI_FileArrayFree().
*
* @return
* TRUE on success, otherwise FALSE.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_FileArrayFree
(
    OCI_File** files
);

/**
 * @brief
 * Return the type of the given File object
 *
 * @param file - File handle
 *
 * @note
 * For possible values, see OCI_FileCreate().
 *
 * @return
 * The File type, or OCI_UNKNOWN if the input handle is NULL.
 *
 */

OCI_SYM_PUBLIC OCI_FileType OCI_API OCI_FileGetType
(
    OCI_File* file
);

/**
 * @brief
 * Perform a seek operation on the OCI_File content buffer
 *
 * @param file    - File handle
 * @param offset  - Offset from current position
 * @param mode    - Seek mode
 *
 * Mode parameter can be one of the following values:
 *
 * - OCI_SEEK_SET : Set the file current offset to the given absolute offset.
 * - OCI_SEEK_END : Set the file current offset to the end of the file.
 * - OCI_SEEK_CUR : Move the file current offset by the number of bytes given by
 *                  parameter 'offset'.
 *
 * @note
 * Position in the file buffer starts at 0.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_FileSeek
(
    OCI_File   * file,
    OCI_UInt64   offset,
    OCI_SeekMode mode
);

/**
 * @brief
 * Return the current position in the file
 *
 * @param file - File handle
 *
 * @return
 * The file position (starting with 0), or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt64 OCI_API OCI_FileGetOffset
(
    OCI_File* file
);

/**
 * @brief
 * Read a portion of a file into the given buffer
 *
 * @param file   - File handle
 * @param buffer - Pointer to a buffer
 * @param len    - Length of the buffer in bytes
 *
 * @return
 * The number of bytes read on success, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_FileRead
(
    OCI_File * file,
    void     * buffer,
    OCI_UInt32 len
);

/**
 * @brief
 * Return the size in bytes of a file
 *
 * @param file - File handle
 *
 * @return
 * The file size in bytes, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt64 OCI_API OCI_FileGetSize
(
    OCI_File* file
);

/**
 * @brief
 * Check if the given file exists on the server
 *
 * @param file - File handle
 *
 * @note
 * For local FILE objects, OCI_FileSetName() must be called first to set the filename to check.
 *
 * @return
 * TRUE if the file exists, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_FileExists
(
    OCI_File* file
);

/**
 * @brief
 * Set the directory and file name of FILE handle
 *
 * @param file  - File handle
 * @param dir   - File directory
 * @param name  - File name
 *
 * @note
 * - For local FILEs only.
 * - Files fetched from result sets cannot be assigned a new directory and name.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_FileSetName
(
    OCI_File      * file,
    const OCI_Char* dir,
    const OCI_Char* name
);

/**
 * @brief
 * Return the directory of the given file
 *
 * @param file  - File handle
 *
 * @return
 * The directory name, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_File handle. Do not free or modify it.
 * It remains valid until OCI_FileFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_FileGetDirectory
(
    OCI_File* file
);

/**
 * @brief
 * Return the name of the given file
 *
 * @param file  - File handle
 *
 * @return
 * The file name, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_File handle. Do not free or modify it.
 * It remains valid until OCI_FileFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_FileGetName
(
    OCI_File* file
);

/**
 * @brief
 * Open a file for reading
 *
 * @param file  - File handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_FileOpen
(
    OCI_File* file
);

/**
 * @brief
 * Check if the specified file is opened within the file handle
 *
 * @param file  - File handle
 *
 * @return
 * TRUE if the file was opened with this handle, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_FileIsOpen
(
    OCI_File* file
);

/**
 * @brief
 * Close a file
 *
 * @param file  - File handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_FileClose
(
    OCI_File* file
);

/**
 * @brief
 * Compare two File handles for equality
 *
 * @param file  - File handle
 * @param file2 - File handle to compare
 *
 * @return
 * TRUE if the files are not null and equal, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_FileIsEqual
(
    OCI_File* file,
    OCI_File* file2
);

/**
 * @brief
 * Assign a file to another one
 *
 * @param file     - Destination File handle
 * @param file_src - Source File handle
 *
 * @note
 * This operation assigns the file locator, not the file content.
 * After a successful call, both locators refer to the same directory object
 * and file name.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_FileAssign
(
    OCI_File* file,
    OCI_File* file_src
);

/**
* @brief
* Retrieve the connection handle from the File handle
*
* @param file - File handle
*
* @return
* The connection handle, or NULL on failure.
*
* Ownership: borrowed — the returned handle belongs to its parent or owner object; do not free it. It remains valid only while that owner is alive.
 */

OCI_SYM_PUBLIC OCI_Connection* OCI_API OCI_FileGetConnection
(
    OCI_File* file
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiLongs Long objects
  * @{
  *
  * Long Objects encapsulate Oracle LONG data types and were used to store large
  * buffers in Oracle databases.
  *
  * They are still supported but are deprecated. Oracle now provides a
  * newer and better way to deal with data that needs large storage: LOBs.
  *
  * OCILIB supports this data type because it was and still is widely used.
  *
  * OCILIB provides a set of APIs for manipulating LONGs that is very close to
  * the one provided for LOBs.
  *
  * OCILIB currently supports 2 types of Long Objects:
  *
  * - OCI_BLONG : LONG RAW columns.
  * - OCI_CLONG : LONG columns.
  *
  * OCI_Long objects can be:
  *
  * - Created as standalone instances.
  * - Used for in/out binding.
  * - Retrieved from SELECT statements.
  *
  * @par Example
  * @include long.c
  *
 */

/**
   * @brief
   * Create a local temporary Long instance
   *
   * @param stmt - Statement handle
   * @param type - Long type
   *
   * Supported Long types:
   *
   * - OCI_BLONG : Binary Long.
   * - OCI_CLONG : Character Long.
   *
   * @return
   * The Long handle on success, or NULL on failure.
   *
   * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Long* OCI_API OCI_LongCreate
(
    OCI_Statement* stmt,
    OCI_LongType   type
);

/**
 * @brief
 * Free a local temporary long
 *
 * @param lg - Long handle
 *
 * @warning
 * Only Longs created with OCI_LongCreate() should be freed by OCI_LongFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_LongFree
(
    OCI_Long* lg
);

/**
 * @brief
 * Return the type of the given Long object
 *
 * @param lg - Long handle
 *
 * @note
 * For possible values, see OCI_LongCreate().
 *
 * @return
 * The Long type, or OCI_UNKNOWN if the input handle is NULL.
 *
 */

OCI_SYM_PUBLIC OCI_LongType OCI_API OCI_LongGetType
(
    OCI_Long* lg
);

/**
 * @brief
 * Read a portion of a long into the given buffer [Obsolete]
 *
 * @param lg     - Long handle
 * @param buffer - Pointer to a buffer
 * @param len    - Length of the buffer in bytes / characters
 *
 * @note
 * - From version 2.0.0, this function is obsolete because OCILIB now fetches
 *   all data during the OCIFetchNext() call.
 * - This call now reads the internal OCI_Long object allocated buffer.
 * - The internal buffer can be directly accessed with OCI_LongGetBuffer().
 *
 * @note
 * - For OCI_CLONG, parameter 'len' and returned value are expressed in characters.
 * - For OCI_BLONG, parameter 'len' and returned value are expressed in bytes.
 *
 * @return
 * - Number of bytes/characters read on success.
 * - 0 if there is nothing more to read.
 * - 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_LongRead
(
    OCI_Long * lg,
    void     * buffer,
    OCI_UInt32 len
);

/**
 * @brief
 * Write a buffer into a Long
 *
 * @param lg     - Long handle
 * @param buffer - Pointer to a buffer
 * @param len    - Length of the buffer in bytes (OCI_BLONG) or
 *                  characters (OCI_CLONG)
 *
 * @return
 * The number of bytes (OCI_BLONG) or characters (OCI_CLONG) written on success, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_LongWrite
(
    OCI_Long   * lg,
    const void * buffer,
    OCI_UInt32   len
);

/**
 * @brief
 * Return the buffer size of a Long object in bytes (OCI_BLONG) or characters (OCI_CLONG)
 *
 * @param lg - Long handle
 *
 * @return
 * The buffer size, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_LongGetSize
(
    OCI_Long* lg
);

/**
 * @brief
 * Return the internal buffer of an OCI_Long object read from a fetch sequence
 *
 * @param lg - Long handle
 *
 * @return
 * The internal buffer pointer, or NULL on failure.
 *
 * Ownership: borrowed — the returned pointer belongs to the object internal storage; do not free or modify it. It remains valid until the object is modified or freed.
 */

OCI_SYM_PUBLIC void* OCI_API OCI_LongGetBuffer
(
    OCI_Long* lg
);

/**
 * @}
 */

/**
 * @defgroup OcilibCApiOracleNumber Oracle NUMBER manipulation (optional)
 * @{
 *
 * OCILIB encapsulates all Oracle SQL numeric types using C native data types.
 * It also provides an optional OCI_Number handle for manipulating and accessing the Oracle NUMBER type.
 * OCI_Number provides management for some special values that cannot be addressed in C, such as positive
 * and negative infinity.
 *
 * @par Example
 * @include number.c
 *
 */

/**
 * @brief
 * Create a local number object
 *
 * @param env - Environment handle
 *
 * @return
 * The Number handle on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Number* OCI_API OCI_NumberCreate
(
    OCI_Environment* env
);

/**
* @brief
* Free a number object
*
* @param number - Number handle
*
* @warning
* Only Numbers created with OCI_NumberCreate() should be freed by OCI_NumberFree().
*
* @return
* TRUE on success, otherwise FALSE.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_NumberFree
(
    OCI_Number* number
);

/**
* @brief
* Create an array of Number objects
*
* @param env    - Environment handle
* @param nbelem - Number of elements in the array
*
* @note
* See OCI_NumberCreate() for more details.
*
* @return
* The Number handle array on success, or NULL on failure.
*
* Ownership: owned — release the returned handle with the matching OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Number** OCI_API OCI_NumberArrayCreate
(
    OCI_Environment* env,
    OCI_UInt32       nbelem
);

/**
* @brief
* Free an array of number objects
*
* @param numbers - Array of number objects
*
* @warning
* Only arrays of numbers created with OCI_NumberArrayCreate() should be freed by OCI_NumberArrayFree().
*
* @return
* TRUE on success, otherwise FALSE.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_NumberArrayFree
(
    OCI_Number** numbers
);

/**
* @brief
* Copy the value of a number handle to another one
*
* @param number     - Destination number handle
* @param number_src - Source number handle
*
* @return
* TRUE on success, otherwise FALSE.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_NumberCopy
(
    OCI_Number* number,
    OCI_Number* number_src
);

/**
 * @brief
 * Clone a number handle
 *
 * @param number - Number handle to clone
 *
 * @return
 * A new number handle holding an independent copy of the source value on
 * success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with OCI_NumberFree().
 *
 */

OCI_SYM_PUBLIC OCI_Number* OCI_API OCI_NumberClone
(
    OCI_Number *number
);

/**
* @brief
* Convert a number value from the given number handle to a string
*
* @param number - Source Number handle
* @param fmt    - Number format
* @param buffer - Destination buffer (NULL to query the output length)
* @param length - In: buffer capacity in characters, terminating NUL included
*                 Out: number of characters written, or output length on query/failure, NUL excluded
*
* @note
* Uses the unified text output convention: call it with a NULL buffer to get a length sufficient
 * to hold the output. The queried length is exact when it can be computed directly; otherwise it is
 * the smallest safe upper bound that can be determined without rendering the value.
* If the buffer is too small, \p length receives the required length, the buffer is set to an
* empty string and the call fails with OCI_ERR_BUFFER_TOO_SMALL.
*
* @note
* Output string can be one of the following special strings:
*   - '~'  for positive infinity.
*   - '-~' for negative infinity.
*
* @return
* TRUE on success, otherwise FALSE.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_NumberToText
(
    OCI_Number     *number,
    const OCI_Char *fmt,
    OCI_Char       *buffer,
    OCI_Size       *length
);

/**
* @brief
* Convert a string to a number and store it in the given number handle
*
* @param number - Destination number handle
* @param str    - Source number string
* @param fmt    - Number format
*
* @note
* Input string can be one of the following special strings:
*   - '~'  for positive infinity.
*   - '-~' for negative infinity.
*
* @return
* TRUE on success, otherwise FALSE.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_NumberFromText
(
    OCI_Number    * number,
    const OCI_Char* str,
    const OCI_Char* fmt
);

/**
* @brief
* Return the number value content
*
* @param number  - Number handle
*
* @note
* Returned content is a buffer of 22 bytes corresponding to Oracle C native
* representation of NUMBER values.
* See Oracle documentation for its layout.
*
* @return
* The raw content buffer, or NULL on failure.
*
* Ownership: borrowed — the returned pointer belongs to the object internal storage; do not free or modify it. It remains valid until the object is modified or freed.
 */

OCI_SYM_PUBLIC unsigned char* OCI_API OCI_NumberGetContent
(
    OCI_Number* number
);

/**
* @brief
* Assign the number value content
*
* @param number  - Number handle
* @param content - Raw number content
*
* @note
* See OCI_NumberGetContent() for more information.
*
* @return
* TRUE on success, otherwise FALSE.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_NumberSetContent
(
    OCI_Number         * number,
    const unsigned char* content
);

/**
* @brief
* Assign the number value with the value of a native C numeric type
*
* @param number - Number handle
* @param type   - Native C type to assign
* @param value  - Pointer to value to set
*
* @note
* Argument 'type' can be:
*
* - OCI_NUM_INT16     : value is a pointer to a signed OCI_Int16.
* - OCI_NUM_UINT16    : value is a pointer to an OCI_UInt16.
* - OCI_NUM_INT32       : value is a pointer to a signed OCI_Int32.
* - OCI_NUM_UINT32      : value is a pointer to an OCI_UInt32.
* - OCI_NUM_INT64    : value is a pointer to a signed OCI_Int64.
* - OCI_NUM_UINT64   : value is a pointer to an OCI_UInt64.
* - OCI_NUM_FLOAT     : value is a pointer to a OCI_Float.
* - OCI_NUM_DOUBLE    : value is a pointer to a OCI_Double.
* - OCI_NUM_NUMBER    : value is a pointer to the return value of OCI_NumberGetContent().
*
* @return
* TRUE on success, otherwise FALSE.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_NumberSetValue
(
    OCI_Number    * number,
    OCI_NumericType type,
    const void    * value
);

/**
* @brief
* Assign the number value to a native C numeric type
*
* @param number - Number handle
* @param type   - Native C type to assign
* @param value  - Pointer to a native C variable
*
* @note
* See OCI_NumberSetValue() for more information.
*
* @return
* TRUE on success, otherwise FALSE.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_NumberGetValue
(
    OCI_Number    * number,
    OCI_NumericType type,
    void          * value
);

/**
* @brief
* Add the value of a native C numeric type to the given number
*
* @param number - Number handle
* @param type   - Native C type of the variable
* @param value  - Pointer to a native C variable to add
*
* @note
* See OCI_NumberSetValue() for more information.
*
* @return
* TRUE on success, otherwise FALSE.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_NumberAdd
(
    OCI_Number    * number,
    OCI_NumericType type,
    const void    * value
);

/**
* @brief
* Subtract the value of a native C numeric type from the given number
*
* @param number - Number handle
* @param type   - Native C type of the variable
* @param value  - Pointer to a native C variable to subtract
*
* @note
* See OCI_NumberSetValue() for more information.
*
* @return
* TRUE on success, otherwise FALSE.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_NumberSub
(
    OCI_Number    * number,
    OCI_NumericType type,
    const void    * value
);

/**
* @brief
* Multiply the given number by the value of a native C numeric type
*
* @param number - Number handle
* @param type   - Native C type of the variable
* @param value  - Pointer to a native C variable to multiply by
*
* @note
* See OCI_NumberSetValue() for more information.
*
* @return
* TRUE on success, otherwise FALSE.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_NumberMultiply
(
    OCI_Number    * number,
    OCI_NumericType type,
    const void    * value
);

/**
* @brief
* Divide the given number by the value of a native C numeric type
*
* @param number - Number handle
* @param type   - Native C type of the variable
* @param value  - Pointer to a native C variable to divide by
*
* @note
* See OCI_NumberSetValue() for more information.
*
* @return
* TRUE on success, otherwise FALSE.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_NumberDivide
(
    OCI_Number    * number,
    OCI_NumericType type,
    const void    * value
);

/**
 * @brief
 * Compares two number handles
 *
 * @param number1 - First Number handle
 * @param number2 - Second Number handle
 *
 * @return
 * - -1 if number1 is smaller than number2.
 * -  0 if they are equal.
 * -  1 if number1 is greater than number2.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_NumberCompare
(
    OCI_Number* number1,
    OCI_Number* number2
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiDatetimes Date/time manipulation
  * @{
  *
  * OCILIB encapsulates the Oracle SQL Date data type within the OCI_Date structure.
  *
  * The OCI_Date routines are wrappers around the Oracle OCIDate APIs.
  *
  * @par Example
  * @include date.c
  *
 */

/**
   * @brief
   * Create a local date object
   *
   * @param env - Environment handle
   *
   * @return
   * The Date handle on success, or NULL on failure.
   *
   * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Date* OCI_API OCI_DateCreate
(
    OCI_Environment* env
);

/**
 * @brief
 * Free a date object
 *
 * @param date - Date handle
 *
 * @warning
 * Only dates created with OCI_DateCreate() should be freed by OCI_DateFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DateFree
(
    OCI_Date* date
);

/**
 * @brief
 * Create an array of Date objects
 *
 * @param env    - Environment handle
 * @param nbelem - Number of elements in the array
 *
 * @note
 * See OCI_DateCreate() for more details.
 *
 * @return
 * The Date handle array on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Date** OCI_API OCI_DateArrayCreate
(
    OCI_Environment* env,
    OCI_UInt32       nbelem
);

/**
 * @brief
 * Free an array of date objects
 *
 * @param dates - Array of date objects
 *
 * @warning
 * Only arrays of dates created with OCI_DateArrayCreate() should be freed by OCI_DateArrayFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DateArrayFree
(
    OCI_Date** dates
);

/**
 * @brief
 * Add or subtract days to a date handle
 *
 * @param date - Date handle
 * @param nb   - Number of days to add/remove
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DateAddDays
(
    OCI_Date* date,
    OCI_Int32 nb
);

/**
 * @brief
 * Add or subtract months to a date handle
 *
 * @param date - Date handle
 * @param nb   - Number of months to add/remove
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DateAddMonths
(
    OCI_Date* date,
    OCI_Int32 nb
);

/**
 * @brief
 * Copy the value of a date handle to another one
 *
 * @param date     - Destination Date handle
 * @param date_src - Source Date handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DateCopy
(
    OCI_Date* date,
    OCI_Date* date_src
);

/**
 * @brief
 * Clone a date handle
 *
 * @param date - Date handle to clone
 *
 * @return
 * A new date handle holding an independent copy of the source value on
 * success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with OCI_DateFree().
 *
 */

OCI_SYM_PUBLIC OCI_Date* OCI_API OCI_DateClone
(
    OCI_Date *date
);

/**
 * @brief
 * Check if the given date is valid
 *
 * @param date - Date handle
 *
 * @return
 * - Zero if the date is valid.
 * - Any other value means the date is invalid.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_DateCheck
(
    OCI_Date* date
);

/**
 * @brief
 * Compares two date handles
 *
 * @param date  - Date1 handle
 * @param date2 - Date2 handle
 *
 * @return
 * - -1 if date1 is smaller than date2,
 * -  0 if they are equal
 * -  1 if date1 is greater than date2.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_DateCompare
(
    OCI_Date* date,
    OCI_Date* date2
);

/**
 * @brief
 * Return the number of days between two dates
 *
 * @param date  - Date1 handle
 * @param date2 - Date2 handle
 *
 * The number of days is the difference of (date2 - date).
 *
 * @return
 * The number of days on success, or OCI_ERROR on failure.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_DateDaysBetween
(
    OCI_Date* date,
    OCI_Date* date2
);

/**
 * @brief
 * Convert a string to a date and store it in the given date handle
 *
 * @param date - Destination Date handle
 * @param str  - Source date string
 * @param fmt  - Date format
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DateFromText
(
    OCI_Date      * date,
    const OCI_Char* str,
    const OCI_Char* fmt
);

/**
 * @brief
 * Convert a Date value from the given date handle to a string
 *
 * @param date   - Source Date handle
 * @param fmt    - Date format
 * @param buffer - Destination buffer (NULL to query the output length)
 * @param length - In: buffer capacity in characters, terminating NUL included
 *                 Out: number of characters written, or output length on query/failure, NUL excluded
 *
 * @note
 * Uses the unified text output convention: call it with a NULL buffer to get a length sufficient
 * to hold the output. The queried length is exact when it can be computed directly; otherwise it is
 * the smallest safe upper bound that can be determined without rendering the value.
 * If the buffer is too small, \p length receives the required length, the buffer is set to an
 * empty string and the call fails with OCI_ERR_BUFFER_TOO_SMALL.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DateToText
(
    OCI_Date       *date,
    const OCI_Char *fmt,
    OCI_Char       *buffer,
    OCI_Size       *length
);

/**
 * @brief
 * Extract the date part from a date handle
 *
 * @param date  - Date handle
 * @param year  - Place holder for year value
 * @param month - Place holder for month value
 * @param day   - Place holder for day value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DateGetDate
(
    OCI_Date  * date,
    OCI_Int32 * year,
    OCI_Int32 * month,
    OCI_Int32 * day
);

/**
 * @brief
 * Extract the time part from a date handle
 *
 * @param date  - Date handle
 * @param hour  - Place holder for hour value
 * @param min   - Place holder for minute value
 * @param sec   - Place holder for second value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DateGetTime
(
    OCI_Date  * date,
    OCI_Int32 * hour,
    OCI_Int32 * min,
    OCI_Int32 * sec
);

/**
 * @brief
 * Extract the date and time parts from a date handle
 *
 * @param date  - Date handle
 * @param year  - Place holder for year value
 * @param month - Place holder for month value
 * @param day   - Place holder for day value
 * @param hour  - Place holder for hour value
 * @param min   - Place holder for minute value
 * @param sec   - Place holder for second value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DateGetDateTime
(
    OCI_Date  * date,
    OCI_Int32 * year,
    OCI_Int32 * month,
    OCI_Int32 * day,
    OCI_Int32 * hour,
    OCI_Int32 * min,
    OCI_Int32 * sec
);

/**
 * @brief
 * Set the date portion of the given date handle
 *
 * @param date  - Date handle
 * @param year  - Year value
 * @param month - Month value
 * @param day   - Day value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DateSetDate
(
    OCI_Date* date,
    OCI_Int32 year,
    OCI_Int32 month,
    OCI_Int32 day
);

/**
 * @brief
 * Set the time portion of the given date handle
 *
 * @param date  - Date handle
 * @param hour  - Hour value
 * @param min   - Minute value
 * @param sec   - Second value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DateSetTime
(
    OCI_Date* date,
    OCI_Int32 hour,
    OCI_Int32 min,
    OCI_Int32 sec
);

/**
 * @brief
 * Set the date and time portions of the given date handle
 *
 * @param date  - Date handle
 * @param year  - Year value
 * @param month - Month value
 * @param day   - Day value
 * @param hour  - Hour value
 * @param min   - Minute value
 * @param sec   - Second value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DateSetDateTime
(
    OCI_Date* date,
    OCI_Int32 year,
    OCI_Int32 month,
    OCI_Int32 day,
    OCI_Int32 hour,
    OCI_Int32 min,
    OCI_Int32 sec
);

/**
 * @brief
 * Set the given date to the last day of its month
 *
 * @param date  - Date handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DateLastDay
(
    OCI_Date* date
);

/**
 * @brief
 * Get the date of the next specified day of the week, after a given date
 *
 * @param date  - Date handle
 * @param day   - Day of the week
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DateNextDay
(
    OCI_Date      * date,
    const OCI_Char* day
);

/**
 * @brief
 * Return the current system date/time into the date handle
 *
 * @param date  - Date handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DateSysDate
(
    OCI_Date* date
);

/**
 * @brief
 * Convert a date from one zone to another zone
 *
 * @param date  - Date handle
 * @param zone1 - Source zone
 * @param zone2 - Destination zone
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DateZoneToZone
(
    OCI_Date      * date,
    const OCI_Char* zone1,
    const OCI_Char* zone2
);

/**
 * @brief
 * Convert an OCI_Date handle value to ISO C time data types
 *
 * @param date  - Date handle
 * @param ptm   - Pointer to a structure tm to receive date/time values
 * @param pt    - Pointer to a time_t to hold the date/time in the time_t format
 *
 * @note
 * Both parameters 'ptm' and 'pt' are optional but one of them has to be provided.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DateToCTime
(
    OCI_Date * date,
    struct tm* ptm,
    time_t   * pt
);

/**
 * @brief
 * Convert ISO C time data type values to an OCI_Date handle
 *
 * @param date  - Date handle
 * @param ptm   - Pointer to a structure tm that holds the date/time value
 * @param t     - Value (time_t) that holds the date/time in the time_t format
 *
 * @note
 * Both parameters 'ptm' and 't' are optional but one of them has to be provided.
 * If 'ptm' is not null, its value is assigned to the OCI_Date handle,
 * otherwise the value of 't' is used.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DateFromCTime
(
    OCI_Date       * date,
    const struct tm* ptm,
    time_t           t
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiTimestamps Timestamps and intervals manipulation
  * @{
  *
  * OCILIB encapsulates Oracle:
  *
  * - SQL timestamp data type within the OCI_Timestamp structure.
  * - SQL interval data type within the OCI_Interval structure.
  *
  * The OCI_Timestamp and OCI_Interval routines are wrappers around
  * the Oracle OCIDatetime and OCIInterval APIs.
  *
  * @par Examples
  * @include timestamp.c
  *
 */

/**
   * @brief
   * Create a local Timestamp instance
   *
   * @param env  - Environment handle
   * @param type - Timestamp type
   *
   * @note
   * Timestamp type can be:
   *
   * - OCI_TIMESTAMP     : Timestamp.
   * - OCI_TIMESTAMP_TZ  : Timestamp with time zone.
   * - OCI_TIMESTAMP_LTZ : Timestamp with local time zone.
   *
   * @return
   * The Timestamp handle on success, or NULL on failure.
   *
   * Ownership: owned — release the returned handle with the matching
   * OCI_*Free() function when no longer needed.
   */

OCI_SYM_PUBLIC OCI_Timestamp* OCI_API OCI_TimestampCreate
(
    OCI_Environment * env,
    OCI_TimestampType type
);

/**
 * @brief
 * Free an OCI_Timestamp handle
 *
 * @param tmsp - Timestamp handle
 *
 * @warning
 * Only Timestamps created with OCI_TimestampCreate() should be freed by OCI_TimestampFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TimestampFree
(
    OCI_Timestamp* tmsp
);

/**
 * @brief
 * Create an array of Timestamp objects
 *
 * @param env    - Environment handle
 * @param type   - Timestamp type
 * @param nbelem - Number of elements in the array
 *
 * @note
 * See OCI_TimestampCreate() for more details.
 *
 * @return
 * The Timestamp handle array on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Timestamp** OCI_API OCI_TimestampArrayCreate
(
    OCI_Environment * env,
    OCI_TimestampType type,
    OCI_UInt32        nbelem
);

/**
 * @brief
 * Free an array of timestamp objects
 *
 * @param tmsps - Array of timestamp objects
 *
 * @warning
 * Only arrays of timestamps created with OCI_TimestampArrayCreate()
 * should be freed by OCI_TimestampArrayFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TimestampArrayFree
(
    OCI_Timestamp** tmsps
);

/**
 * @brief
 * Return the type of the given Timestamp object
 *
 * @param tmsp - Timestamp handle
 *
 * @note
 * For possible values, see OCI_TimestampCreate().
 *
 * @return
 * The Timestamp type, or OCI_UNKNOWN if the input handle is NULL.
 *
 */

OCI_SYM_PUBLIC OCI_TimestampType OCI_API OCI_TimestampGetType
(
    OCI_Timestamp* tmsp
);

/**
 * @brief
 * Copy the value of a timestamp handle to another one
 *
 * @param tmsp     - Destination Timestamp handle
 * @param tmsp_src - Source Timestamp handle
 *
 * @note
 * Both timestamp handles must be of the same type.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TimestampCopy
(
    OCI_Timestamp* tmsp,
    OCI_Timestamp* tmsp_src
);

/**
 * @brief
 * Clone a timestamp handle
 *
 * @param tmsp - Timestamp handle to clone
 *
 * @return
 * A new timestamp handle holding an independent copy of the source value on
 * success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with OCI_TimestampFree().

 * @note
 * The clone has the same type (OCI_TIMESTAMP, OCI_TIMESTAMP_TZ or
 * OCI_TIMESTAMP_LTZ) as the source handle.
 *
 */

OCI_SYM_PUBLIC OCI_Timestamp* OCI_API OCI_TimestampClone
(
    OCI_Timestamp *tmsp
);

/**
 * @brief
 * Check if the given timestamp is valid
 *
 * @param tmsp - Timestamp handle
 *
 * @return
 * - Zero if the timestamp value is valid.
 * - Any other value means the timestamp value is invalid.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_TimestampCheck
(
    OCI_Timestamp* tmsp
);

/**
 * @brief
 * Compares two timestamp handles
 *
 * @param tmsp  - Timestamp1 handle
 * @param tmsp2 - Timestamp2 handle
 *
 * @return
 * - -1 if Timestamp1 is smaller than Timestamp2,
 * -  0 if they are equal
 * -  1 if Timestamp1 is greater than Timestamp2.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_TimestampCompare
(
    OCI_Timestamp* tmsp,
    OCI_Timestamp* tmsp2
);

/**
 * @brief
 * Set a timestamp handle value
 *
 * @param tmsp      - Timestamp handle
 * @param year      - Year value
 * @param month     - Month value
 * @param day       - Day value
 * @param hour      - Hour value
 * @param min       - Minutes value
 * @param sec       - Seconds value
 * @param fsec      - Fractional part of seconds value
 * @param time_zone - Name of a time zone to use (optional)
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TimestampConstruct
(
    OCI_Timestamp  * tmsp,
    OCI_Int32        year,
    OCI_Int32        month,
    OCI_Int32        day,
    OCI_Int32        hour,
    OCI_Int32        min,
    OCI_Int32        sec,
    OCI_Int32        fsec,
    const OCI_Char * time_zone
);

/**
 * @brief
 * Convert one timestamp value from one type to another.
 *
 * @param tmsp     - Timestamp handle to convert
 * @param tmsp_src - Timestamp handle to use for the type conversion
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TimestampConvert
(
    OCI_Timestamp* tmsp,
    OCI_Timestamp* tmsp_src
);

/**
 * @brief
 * Convert a string to a timestamp and store it in the given timestamp handle
 *
 * @param tmsp - Destination Timestamp handle
 * @param str  - Source date string
 * @param fmt  - Date format
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TimestampFromText
(
    OCI_Timestamp  * tmsp,
    const OCI_Char * str,
    const OCI_Char * fmt
);

/**
 * @brief
 * Convert a timestamp value from the given timestamp handle to a string
 *
 * @param tmsp      - Source Timestamp handle
 * @param fmt       - Timestamp format
 * @param precision - Precision for fractional part of the seconds
 * @param buffer    - Destination buffer (NULL to query the output length)
 * @param length    - In: buffer capacity in characters, terminating NUL included
 *                    Out: number of characters written, or output length on query/failure, NUL excluded
 *
 * @note
 * Uses the unified text output convention: call it with a NULL buffer to get a length sufficient
 * to hold the output. The queried length is exact when it can be computed directly; otherwise it is
 * the smallest safe upper bound that can be determined without rendering the value.
 * If the buffer is too small, \p length receives the required length, the buffer is set to an
 * empty string and the call fails with OCI_ERR_BUFFER_TOO_SMALL.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TimestampToText
(
    OCI_Timestamp  *tmsp,
    const OCI_Char *fmt,
    OCI_Int32       precision,
    OCI_Char       *buffer,
    OCI_Size       *length
);

/**
 * @brief
 * Extract the date part from a timestamp handle
 *
 * @param tmsp  - Timestamp handle
 * @param year  - Place holder for year value
 * @param month - Place holder for month value
 * @param day   - Place holder for day value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TimestampGetDate
(
    OCI_Timestamp* tmsp,
    OCI_Int32    * year,
    OCI_Int32    * month,
    OCI_Int32    * day
);

/**
 * @brief
 * Extract the time portion from a timestamp handle
 *
 * @param tmsp  - Timestamp handle
 * @param hour  - Place holder for hour value
 * @param min   - Place holder for minute value
 * @param sec   - Place holder for second value
 * @param fsec  - Place holder for fractional part of second value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TimestampGetTime
(
    OCI_Timestamp* tmsp,
    OCI_Int32    * hour,
    OCI_Int32    * min,
    OCI_Int32    * sec,
    OCI_Int32    * fsec
);

/**
 * @brief
 * Extract the date and time parts from a timestamp handle
 *
 * @param tmsp  - Timestamp handle
 * @param year  - Place holder for year value
 * @param month - Place holder for month value
 * @param day   - Place holder for day value
 * @param hour  - Place holder for hour value
 * @param min   - Place holder for minute value
 * @param sec   - Place holder for second value
 * @param fsec  - Place holder for fractional part of seconds value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TimestampGetDateTime
(
    OCI_Timestamp* tmsp,
    OCI_Int32    * year,
    OCI_Int32    * month,
    OCI_Int32    * day,
    OCI_Int32    * hour,
    OCI_Int32    * min,
    OCI_Int32    * sec,
    OCI_Int32    * fsec
);

/**
 * @brief
 * Return the time zone name of a timestamp handle
 *
 * @param tmsp - Timestamp handle
 * @param size - Destination string size in characters
 * @param str  - Destination zone name string
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TimestampGetTimeZoneName
(
    OCI_Timestamp* tmsp,
    OCI_Int32      size,
    OCI_Char     * str
);

/**
 * @brief
 * Return the time zone (hour, minute) portion of a timestamp handle
 *
 * @param tmsp  - Timestamp handle
 * @param hour  - Place holder for hour value
 * @param min   - Place holder for min value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TimestampGetTimeZoneOffset
(
    OCI_Timestamp* tmsp,
    OCI_Int32    * hour,
    OCI_Int32    * min
);

/**
 * @brief
 * Add an interval value to a timestamp value of a timestamp handle
 *
 * @param tmsp  - Timestamp handle
 * @param itv   - Interval handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TimestampIntervalAdd
(
    OCI_Timestamp* tmsp,
    OCI_Interval * itv
);

/**
 * @brief
 * Subtract an interval value from a timestamp value of a timestamp handle
 *
 * @param tmsp  - Timestamp handle
 * @param itv   - Interval handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TimestampIntervalSub
(
    OCI_Timestamp* tmsp,
    OCI_Interval * itv
);

/**
 * @brief
 * Store the difference of two timestamp handles into an interval handle
 *
 * @param tmsp  - Timestamp handle (subtrahend)
 * @param tmsp2 - Timestamp2 handle (minuend)
 * @param itv   - Interval handle
 *
 * @note
 * The function acts like tmsp - tmsp2 = itv
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TimestampSubtract
(
    OCI_Timestamp* tmsp,
    OCI_Timestamp* tmsp2,
    OCI_Interval * itv
);

/**
 * @brief
 * Stores the system current date and time as a timestamp value with time zone
 * into the timestamp handle.
 *
 * @param tmsp  - Timestamp handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TimestampSysTimestamp
(
    OCI_Timestamp* tmsp
);

/**
 * @brief
 * Convert an OCI_Timestamp handle value to ISO C time data types
 *
 * @param tmsp  - Timestamp handle
 * @param ptm   - Pointer to a structure tm to receive date/time values
 * @param pt    - Pointer to a time_t to hold the date/time in the time_t format
 *
 * @note
 * Both parameters 'ptm' and 'pt' are optional but one of them has to be provided.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TimestampToCTime
(
    OCI_Timestamp* tmsp,
    struct tm    * ptm,
    time_t       * pt
);

/**
 * @brief
 * Convert ISO C time data type values to an OCI_Timestamp handle
 *
 * @param tmsp  - Timestamp handle
 * @param ptm   - Pointer to a structure tm that holds the date/time value
 * @param t     - Value (time_t) that holds the date/time in the time_t format
 *
 * @note
 * Both parameters 'ptm' and 't' are optional but one of them has to be provided.
 * If 'ptm' is not null, its value is assigned to the OCI_Timestamp handle,
 * otherwise the value of 't' is used.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TimestampFromCTime
(
    OCI_Timestamp   * tmsp,
    const struct tm * ptm,
    time_t            t
);

/**
 * @brief
 * Create a local interval object
 *
 * @param env  - Environment handle
 * @param type - Type of Interval
 *
 * @note
 * Interval type can be:
 * - OCI_INTERVAL_YM : Year/month interval.
 * - OCI_INTERVAL_DS : Day/time interval.
 *
 * @return
 * The Interval handle on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Interval* OCI_API OCI_IntervalCreate
(
    OCI_Environment* env,
    OCI_IntervalType type
);

/**
 * @brief
 * Free an OCI_Interval handle
 *
 * @param itv - Interval handle
 *
 * @warning
 * Only Intervals created with OCI_IntervalCreate() should be freed by
 * OCI_IntervalFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_IntervalFree
(
    OCI_Interval* itv
);

/**
 * @brief
 * Create an array of Interval objects
 *
 * @param env    - Environment handle
 * @param type   - Type of Interval
 * @param nbelem - Number of elements in the array
 *
 * @note
 * See OCI_IntervalCreate() for more details.
 *
 * @return
 * The Interval handle array on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Interval** OCI_API OCI_IntervalArrayCreate
(
    OCI_Environment* env,
    OCI_IntervalType type,
    OCI_UInt32       nbelem
);

/**
 * @brief
 * Free an array of Interval objects
 *
 * @param itvs - Array of Interval objects
 *
 * @warning
 * Only arrays of Intervals created with OCI_IntervalArrayCreate() should be freed by
 * OCI_IntervalArrayFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_IntervalArrayFree
(
    OCI_Interval** itvs
);

/**
 * @brief
 * Return the type of the given Interval object
 *
 * @param itv - Interval handle
 *
 * @note
 * For possible values, see OCI_IntervalCreate().
 *
 * @return
 * The Interval type, or OCI_UNKNOWN if the input handle is NULL.
 *
 */

OCI_SYM_PUBLIC OCI_IntervalType OCI_API OCI_IntervalGetType
(
    OCI_Interval* itv
);

/**
 * @brief
 * Copy the value of an Interval handle to another one
 *
 * @param itv     - Destination Interval handle
 * @param itv_src - Source Interval handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_IntervalCopy
(
    OCI_Interval* itv,
    OCI_Interval* itv_src
);

/**
 * @brief
 * Clone an interval handle
 *
 * @param itv - Interval handle to clone
 *
 * @return
 * A new interval handle holding an independent copy of the source value on
 * success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with OCI_IntervalFree().

 * @note
 * The clone has the same type (OCI_INTERVAL_YM or OCI_INTERVAL_DS) as
 * the source handle.
 *
 */

OCI_SYM_PUBLIC OCI_Interval* OCI_API OCI_IntervalClone
(
    OCI_Interval *itv
);

/**
 * @brief
 * Check if the given interval is valid
 *
 * @param itv - Interval handle
 *
 * @return
 * - Zero if the interval value is valid.
 * - Any other value means the interval value is invalid.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_IntervalCheck
(
    OCI_Interval* itv
);

/**
 * @brief
 * Compares two interval handles
 *
 * @param itv  - Interval1 handle
 * @param itv2 - Interval2 handle
 *
 * @return
 * - -1 if interval1 is smaller than interval2,
 * -  0 if they are equal
 * -  1 if interval1 is greater than interval2.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_IntervalCompare
(
    OCI_Interval* itv,
    OCI_Interval* itv2
);

/**
 * @brief
 * Convert a string to an interval and store it in the given interval handle
 *
 * @param itv  - Destination interval handle
 * @param str  - Source date string
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_IntervalFromText
(
    OCI_Interval   * itv,
    const OCI_Char * str
);

/**
 * @brief
 * Convert an interval value from the given interval handle to a string
 *
 * @param itv           - Source Interval handle
 * @param leading_prec  - Precision of the leading part
 * @param fraction_prec - Precision of the fractional part
 * @param buffer        - Destination buffer (NULL to query the output length)
 * @param length        - In: buffer capacity in characters, terminating NUL included
 *                        Out: number of characters written, or output length on query/failure, NUL excluded
 *
 * @note
 * Uses the unified text output convention: call it with a NULL buffer to get a length sufficient
 * to hold the output. The queried length is exact when it can be computed directly; otherwise it is
 * the smallest safe upper bound that can be determined without rendering the value.
 * If the buffer is too small, \p length receives the required length, the buffer is set to an
 * empty string and the call fails with OCI_ERR_BUFFER_TOO_SMALL.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_IntervalToText
(
    OCI_Interval *itv,
    OCI_Int32     leading_prec,
    OCI_Int32     fraction_prec,
    OCI_Char     *buffer,
    OCI_Size     *length
);

/**
 * @brief
 * Correct an interval handle value with the given time zone
 *
 * @param itv - Interval handle
 * @param str - Time zone name
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_IntervalFromTimeZone
(
    OCI_Interval   * itv,
    const OCI_Char * str
);

/**
 * @brief
 * Return the day / time portion of an interval handle
 *
 * @param itv  - Interval handle
 * @param day  - Place holder for day value
 * @param hour - Place holder for hours value
 * @param min  - Place holder for minutes value
 * @param sec  - Place holder for seconds value
 * @param nsec - Place holder for nanoseconds value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_IntervalGetDaySecond
(
    OCI_Interval* itv,
    OCI_Int32   * day,
    OCI_Int32   * hour,
    OCI_Int32   * min,
    OCI_Int32   * sec,
    OCI_Int32   * nsec
);

/**
 * @brief
 * Return the year / month portion of an interval handle
 *
 * @param itv   - Interval handle
 * @param year  - Place holder for year value
 * @param month - Place holder for month value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_IntervalGetYearMonth
(
    OCI_Interval* itv,
    OCI_Int32   * year,
    OCI_Int32   * month
);

/**
 * @brief
 * Set the day/time portion of the given Interval handle
 *
 * @param itv   - Interval handle
 * @param day   - Day value
 * @param hour  - Hour value
 * @param min   - Minute value
 * @param sec   - Second value
 * @param fsec  - Fractional seconds value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_IntervalSetDaySecond
(
    OCI_Interval* itv,
    OCI_Int32     day,
    OCI_Int32     hour,
    OCI_Int32     min,
    OCI_Int32     sec,
    OCI_Int32     fsec
);

/**
 * @brief
 * Set the year/month portion of the given Interval handle
 *
 * @param itv    - Interval handle
 * @param year   - Year value
 * @param month  - Month value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_IntervalSetYearMonth
(
    OCI_Interval* itv,
    OCI_Int32     year,
    OCI_Int32     month
);

/**
 * @brief
 * Add an Interval handle value to another
 *
 * @param itv   - Destination Interval handle
 * @param itv2  - Interval handle to add
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_IntervalAdd
(
    OCI_Interval* itv,
    OCI_Interval* itv2
);

/**
 * @brief
 * Subtract an interval handle value from another
 *
 * @param itv   - Destination Interval handle
 * @param itv2  - Interval handle to subtract
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_IntervalSubtract
(
    OCI_Interval* itv,
    OCI_Interval* itv2
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiUserTypes Oracle Named Types (Oracle OBJECTs)
  * @{
  *
  * OCILIB implements Oracle Named types (user types and built-in types) through
  * the OCI_Object type.
  *
  * OTT and C structures are not required to use objects in OCILIB.
  *
  * In order to manipulate objects attributes, OCILIB proposes a set of functions
  * to get/set properties for various supported types.
  *
  * Objects can be:
  * - Created as standalone instances (transient objects)
  * - Used for binding (persistent / transient objects)
  * - Retrieved from select statements (persistent / embedded objects)
  *
  * References (Oracle type REF) are identifiers (smart pointers) to objects and
  * are implemented in OCILIB with the type OCI_Reference.
  *
  * OCILIB implements Oracle REFs as strong typed Reference (underlying OCI REFs
  * are weaker in terms of typing).
  * It means it's mandatory to provide type information to:
  * - create a local OCI_Reference handle.
  * - register an OCI_Reference handle for a 'returning into' clause.
  *
  * @note
  * See Oracle Database SQL Language Reference for more details about REF data type.
  *
  * @warning
  * Prior to v3.5.0, OCILIB relied on some OCI routines to set/get objects
  * attributes. These OCI calls had known bugs in Unicode mode that were fixed in Oracle 11gR2.
  * From v3.5.0, OCILIB directly sets objects attributes and thus OCILIB objects
  * can now be used in Unicode mode.
  *
  * @par Example : Inserting a local object into a table
  * @include object.c
  *
  * @par Example : Using Object References
  * @include reference.c
  *
 */

/**
   * @brief
   * Create a local object instance
   *
   * @param typinf - Object type (type info handle)
   *
   * @return
   * The object handle on success, or NULL on failure.
   *
   * Ownership: owned — release the returned handle with the matching
   * OCI_*Free() function when no longer needed.
   */

OCI_SYM_PUBLIC OCI_Object* OCI_API OCI_ObjectCreate
(
    OCI_TypeInfo * typinf
);

/**
 * @brief
 * Free a local object
 *
 * @param obj - Object handle
 *
 * @warning
 * Only objects created with OCI_ObjectCreate() should be freed
 * by OCI_ObjectFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectFree
(
    OCI_Object* obj
);

/**
 * @brief
 * Create an array of Object objects
 *
 * @param typinf - Object type (type info handle)
 * @param nbelem - Number of elements in the array
 *
 * @note
 * See OCI_ObjectCreate() for more details.
 *
 * @return
 * The Object handle array on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Object** OCI_API OCI_ObjectArrayCreate
(
    OCI_TypeInfo * typinf,
    OCI_UInt32     nbelem
);

/**
 * @brief
 * Free an array of Object objects
 *
 * @param objs - Array of Object objects
 *
 * @warning
 * Only arrays of Objects created with OCI_ObjectArrayCreate()
 * should be freed by OCI_ObjectArrayFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectArrayFree
(
    OCI_Object** objs
);

/**
 * @brief
 * Copy an object to another one
 *
 * @param obj     - Destination Object handle
 * @param obj_src - Source Object handle
 *
 * @note
 * Oracle proceeds to a deep copy of the object content.
 * Internal LOB attributes are copied as locators: before the target object is
 * flushed, source and target locators refer to the same LOB value.
 * Copied REF attributes continue to identify the same target objects.
 *
 * @note
 * The two object handles must have the same type, otherwise an exception is thrown.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectCopy
(
    OCI_Object* obj,
    OCI_Object* obj_src
);

/**
 * @brief
 * Clone an object instance
 *
 * @param obj - Object handle to clone
 *
 * @return
 * A new object handle holding an independent copy of the source value on
 * success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with OCI_ObjectFree().

 * @note
 * The clone is created from the type descriptor of the source object.
 *
 */

OCI_SYM_PUBLIC OCI_Object* OCI_API OCI_ObjectClone
(
    OCI_Object *obj
);

/**
 * @brief
 * Return the type of an object instance
 *
 * @param obj - Object handle
 *
 * @note
 * Possible values are:
 *
 * - OCI_OBJ_PERSISTENT : Persistent object from the DB.
 * - OCI_OBJ_TRANSIENT  : Local temporary object.
 * - OCI_OBJ_VALUE      : Embedded object.
 *
 * @return
 * The instance type, or OCI_UNKNOWN if the input handle is NULL.
 *
 */

OCI_SYM_PUBLIC OCI_ObjectType OCI_API OCI_ObjectGetType
(
    OCI_Object* obj
);

/**
 * @brief
 * Retrieve an Oracle Ref handle from an object and assign it to the given
 * OCILIB OCI_Reference handle
 *
 * @param obj - Object handle
 * @param ref - Ref handle
 *
 * @note
 * The type information of the object and the ref must be the same, otherwise
 * an exception is thrown.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectGetSelfReference
(
    OCI_Object    * obj,
    OCI_Reference * ref
);

/**
 * @brief
 * Return the type info object associated with the object
 *
 * @param obj - Object handle
 *
 * @return
 * The type info handle, or NULL on failure.
 *
 * Ownership: borrowed — the returned type-info handle belongs to the connection metadata cache; do not free it. It remains valid until the owning connection is freed.
 */

OCI_SYM_PUBLIC OCI_TypeInfo* OCI_API OCI_ObjectGetTypeInfo
(
    OCI_Object* obj
);

/**
 * @brief
 * Return the OCI_Boolean value of the given object attribute
 *
 * @param obj  - Object handle
 * @param attr - Attribute name
 *
 * @note
 * If the attribute is found in the object descriptor attributes list, then a
 * data type check is performed for integrity.
 * OCI_ObjectGetBoolean() returns a valid value only for OCI_Boolean-based attributes (PL/SQL BOOLEAN and, on Oracle 23ai+, SQL BOOLEAN).
 *
 * @warning
 * Only supported by Oracle 12c and above.
 *
 * @return
 * The attribute value, or FALSE on failure or wrong attribute type.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectGetBoolean
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
* @brief
* Return the number value of the given object attribute
*
* @param obj  - Object handle
* @param attr - Attribute name
*
* @note
* If the attribute is found in the object descriptor attributes list, then a
* data type check is performed for integrity.
* OCI_ObjectGetNumber() returns a valid value only for number-based attributes.
*
* @return
* The attribute value, or NULL on failure or wrong attribute type.
*
* Ownership: borrowed — the returned handle belongs to the object; do not free it. It remains valid until the object is reset or freed.
 */

OCI_SYM_PUBLIC OCI_Number* OCI_API OCI_ObjectGetNumber
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Return the OCI_Int16 value of the given object attribute
 *
 * @param obj  - Object handle
 * @param attr - Attribute name
 *
 * @note
 * If the attribute is found in the object descriptor attributes list, then a
 * data type check is performed for integrity.
 * OCI_ObjectGetInt16() returns a valid value only for integer and number-based attributes.
 *
 * @return
 * The attribute value, or 0 on failure or wrong attribute type.
 *
 */

OCI_SYM_PUBLIC OCI_Int16 OCI_API OCI_ObjectGetInt16
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Return the OCI_UInt16 value of the given object attribute
 *
 * @param obj  - Object handle
 * @param attr - Attribute name
 *
 * @note
 * If the attribute is found in the object descriptor attributes list, then a
 * data type check is performed for integrity.
 * OCI_ObjectGetUInt16() returns a valid value only for integer and number-based attributes.
 *
 * @return
 * The attribute value, or 0 on failure or wrong attribute type.
 *
 */

OCI_SYM_PUBLIC OCI_UInt16 OCI_API OCI_ObjectGetUInt16
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Return the integer value of the given object attribute
 *
 * @param obj  - Object handle
 * @param attr - Attribute name
 *
 * @note
 * If the attribute is found in the object descriptor attributes list, then a
 * data type check is performed for integrity.
 * OCI_ObjectGetInt32() returns a valid value only for integer and number-based attributes.
 *
 * @return
 * The attribute value, or 0 on failure or wrong attribute type.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_ObjectGetInt32
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Return the OCI_UInt32eger value of the given object attribute
 *
 * @param obj  - Object handle
 * @param attr - Attribute name
 *
 * @note
 * If the attribute is found in the object descriptor attributes list, then a
 * data type check is performed for integrity.
 * OCI_ObjectGetUInt32() returns a valid value only for integer and number-based attributes.
 *
 * @return
 * The attribute value, or 0 on failure or wrong attribute type.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ObjectGetUInt32
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Return the big integer value of the given object attribute
 *
 * @param obj  - Object handle
 * @param attr - Attribute name
 *
 * @note
 * If the attribute is found in the object descriptor attributes list, then a
 * data type check is performed for integrity.
 * OCI_ObjectGetInt64() returns a valid value only for integer and number-based attributes.
 *
 * @return
 * The attribute value, or 0 on failure or wrong attribute type.
 *
 */

OCI_SYM_PUBLIC OCI_Int64 OCI_API OCI_ObjectGetInt64
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Return the unsigned big integer value of the given object attribute
 *
 * @param obj  - Object handle
 * @param attr - Attribute name
 *
 * @note
 * If the attribute is found in the object descriptor attributes list, then a
 * data type check is performed for integrity.
 * OCI_ObjectGetUInt64() returns a valid value only for integer and number-based attributes.
 *
 * @return
 * The attribute value, or 0 on failure or wrong attribute type.
 *
 */

OCI_SYM_PUBLIC OCI_UInt64 OCI_API OCI_ObjectGetUInt64
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Return the OCI_Double value of the given object attribute
 *
 * @param obj  - Object handle
 * @param attr - Attribute name
 *
 * @note
 * If the attribute is found in the object descriptor attributes list, then a
 * data type check is performed for integrity.
 * OCI_ObjectGetDouble() returns a valid value only for integer and number-based attributes.
 *
 * @return
 * The attribute value, or 0.0 on failure or wrong attribute type.
 *
 */

OCI_SYM_PUBLIC OCI_Double OCI_API OCI_ObjectGetDouble
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Return the OCI_Float value of the given object attribute
 *
 * @param obj  - Object handle
 * @param attr - Attribute name
 *
 * @note
 * If the attribute is found in the object descriptor attributes list, then a
 * data type check is performed for integrity.
 * OCI_ObjectGetFloat() returns a valid value only for integer and number-based attributes.
 *
 * @return
 * The attribute value, or 0.0 on failure or wrong attribute type.
 *
 */

OCI_SYM_PUBLIC OCI_Float OCI_API OCI_ObjectGetFloat
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Return the string value of the given object attribute
 *
 * @param obj  - Object handle
 * @param attr - Attribute name
 *
 * @note
 * This method can return a string value for any attribute type.
 * It performs implicit string conversions using the same
 * mechanisms as OCI_ResultsetGetString(). See its documentation for more details.
 *
 * @return
 * The attribute value, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Object handle. Do not free or modify it.
 * It remains valid until the next attribute getter call for the same attribute, or OCI_ObjectFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_ObjectGetString
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Return the raw attribute value of the given object attribute into the
 * given buffer
 *
 * @param obj   - Object handle
 * @param attr  - Attribute name
 * @param value - Destination buffer
 * @param len   - Max size to write into buffer

 * @note
 * If the attribute is found in the object descriptor attributes list, then a
 * data type check is performed for integrity.
 * OCI_ObjectGetRaw() copies data into the buffer only for raw-based attributes.
 *
 * @return
 * The number of bytes written to the buffer, or 0 on failure or wrong attribute type.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_ObjectGetRaw
(
    OCI_Object    * obj,
    const OCI_Char* attr,
    void          * value,
    OCI_UInt32      len
);

/**
* @brief
* Return the raw attribute value size of the given object attribute into the
* given buffer
*
* @param obj   - Object handle
* @param attr  - Attribute name
*
* @note
* If the attribute is found in the object descriptor attributes list, then a
* data type check is performed for integrity.
*
* @return
* The size in bytes of the RAW value, or 0 on failure or wrong attribute type.
*
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ObjectGetRawSize
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Return the date value of the given object attribute
 *
 * @param obj  - Object handle
 * @param attr - Attribute name
 *
 * @note
 * If the attribute is found in the object descriptor attributes list, then a
 * data type check is performed for integrity.
 * OCI_ObjectGetDate() returns a valid value only for date-based attributes.
 *
 * @return
 * The attribute value, or NULL on failure or wrong attribute type.
 *
 * Ownership: borrowed — the returned handle belongs to the object; do not free it. It remains valid until the object is reset or freed.
 */

OCI_SYM_PUBLIC OCI_Date* OCI_API OCI_ObjectGetDate
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Return the timestamp value of the given object attribute
 *
 * @param obj  - Object handle
 * @param attr - Attribute name
 *
 * @note
 * If the attribute is found in the object descriptor attributes list, then a
 * data type check is performed for integrity.
 * OCI_ObjectGetTimestamp() returns a valid value only for timestamp-based attributes.
 *
 * @return
 * The attribute value, or NULL on failure or wrong attribute type.
 *
 * Ownership: borrowed — the returned handle belongs to the object; do not free it. It remains valid until the object is reset or freed.
 */

OCI_SYM_PUBLIC OCI_Timestamp* OCI_API OCI_ObjectGetTimestamp
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Return the interval value of the given object attribute
 *
 * @param obj  - Object handle
 * @param attr - Attribute name
 *
 * @note
 * If the attribute is found in the object descriptor attributes list, then a
 * data type check is performed for integrity.
 * OCI_ObjectGetInterval() returns a valid value only for interval-based attributes.
 *
 * @return
 * The attribute value, or NULL on failure or wrong attribute type.
 *
 * Ownership: borrowed — the returned handle belongs to the object; do not free it. It remains valid until the object is reset or freed.
 */

OCI_SYM_PUBLIC OCI_Interval* OCI_API OCI_ObjectGetInterval
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Return the collection value of the given object attribute
 *
 * @param obj  - Object handle
 * @param attr - Attribute name
 *
 * @note
 * If the attribute is found in the object descriptor attributes list, then a
 * data type check is performed for integrity.
 * OCI_ObjectGetColl() returns a valid value only for collection-based attributes.
 *
 * @return
 * The attribute value, or NULL on failure or wrong attribute type.
 *
 * Ownership: borrowed — the returned handle belongs to the object; do not free it. It remains valid until the object is reset or freed.
 */

OCI_SYM_PUBLIC OCI_Collection* OCI_API OCI_ObjectGetColl
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Return the Ref value of the given object attribute
 *
 * @param obj  - Object handle
 * @param attr - Attribute name
 *
 * @note
 * If the attribute is found in the object descriptor attributes list, then a
 * data type check is performed for integrity.
 * OCI_ObjectGetReference() returns a valid value only for Ref-based attributes.
 *
 * @return
 * The attribute value, or NULL on failure or wrong attribute type.
 *
 * Ownership: borrowed — the returned handle belongs to the object; do not free it. It remains valid until the object is reset or freed.
 */

OCI_SYM_PUBLIC OCI_Reference* OCI_API OCI_ObjectGetReference
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Return the object value of the given object attribute
 *
 * @param obj  - Object handle
 * @param attr - Attribute name
 *
 * @note
 * If the attribute is found in the object descriptor attributes list, then a
 * data type check is performed for integrity.
 * OCI_ObjectGetObject() returns a valid value only for object-based attributes.
 *
 * @return
 * The attribute value, or NULL on failure or wrong attribute type.
 *
 * Ownership: borrowed — the returned handle belongs to the object; do not free it. It remains valid until the object is reset or freed.
 */

OCI_SYM_PUBLIC OCI_Object* OCI_API OCI_ObjectGetObject
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Return the lob value of the given object attribute
 *
 * @param obj  - Object handle
 * @param attr - Attribute name
 *
 * @note
 * If the attribute is found in the object descriptor attributes list, then a
 * data type check is performed for integrity.
 * OCI_ObjectGetLob() returns a valid value only for LOB-based attributes.
 *
 * @return
 * The attribute value, or NULL on failure or wrong attribute type.
 *
 * Ownership: borrowed — the returned handle belongs to the object; do not free it. It remains valid until the object is reset or freed.
 */

OCI_SYM_PUBLIC OCI_Lob* OCI_API OCI_ObjectGetLob
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Return the file value of the given object attribute
 *
 * @param obj  - Object handle
 * @param attr - Attribute name
 *
 * @note
 * If the attribute is found in the object descriptor attributes list, then a
 * data type check is performed for integrity.
 * OCI_ObjectGetFile() returns a valid value only for File-based attributes.
 *
 * @return
 * The attribute value, or NULL on failure or wrong attribute type.
 *
 * Ownership: borrowed — the returned handle belongs to the object; do not free it. It remains valid until the object is reset or freed.
 */

OCI_SYM_PUBLIC OCI_File* OCI_API OCI_ObjectGetFile
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Set an object attribute of type OCI_Boolean
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 * @param value  - Boolean value
 *
 * @warning
 * Only supported by Oracle 12c and above.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetBoolean
(
    OCI_Object    * obj,
    const OCI_Char* attr,
    OCI_Boolean     value
);

/**
* @brief
* Set an object attribute of type number
*
* @param obj    - Object handle
* @param attr   - Attribute name
* @param value  - Number value
*
* @return
* TRUE on success, otherwise FALSE.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetNumber
(
    OCI_Object    * obj,
    const OCI_Char* attr,
    OCI_Number    * value
);

/**
 * @brief
 * Set an object attribute of type OCI_Int16
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 * @param value  - Short value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetInt16
(
    OCI_Object    * obj,
    const OCI_Char* attr,
    OCI_Int16       value
);

/**
 * @brief
 * Set an object attribute of type OCI_UInt16
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 * @param value  - Unsigned OCI_Int16 value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetUInt16
(
    OCI_Object     * obj,
    const OCI_Char * attr,
    OCI_UInt16       value
);

/**
 * @brief
 * Set an object attribute of type OCI_Int32
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 * @param value  - Int value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetInt32
(
    OCI_Object    * obj,
    const OCI_Char* attr,
    OCI_Int32       value
);

/**
 * @brief
 * Set an object attribute of type OCI_UInt32
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 * @param value  - Unsigned OCI_Int32 value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetUInt32
(
    OCI_Object    * obj,
    const OCI_Char* attr,
    OCI_UInt32      value
);

/**
 * @brief
 * Set an object attribute of type OCI_Int64
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 * @param value  - Big OCI_Int32 value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetInt64
(
    OCI_Object    * obj,
    const OCI_Char* attr,
    OCI_Int64       value
);

/**
 * @brief
 * Set an object attribute of type OCI_UInt64
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 * @param value  - Unsigned OCI_Int64 value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetUInt64
(
    OCI_Object    * obj,
    const OCI_Char* attr,
    OCI_UInt64      value
);

/**
 * @brief
 * Set an object attribute of type OCI_Double
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 * @param value  - Double value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetDouble
(
    OCI_Object    * obj,
    const OCI_Char* attr,
    OCI_Double      value
);

/**
 * @brief
 * Set an object attribute of type OCI_Float
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 * @param value  - Float value
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetFloat
(
    OCI_Object    * obj,
    const OCI_Char* attr,
    OCI_Float       value
);

/**
 * @brief
 * Set an object attribute of type string
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 * @param value  - String value
 *
 * @note
 * Passing a null pointer for value calls OCI_ObjectSetNull().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetString
(
    OCI_Object    * obj,
    const OCI_Char* attr,
    const OCI_Char* value
);

/**
 * @brief
 * Set an object attribute of type RAW
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 * @param value  - Raw value
 * @param len    - Size of the raw value
 *
 * @note
 * Passing a null pointer for value calls OCI_ObjectSetNull().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetRaw
(
    OCI_Object    * obj,
    const OCI_Char* attr,
    const void    * value,
    OCI_UInt32      len
);

/**
 * @brief
 * Set an object attribute of type Date
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 * @param value  - Date Handle
 *
 * @note
 * Passing a null pointer for value calls OCI_ObjectSetNull().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetDate
(
    OCI_Object    * obj,
    const OCI_Char* attr,
    OCI_Date      * value
);

/**
 * @brief
 * Set an object attribute of type Timestamp
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 * @param value  - Timestamp Handle
 *
 * @note
 * Passing a null pointer for value calls OCI_ObjectSetNull().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetTimestamp
(
    OCI_Object     * obj,
    const OCI_Char * attr,
    OCI_Timestamp  * value
);

/**
 * @brief
 * Set an object attribute of type Interval
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 * @param value  - Interval Handle
 *
 * @note
 * Passing a null pointer for value calls OCI_ObjectSetNull().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetInterval
(
    OCI_Object     * obj,
    const OCI_Char * attr,
    OCI_Interval   * value
);

/**
 * @brief
 * Set an object attribute of type Collection
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 * @param value  - Collection Handle
 *
 * @note
 * Passing a null pointer for value calls OCI_ObjectSetNull().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetColl
(
    OCI_Object     * obj,
    const OCI_Char * attr,
    OCI_Collection * value
);

/**
 * @brief
 * Set an object attribute of type Object
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 * @param value  - Object Handle
 *
 * @warning
 * Ownership: retained copy — this function assigns a copy of the object to the
 * given attribute. Any further modifications of the object passed as the
 * parameter 'value' will not be reflected in the object's attribute set with this call.
 *
 * @note
 * Passing a null pointer for value calls OCI_ObjectSetNull().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetObject
(
    OCI_Object    * obj,
    const OCI_Char* attr,
    OCI_Object    * value
);

/**
 * @brief
 * Set an object attribute of type Lob
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 * @param value  - Lob Handle
 *
 * @note
 * Passing a null pointer for value calls OCI_ObjectSetNull().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetLob
(
    OCI_Object    * obj,
    const OCI_Char* attr,
    OCI_Lob       * value
);

/**
 * @brief
 * Set an object attribute of type File
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 * @param value  - File Handle
 *
 * @note
 * Passing a null pointer for value calls OCI_ObjectSetNull().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetFile
(
    OCI_Object    * obj,
    const OCI_Char* attr,
    OCI_File      * value
);

/**
 * @brief
 * Set an object attribute of type Ref
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 * @param value  - Ref Handle
 *
 * @note
 * Passing a null pointer for value calls OCI_ObjectSetNull().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetReference
(
    OCI_Object     * obj,
    const OCI_Char * attr,
    OCI_Reference  * value
);

/**
 * @brief
 * Check if an object attribute is null
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 *
 * @return
 * TRUE if the attribute is null, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectIsNull
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Set an object attribute to null
 *
 * @param obj    - Object handle
 * @param attr   - Attribute name
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectSetNull
(
    OCI_Object    * obj,
    const OCI_Char* attr
);

/**
 * @brief
 * Retrieve the underlying C (OTT/OCI style) structure of an OCI_Object handle
 *
 * @param obj       - Object handle
 * @param pp_struct - Address of a pointer that receives the C structure of data
 * @param pp_ind    - Address of a pointer that receives the C structure of indicators
 *
 * @note
 * See Oracle OCI programming guide for more details about OTT structures.
 * The members of these structures are OCI data types like OCINumber, OCIString
 * that require mixing OCILIB code and raw OCI code.
 * OCI Object API headers have to be included to handle these data types using OCI object functions.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectGetStruct
(
    OCI_Object* obj,
    void     ** pp_struct,
    void     ** pp_ind
);

/**
 * @brief
 * Convert an object handle value to a string
 *
 * @param obj    - Object handle
 * @param buffer - Destination buffer (NULL to query the output length)
 * @param length - In: buffer capacity in characters, terminating NUL included
 *                 Out: number of characters written, or output length on query/failure, NUL excluded
 *
 * @note
 * Uses the unified text output convention: call it with a NULL buffer to get a length sufficient
 * to hold the output. The queried length is exact when it can be computed directly; otherwise it is
 * the smallest safe upper bound that can be determined without rendering the value.
 * If the buffer is too small, \p length receives the required length, the buffer is set to an
 * empty string and the call fails with OCI_ERR_BUFFER_TOO_SMALL.
 *
 * @note
 * The resulting string is similar to the SQL*PLUS output for UDTs (user types and objects).
 * For RAW and BLOB attributes, their binary values are converted to hexadecimal strings.
 *
 * @warning
 * This convenience method should not be used when performance matters. It is usually called twice (buffer length
 * computation) and must also handle quotes within strings.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ObjectToText
(
    OCI_Object *obj,
    OCI_Char   *buffer,
    OCI_Size   *length
);

/**
 * @brief
 * Create a local Ref instance
 *
 * @param typinf - Ref type
 *
 * @return
 * The Ref handle on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Reference* OCI_API OCI_ReferenceCreate
(
    OCI_TypeInfo * typinf
);

/**
 * @brief
 * Free a local Ref
 *
 * @param ref - Ref handle
 *
 * @warning
 * Only Refs created with OCI_ReferenceCreate() should be freed
 * by OCI_ReferenceFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ReferenceFree
(
    OCI_Reference* ref
);

/**
 * @brief
 * Create an array of Ref objects
 *
 * @param typinf - Object type (type info handle)
 * @param nbelem - Number of elements in the array
 *
 * @note
 * See OCI_ReferenceCreate() for more details.
 *
 * @return
 * The Ref handle array on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Reference** OCI_API OCI_ReferenceArrayCreate
(
    OCI_TypeInfo * typinf,
    OCI_UInt32     nbelem
);

/**
 * @brief
 * Free an array of Ref objects
 *
 * @param refs - Array of Ref objects
 *
 * @warning
 * Only arrays of Refs created with OCI_ReferenceArrayCreate()
 * should be freed by OCI_ReferenceArrayFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ReferenceArrayFree
(
    OCI_Reference** refs
);

/**
 * @brief
 * Assign a Ref to another one
 *
 * @param ref     - Destination Ref handle
 * @param ref_src - Source Ref handle
 *
 * @note
 * The two Ref handles must have the same type, otherwise an exception is thrown.
 *
 * @note
 * This operation copies the REF value. It does not copy the referenced object;
 * both REFs identify the same target object.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ReferenceAssign
(
    OCI_Reference* ref,
    OCI_Reference* ref_src
);

/**
 * @brief
 * Return the type info object associated with the Ref
 *
 * @param ref - Ref handle
 *
 * @return
 * The type info handle, or NULL on failure.
 *
 * Ownership: borrowed — the returned type-info handle belongs to the connection metadata cache; do not free it. It remains valid until the owning connection is freed.
 */

OCI_SYM_PUBLIC OCI_TypeInfo* OCI_API OCI_ReferenceGetTypeInfo
(
    OCI_Reference* ref
);

/**
 * @brief
 * Returns the object pointed by the Ref handle.
 *
 * @param ref   - Ref handle
 *
 * @return
 * The object handle if the Ref is not null, otherwise NULL.
 *
 * Ownership: borrowed — the returned object belongs to the reference pin state; do not free it. It remains valid until the reference is freed, unpinned, or used to pin another object.
 */

OCI_SYM_PUBLIC OCI_Object* OCI_API OCI_ReferenceGetObject
(
    OCI_Reference* ref
);

/**
 * @brief
 * Check if the Ref points to an object or not.
 *
 * @param ref   - Ref handle
 *
 * @return
 * TRUE if it does not point to a valid object, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ReferenceIsNull
(
    OCI_Reference* ref
);

/**
 * @brief
 * Nullify the given Ref handle
 *
 * @param ref   - Ref handle
 *
 * @note
 * This call clears the reference to the object pointed to by the Ref handle.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ReferenceSetNull
(
    OCI_Reference* ref
);

/**
 * @brief
 * Returns the size of the hex representation of the given Ref handle
 *
 * @param ref  - Ref handle
 *
 * @note
 * The returned size is the number of characters needed to store the
 * hex representation of the Ref that can be retrieved with OCI_ReferenceToText().
 *
 * @return
 * The size in characters, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_ReferenceGetHexSize
(
    OCI_Reference* ref
);

/**
 * @brief
 * Converts a Ref handle value to a hexadecimal string.
 *
 * @param ref    - Ref handle
 * @param buffer - Destination buffer (NULL to query the output length)
 * @param length - In: buffer capacity in characters, terminating NUL included
 *                 Out: number of characters written, or output length on query/failure, NUL excluded
 *
 * @note
 * Uses the unified text output convention: call it with a NULL buffer to get a length sufficient
 * to hold the output. The queried length is exact when it can be computed directly; otherwise it is
 * the smallest safe upper bound that can be determined without rendering the value.
 * If the buffer is too small, \p length receives the required length, the buffer is set to an
 * empty string and the call fails with OCI_ERR_BUFFER_TOO_SMALL.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ReferenceToText
(
    OCI_Reference *ref,
    OCI_Char      *buffer,
    OCI_Size      *length
);

/**
 * @brief
 * Return the string representation of the given XmlType handle
 *
 * @param xmlType - XmlType handle
 *
 * @return
 * The XML string content, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_XmlType handle. Do not free or modify it.
 * It remains valid until OCI_XmlTypeFree() is called or the content is reloaded.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_XmlTypeGetContent
(
    OCI_XmlType* xmlType
);

/**
 * @brief
 * Return the number of characters of the XML string content for the given XmlType handle
 *
 * @param xmlType - XmlType handle
 *
 * @return
 * The number of characters, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_XmlTypeGetContentSize
(
    OCI_XmlType* xmlType
);

/**
 * @brief
 * Create a local Vector instance
 *
 * @param env - Environment handle
 *
 * @warning
 * Support for SQL VECTOR type has been introduced in Oracle 23ai (Oracle 23.4)
 *
 * @note
 * Vector instances are local client-side objects scoped to an environment.
 * Using them in SQL statements still requires a connection to a database
 * server supporting the VECTOR type.
 *
 * @return
 * The Vector handle on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Vector* OCI_API OCI_VectorCreate
(
    OCI_Environment* env
);

/**
 * @brief
 * Free a local Vector
 *
 * @param vect - Vector handle
 *
 * @warning
 * Support for SQL VECTOR type has been introduced in Oracle 23ai (Oracle 23.4)
 *
 *
 * @warning
 * Only Vectors created with OCI_VectorCreate() should be freed by OCI_VectorFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_VectorFree
(
    OCI_Vector* vect
);

/**
 * @brief
 * Copy the value of a vector handle to another one
 *
 * @param vect     - Vector handle to update
 * @param vect_src - Vector handle to copy the value from
 *
 * @warning
 * Support for SQL VECTOR type has been introduced in Oracle 23ai (Oracle 23.4)
 *
 * @note
 * Oracle provides no native vector copy primitive: the copy is performed
 * through a conversion round-trip proportional to the vector dimensions.
 *
 * @note
 * A vector created with OCI_VectorCreate() and never populated is empty: it
 * has no dimensions. Copying an empty source resets the destination to the
 * empty state when the destination owns its descriptor (created with
 * OCI_VectorCreate() or OCI_VectorClone()). When the destination does not
 * own its descriptor (array elements, fetched vectors), emptiness cannot be
 * transferred: the copy is a no-op success if the destination already is
 * empty and fails otherwise.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_VectorCopy
(
    OCI_Vector *vect,
    OCI_Vector *vect_src
);

/**
 * @brief
 * Clone a vector handle
 *
 * @param vect - Vector handle to clone
 *
 * @warning
 * Support for SQL VECTOR type has been introduced in Oracle 23ai (Oracle 23.4)
 *
 * @note
 * Oracle provides no native vector copy primitive: the copy is performed
 * through a conversion round-trip proportional to the vector dimensions.
 *
 * @return
 * A new vector handle holding an independent copy of the source value on
 * success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with OCI_VectorFree().
 *
 */

OCI_SYM_PUBLIC OCI_Vector* OCI_API OCI_VectorClone
(
    OCI_Vector *vect
);

/**
 * @brief
 * Create an array of Vector objects
 *
 * @param env    - Environment handle
 * @param nbelem - Number of elements in the array
 *
 * @warning
 * Support for SQL VECTOR type has been introduced in Oracle 23ai (Oracle 23.4).
 *
 * @note
 * See OCI_VectorCreate() for more details.
 *
 * @return
 * The Vector handle array on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Vector** OCI_API OCI_VectorArrayCreate
(
    OCI_Environment* env,
    OCI_UInt32       nbelem
);

/**
 * @brief
 * Free an array of Vector objects
 *
 * @param vects - Array of Vector objects
 *
 * @warning
 * Support for SQL VECTOR type has been introduced in Oracle 23ai (Oracle 23.4)
 *
 * @warning
 * Only arrays of Vectors created with OCI_VectorArrayCreate()
 * should be freed by OCI_VectorArrayFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_VectorArrayFree
(
    OCI_Vector** vects
);

/**
 * @brief
 * Returns information about the vector
 *
 * @param vect       - Vector handle
 * @param format     - Pointer to a variable receiving the vector format
 * @param dimensions - Pointer to a variable receiving the vector number of dimensions
 *
 * @warning
 * Support for SQL VECTOR type has been introduced in Oracle 23ai (Oracle 23.4).
 *
 * @note
 * Possible values for format:
 *
 * - OCI_VEC_FLOAT32
 * - OCI_VEC_FLOAT64
 * - OCI_VEC_INT8
 * - OCI_VEC_BINARY
 *
 * @warning
 * OCI_VEC_BINARY only supported from Oracle 23.5.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_VectorGetInfo
(
    OCI_Vector      * vect,
    OCI_VectorFormat* format,
    OCI_UInt32      * dimensions
);

/**
 * @brief
 * Returns the size in bytes of the dense buffer required by OCI_VectorGetValues()
 *
 * @param vect - Vector handle
 *
 * @warning
 * Support for SQL VECTOR type has been introduced in Oracle 23ai (Oracle 23.4).
 *
 * @note
 * For non-binary formats, the returned size is the number of dimensions
 * multiplied by the element size. For OCI_VEC_BINARY, dimensions are packed
 * eight per byte and the returned size is ceil(dimensions / 8) bytes.
 *
 * @return
 * The required buffer size in bytes, or 0 on failure or when the vector format
 * is flexible/unknown.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_VectorGetValuesSize
(
    OCI_Vector * vect
);

/**
 * @brief
 * Returns the content of a dense vector
 *
 * @param vect       - Vector handle
 * @param values     - Pointer to an array of values
 *
 * @warning
 * Support for SQL VECTOR type has been introduced in Oracle 23ai (Oracle 23.4).
 *
 * @note
 * The output buffer must contain at least OCI_VectorGetValuesSize() bytes.
 * Sparse vectors must be read with OCI_VectorGetSparseValues(); Oracle OCI
 * does not densify sparse vectors through this conversion function.
 * Depending on the vector format:
 *
 * - OCI_VEC_FLOAT32 : array value type is OCI_Float.
 * - OCI_VEC_FLOAT64 : array value type is OCI_Double.
 * - OCI_VEC_INT8    : array value type is char.
 * - OCI_VEC_BINARY  : packed unsigned char bytes, eight dimensions per byte.
 *
 * For OCI_VEC_BINARY, dimension n is stored in byte n / 8 at bit
 * 7 - (n % 8) (most-significant bit first). Oracle requires binary vector
 * dimensions to be a multiple of 8.
 *
 * @warning
 * OCI_VEC_BINARY only supported from Oracle 23.5.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_VectorGetValues
(
    OCI_Vector* vect,
    void      * values
);

/**
 * @brief
 * Set the content of the vector
 *
 * @param vect       - Vector handle
 * @param format     - Vector format
 * @param dimensions - Vector number of dimensions
 * @param values     - Array of values to set
 *
 * @warning
 * Support for SQL VECTOR type has been introduced in Oracle 23ai (Oracle 23.4)
 *
 * @note
 * Depending on the vector format:
 *
 * - OCI_VEC_FLOAT32 : array value type is OCI_Float.
 * - OCI_VEC_FLOAT64 : array value type is OCI_Double.
 * - OCI_VEC_INT8    : array value type is char.
 * - OCI_VEC_BINARY  : packed unsigned char bytes, eight dimensions per byte.
 *
 * For OCI_VEC_BINARY, dimension n is read from byte n / 8 at bit
 * 7 - (n % 8) (most-significant bit first). Oracle requires binary vector
 * dimensions to be a multiple of 8. The input buffer must contain
 * ceil(dimensions / 8) bytes for binary vectors, or dimensions elements for
 * the other formats.
 *
 * @warning
 * OCI_VEC_BINARY only supported from Oracle 23.5.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_VectorSetValues
(
    OCI_Vector     * vect,
    OCI_VectorFormat format,
    OCI_UInt32       dimensions,
    const void     * values
);

/**
 * @brief
 * Set the content of the vector from a given string representation
 *
 * @param vect       - Vector handle
 * @param str        - Vector string representation
 * @param size       - String length (number of characters) - if zero, the length will be computed
 * @param format     - Vector format
 * @param dimensions - Vector number of dimensions
 *
 * @warning
 * Support for SQL VECTOR type has been introduced in Oracle 23ai (Oracle 23.4).
 *
 * @note
 * Depending on the vector format:
 *
 * - OCI_VEC_FLOAT32 : string contains a textual array of OCI_Float representation.
 * - OCI_VEC_FLOAT64 : string contains a textual array of OCI_Double representation.
 * - OCI_VEC_INT8    : string contains a textual array of 8-byte values representation.
 * - OCI_VEC_BINARY  : binary format.
 *
 * @warning
 * OCI_VEC_BINARY only supported from Oracle 23.5.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_VectorFromText
(
    OCI_Vector     * vect,
    const OCI_Char * str,
    OCI_UInt32       size,
    OCI_VectorFormat format,
    OCI_UInt32       dimensions
);

/**
 * @brief
 * Returns a string representation of the vector
 *
 * @param vect   - Vector handle
 * @param buffer - Destination buffer (NULL to query the output length)
 * @param length - In: buffer capacity in characters, terminating NUL included
 *                 Out: number of characters written, or output length on query/failure, NUL excluded
 *
 * @note
 * Uses the unified text output convention: call it with a NULL buffer to get a length sufficient
 * to hold the output. The queried length is exact when it can be computed directly; otherwise it is
 * the smallest safe upper bound that can be determined without rendering the value.
 * If the buffer is too small, \p length receives the required length, the buffer is set to an
 * empty string and the call fails with OCI_ERR_BUFFER_TOO_SMALL.
 *
 * @warning
 * Support for SQL VECTOR type has been introduced in Oracle 23ai (Oracle 23.4).
 *
 * @warning
 * OCI_VEC_BINARY only supported from Oracle 23.5.
 *
 * @warning
 * Known Oracle client bug: in OCI_CHARSET_WIDE builds, Oracle clients >= 23.7
 * truncate the returned text (only the first half is returned).
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_VectorToText
(
    OCI_Vector *vect,
    OCI_Char   *buffer,
    OCI_Size   *length
);

/**
 * @brief
 * Returns whether the vector is stored in sparse format
 *
 * @param vect - Vector handle
 *
 * @warning
 * Sparse vectors are supported from Oracle 23ai RU 23.7.
 * For earlier versions, it always returns FALSE.
 *
 * @return
 * TRUE if the vector is sparse, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_VectorIsSparse
(
    OCI_Vector * vect
);

/**
 * @brief
 * Returns the content of a sparse vector
 *
 * @param vect    - Vector handle
 * @param indices - Pointer to an array receiving the 0-based dimension
 *                  indices of the non-zero values
 * @param values  - Pointer to an array receiving the non-zero values
 * @param count   - IN: capacity of the indices and values arrays.
 *                  OUT: actual number of non-zero values
 *
 * @warning
 * Sparse vectors are supported from Oracle 23ai RU 23.7.
 *
 * @note
 * The indices and values arrays must be large enough to receive the
 * non-zero values. The number of non-zero values is always lower or
 * equal to the total number of dimensions returned by OCI_VectorGetInfo().
 *
 * OCILIB exposes sparse dimension indices using the uniform 0-based indexing
 * convention. OCI sparse index arrays are treated as zero-based for all
 * sparse-capable clients.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_VectorGetSparseValues
(
    OCI_Vector * vect,
    OCI_UInt32 * indices,
    void       * values,
    OCI_UInt32 * count
);

/**
 * @brief
 * Set the content of a sparse vector
 *
 * @param vect       - Vector handle
 * @param format     - Vector format
 * @param dimensions - Vector total number of dimensions
 * @param count      - Number of non-zero values (size of the indices and
 *                     values arrays)
 * @param indices    - Array of 0-based dimension indices of the non-zero values
 * @param values     - Array of non-zero values to set
 *
 * @warning
 * Sparse vectors are supported from Oracle 23ai RU 23.7.
 *
 * @note
 * OCILIB exposes sparse dimension indices using the uniform 0-based indexing
 * convention. OCI sparse index arrays are treated as zero-based for all
 * sparse-capable clients.
 *
 * Depending on the vector format:
 *
 * - OCI_VEC_FLOAT32 : array value type is OCI_Float.
 * - OCI_VEC_FLOAT64 : array value type is OCI_Double.
 * - OCI_VEC_INT8    : array value type is char.
 *
 * @warning
 * OCI_VEC_FLOAT16 and OCI_VEC_BINARY are not supported for sparse vectors.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_VectorSetSparseValues
(
    OCI_Vector       * vect,
    OCI_VectorFormat   format,
    OCI_UInt32         dimensions,
    OCI_UInt32         count,
    const OCI_UInt32 * indices,
    const void       * values
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiAbort Aborting long operations
  * @{
  *
  * The Oracle OCI provides the ability to establish a server connection in:
  *
  * - Blocking mode: each call to an OCI function returns control to the
  *   application when the call completes.
  * - Non-blocking mode (based on polling paradigm): the application has to
  *   call each function until it has completed its job.
  *
  * OCILIB implements OCI in blocking mode. The application has to wait for OCI
  * calls to complete to continue.
  *
  * Some operations can take a long time to be processed by the server.
  *
  * In order to cancel the current pending call, OCILIB provides OCI_ConnectionBreak() that
  * cancels the last internal OCI call and then raises an OCI abortion error code.
  *
  * @note
  * Any call to OCI_ConnectionBreak() has to be done from a separate thread because the
  * thread that has executed a long OCI call is waiting for its OCI call to complete.
  *
  * @par Example
  * @include abort.c
  *
 */

/**
   * @brief
   * Perform an immediate abort of any currently Oracle OCI call
   *
   * @param con - Connection handle
   *
   * @note
   * The current call will abort and generate an error.
   *
   * @note
   * In a shared threaded environment, this is the only operation designed to be
   * called from another thread while a thread is blocked inside the connection
   * domain. See @ref concurrency.
   *
   * @return
   * TRUE on success, or FALSE if the connection handle is NULL.
   *
    */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_ConnectionBreak
(
    OCI_Connection* con
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiMetadata Describing Schema Meta data and Objects
  * @{
  *
  *
  * @par Example
  * @include desc.c
  *
 */

/**
   * @brief
   * Retrieve the available type info information
   *
   * @param con  - Connection handle
   * @param name - Table/view name to query for
   * @param type - Type of object
   *
   * @note
   * Possible values for parameter type are:
   *
   * - OCI_UNKNOWN
   * - OCI_TIF_TABLE
   * - OCI_TIF_VIEW
   * - OCI_TIF_TYPE
   *
   * @note
   * Schema-level types are described through Oracle type descriptors when
   * possible. Package-level records and index-by tables require a fully
   * qualified schema.package.type name and are described through the fallback
   * name-based path because Oracle type-descriptor lookup does not support
   * them. Package-level metadata can therefore differ in fidelity from
   * schema-level type metadata depending on object kind and client version.
   *
   * @return
   * - Type info handle on success.
   * - NULL if the object does not exist.
   * - NULL on failure.
   *
   * Ownership: borrowed — the returned type-info handle belongs to the connection metadata cache; do not free it. It remains valid until the connection is freed.
    */

OCI_SYM_PUBLIC OCI_TypeInfo* OCI_API OCI_TypeInfoGet
(
    OCI_Connection * con,
    const OCI_Char * name,
    OCI_TypeInfoType type
);

/**
 * @brief
 * Return the type of the type info object
 *
 * @param typinf - Type info handle
 *
 * @note
 * Possible values for parameter type are:
 *
 * - OCI_UNKNOWN
 * - OCI_TIF_TABLE
 * - OCI_TIF_VIEW
 * - OCI_TIF_TYPE
 *
 * @return
 * The object type, or OCI_UNKNOWN if the input handle is NULL.
 *
 */

OCI_SYM_PUBLIC OCI_TypeInfoType OCI_API OCI_TypeInfoGetType
(
    OCI_TypeInfo* typinf
);

/**
 * @brief
 * Retrieve connection handle from the type info handle
 *
 * @param typinf - Type info handle
 *
 * @return
 * The connection handle, or NULL on failure.
 *
 * Ownership: borrowed — the returned handle belongs to its parent or owner object; do not free it. It remains valid only while that owner is alive.
 */

OCI_SYM_PUBLIC OCI_Connection* OCI_API OCI_TypeInfoGetConnection
(
    OCI_TypeInfo* typinf
);

/**
 * @brief
 * Free a type info object
 *
 * @param typinf  - Type info handle
 *
 * @note
 * This call is DEPRECATED.
 * OCI_TypeInfo objects are internally tracked and
 * automatically freed when their related connection is freed.
 * Thus this method does nothing.
 *
 * @return
 * TRUE if the input handle is valid, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TypeInfoFree
(
    OCI_TypeInfo* typinf
);

/**
 * @brief
 * Return the number of columns of a table/view/object
 *
 * @param typinf - Type info handle
 *
 * @return
 * The number of columns, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_TypeInfoGetColumnCount
(
    OCI_TypeInfo* typinf
);

/**
 * @brief
 * Return the column object handle at the given index in the table
 *
 * @param typinf - Type info handle
 * @param index  - Column index (0-based)
 *
 * @return
 * - Column handle on success
 * - NULL if index is out of bounds or on error
 *
 * Ownership: borrowed — the returned column belongs to the type-info object; do not free it. It remains valid until the owning connection is freed.
 */

OCI_SYM_PUBLIC OCI_Column* OCI_API OCI_TypeInfoGetColumn
(
    OCI_TypeInfo* typinf,
    OCI_UInt32    index
);

/**
 * @brief
 * Return the index of a column in a table/view/object from its name
 *
 * @param typinf - Type info handle
 * @param name   - Column name
 *
 * @note
 * The column name is case-insensitive.
 *
 * @note
 * Column indexes are 0-based in OCILIB.
 *
 * @return
 * The 0-based column index on success, or -1 if no column has the given name.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_TypeInfoGetColumnIndex
(
    OCI_TypeInfo  * typinf,
    const OCI_Char* name
);

/**
 * @brief
 * Return the column object handle from its name in a table/view/object
 *
 * @param typinf - Type info handle
 * @param name   - Column name
 *
 * @note
 * The column name is case-insensitive.
 *
 * @return
 * The column handle on success, or NULL if no column is found with the given name.
 *
 * Ownership: borrowed — the returned column belongs to the type-info object; do not free it. It remains valid until the owning connection is freed.
 */

OCI_SYM_PUBLIC OCI_Column* OCI_API OCI_TypeInfoGetColumnByName
(
    OCI_TypeInfo  * typinf,
    const OCI_Char* name
);

/**
 * @brief
 * Return the name described by the type info object
 *
 * @param typinf - Type info handle
 *
 * @return
 * The type info name, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_TypeInfo handle. Do not free or modify it.
 * It remains valid until OCI_TypeInfoFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_TypeInfoGetName
(
    OCI_TypeInfo* typinf
);

/**
* @brief
* Indicate if the given UDT type is final
*
* @note
* Non-final types are virtual UDT types that can be inherited.
*
* @param typinf - Type info handle
*
* @note
* This property is only valid for UDTs (OCI_TIF_TYPE).
*
* @return
* - When OCI_TypeInfoGetType() returns OCI_UNKNOWN, OCI_TIF_TABLE, OCI_TIF_VIEW: returns TRUE.
* - When OCI_TypeInfoGetType() returns OCI_TIF_TYPE: returns TRUE if the type is final and FALSE if it is virtual.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_TypeInfoIsFinalType
(
    OCI_TypeInfo* typinf
);

/**
* @brief
* Return the super type of the given type (e.g. parent type for a derived Oracle UDT type)
*
* @param typinf - Type info handle
*
* @note
* This property is only valid for UDTs (OCI_TIF_TYPE).
*
* @return
* - When OCI_TypeInfoGetType() returns OCI_UNKNOWN, OCI_TIF_TABLE, OCI_TIF_VIEW:
*   returns NULL.
* - When OCI_TypeInfoGetType() returns OCI_TIF_TYPE:
*   returns the TypeInfo handle wrapping the parent super type,
*   or NULL if the given type is not deriving from a base type.
*
* Ownership: borrowed — the returned type-info handle belongs to the connection metadata cache; do not free it. It remains valid until the connection is freed.
 */

OCI_SYM_PUBLIC OCI_TypeInfo* OCI_API OCI_TypeInfoGetSuperType
(
    OCI_TypeInfo* typinf
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiFormatting Formatted functions
  * @{
  *
  * OCILIB offers some smart routines that take a variable number of arguments
  * in order to minimize OCILIB function calls and reduce the amount of code lines.
  *
  * On Windows platforms, the target programming language must support the __cdecl
  * calling convention.
  *
  * @note
  * OCI_ConnectionImmediate() and OCI_ConnectionImmediateFormat() support all OCILIB supported types
  * for output results, except:
  * - OCI_Long
  * - OCI_Statement
  * If a query output result contains one of these unsupported types, the function returns FALSE.
  *
  * @note
  * In the parameter list, every output placeholder MUST be preceded by
  * an integer parameter that indicates the type of the placeholder
  * in order to correctly handle the given pointer.
  *
  * Possible values for indicating placeholder types:
  *
  * - OCI_ARG_INT16 ------> OCI_Int16 *
  * - OCI_ARG_UINT16 -----> OCI_UInt16 *
  * - OCI_ARG_INT32 --------> OCI_Int32 *
  * - OCI_ARG_UINT32 -------> OCI_UInt32 *
  * - OCI_ARG_INT64 -----> OCI_Int64 *
  * - OCI_ARG_UINT64 ----> OCI_UInt64 *
  * - OCI_ARG_DOUBLE  ----> OCI_Double *
  * - OCI_ARG_FLOAT ------> OCI_Float *
  * - OCI_ARG_NUMBER -----> OCI_Number *
  * - OCI_ARG_TEXT -------> OCI_Char *
  * - OCI_ARG_TEXT_N -----> OCI_Char *, OCI_UInt32
  * - OCI_ARG_RAW --------> void *
  * - OCI_ARG_DATETIME ---> OCI_Date *
  * - OCI_ARG_LOB --------> OCI_Lob *
  * - OCI_ARG_FILE -------> OCI_File *
  * - OCI_ARG_TIMESTAMP --> OCI_Timestamp *
  * - OCI_ARG_INTERVAL ---> OCI_Interval *
  * - OCI_ARG_OBJECT -----> OCI_Object *
  * - OCI_ARG_COLLECTION -> OCI_Collection *
  * - OCI_ARG_REF --------> OCI_Reference *
  * - OCI_ARG_VECTOR -----> OCI_Vector *
  * - OCI_ARG_JSON -------> OCI_Json *
  *
  * @warning
  * The type tag and the pointer that follows it MUST match. A mismatch
  * (for example OCI_ARG_INT32 followed by a 'OCI_Double *') is undefined behavior -
  * neither the compiler nor OCILIB can detect it. The type-checked macro
  * OCI_ARG_OF() deduces the tag from the pointer type at compile time and is
  * the recommended way to pass output placeholders:
  *
  * @code
  * OCI_Int32 count; OCI_Int64 total;
  * OCI_ConnectionImmediate(con, "select count(*), sum(amount) from t",
  *               OCI_ARG_OF(&count), OCI_ARG_OF(&total));
  * @endcode
  *
  * OCI_ARG_OF() covers all scalar and handle types, plus OCI_ARG_TEXT
  * (OCI_Char *) and OCI_ARG_RAW (void * / unsigned char *). OCI_ARG_TEXT_N is
  * not covered since it requires a second argument (the buffer capacity) -
  * it remains the preferred, bounded way to fetch strings.
  *
  * @warning
  * At least one (tag, pointer) pair must be provided for every column of the
  * result set: the variadic list is consumed once per column. Passing fewer
  * pairs than columns makes the function read past the end of the argument
  * list (undefined behavior). Extra pairs beyond the column count are ignored.
  *
  * @note
  * For output strings and Raws, returned data is copied to the given buffer
  * instead of returning a pointer to the real data.
  * So these buffers must be big enough to hold the column content.
  *
  * - For strings, only the real string is copied.
  * - For Raws, the number of bytes copied is the column size.
  *
  * @warning
  * OCI_ARG_TEXT passes only a pointer, with no capacity, so OCILIB cannot
  * validate it: for character columns the copy is bounded by the column's
  * declared character width; for other types the full converted string is
  * copied. A buffer smaller than the produced string will be overflowed. Use
  * OCI_ARG_TEXT_N instead, which takes the buffer and its character count
  * (terminating null included) as two consecutive arguments and is always
  * bounded:
  *
  * @code
  * OCI_Char name[32];
  * OCI_ConnectionImmediate(con, "select name from products where code = 1",
  *               OCI_ARG_TEXT_N, name, (OCI_UInt32) 32);
  * @endcode
  *
  * @warning
  * Input parameters for formatted functions only support a restricted set of data types.
  *
  * Supported input identifiers:
  *
  * - '%s'  : (OCI_Char *) ----------> input string (quotes are added)
  * - '%m'  : (OCI_Char *) ----------> meta data string (no quotes added)
  * - '%t'  : (OCI_Date *) -------> Date
  * - '%p'  : (OCI_Timestamp *) --> timestamp
  * - '%v'  : (OCI_Interval *) ---> Interval
  * - '%i'  : (OCI_Int32) --------------> signed 32 bits integer
  * - '%u'  : (OCI_UInt32) -----> unsigned 32 bits integer
  * - '%li' : (OCI_Int64) ----------> signed 64 bits integer
  * - '%lu' : (OCI_UInt64) ---------> unsigned 64 bits integer
  * - '%hi' : (OCI_Int16) ------------> signed 16 bits integer
  * - '%hu' : (OCI_UInt16) ---> unsigned 16 bits integer
  * - '%g'  : (OCI_Double, OCI_Float ) ---> Numerics
  * - '%n'  : (OCI_Number *) -----> Number
  * - '%r'  : (OCI_Reference *) --------> Reference
  * - '%j'  : (OCI_Json *) -------> Json document (emitted as a quoted text literal)
  * - '%V'  : (OCI_Vector *) -----> Vector (emitted as a quoted '[...]' literal)
  * - '%o'  : (OCI_Object *) -----> Object  (not implemented yet)
  * - '%c'  : (OCI_Collection *) -------> collection  (not implemented yet)
  *
  * @par Example
  * @include format.c
  *
 */

/**
   * @brief
   * Perform 3 calls (prepare+execute+fetch) in 1 call
   *
   * @param con  - Connection handle
   * @param sql  - SQL statement
   * @param ...  - List of program variables address to store the result of fetch operation
   *
   * @note
   * Every output parameter MUST be preceded by an integer parameter that indicates the type
   * of the placeholder in order to correctly handle the given pointer.
   *
   * @return
   * TRUE on success, otherwise FALSE.
   *
    */

OCI_SYM_PUBLIC OCI_Boolean OCI_ConnectionImmediate
(
    OCI_Connection * con,
    const OCI_Char * sql,
    ...
);

/**
 * @brief
 * Perform 4 calls (prepare+bind+execute+fetch) in 1 call
 *
 * @param con  - Connection handle
 * @param sql  - SQL statement
 * @param ...  - List of program values to format the SQL followed by the
 *               output variables addresses for the fetch operation
 *
 * @note
 * The SQL string is formatted using the tokens documented in the
 * "Supported input identifiers" list of the @ref OcilibCApiFormatting
 * section.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_ConnectionImmediateFormat
(
    OCI_Connection * con,
    const OCI_Char * sql,
    ...
);

/**
 * @brief
 * Prepare a formatted SQL statement or PL/SQL block.
 *
 * @param stmt - Statement handle
 * @param sql  - SQL statement
 * @param ...  - List of program values to format the SQL
 *
 * @note
 * The SQL string is formatted using the tokens documented in the
 * "Supported input identifiers" list of the @ref OcilibCApiFormatting
 * section.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_StatementPrepareFormat
(
    OCI_Statement  * stmt,
    const OCI_Char * sql,
    ...
) OCI_ATTR_FORMAT(2, 3);

/**
 * @brief
 * Execute a formatted SQL statement or PL/SQL block.
 *
 * @param stmt - Statement handle
 * @param sql  - SQL statement
 * @param ...  - List of program values to format the SQL
 *
 * @note
 * The SQL string is formatted using the tokens documented in the
 * "Supported input identifiers" list of the @ref OcilibCApiFormatting
 * section.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 * @warning
 * If a SQL warning occurs while warnings are enabled on the environment:
 * - the function returns TRUE
 * - the SQL warning triggers the global error handler with an OCI_Error having its OCI_ErrorGetType()
 *   attribute set to OCI_ERR_TYPE_WARNING
 * - OCI_GetLastError() will return the OCI_Error object corresponding to the warning
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_StatementExecuteFormat
(
    OCI_Statement  * stmt,
    const OCI_Char * sql,
    ...
) OCI_ATTR_FORMAT(2, 3);

/**
 * @brief
 * Parse a formatted SQL statement or PL/SQL block.
 *
 * @param stmt - Statement handle
 * @param sql  - SQL statement
 * @param ...  - List of program values to format the SQL
 *
 * @note
 * The SQL string is formatted using the tokens documented in the
 * "Supported input identifiers" list of the @ref OcilibCApiFormatting
 * section.
 *
 * @note
 * This call sends the SQL or PL/SQL command to the server for parsing only.
 * The command is not executed.
 * This call is only useful to check if a command is valid or not.
 *
 * @note
 * This call prepares the statement (internal call to OCI_StatementPrepare()) and asks
 * the Oracle server to parse its SQL or PL/SQL command.
 * OCI_StatementExecutePrepared() can be called after OCI_StatementParseFormat() in order to execute the
 * statement, which means that the server will re-parse the command again.
 *
 * @warning
 * Do not use OCI_StatementParseFormat() unless you're only interested in the parsing result
 * because the statement will be parsed again when executed, thus leading to
 * unnecessary server round-trips and less performance.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_StatementParseFormat
(
    OCI_Statement  * stmt,
    const OCI_Char * sql,
    ...
) OCI_ATTR_FORMAT(2, 3);

/**
 * @brief
 * Describe the select list of a formatted SQL select statement.
 *
 * @param stmt - Statement handle
 * @param sql  - SQL statement
 * @param ...  - List of program values to format the SQL
 *
 * @note
 * The SQL string is formatted using the tokens documented in the
 * "Supported input identifiers" list of the @ref OcilibCApiFormatting
 * section.
 *
 * @note
 * This call sends the SELECT SQL order to the server for retrieving the
 * description of the select order only.
 * The command is not executed.
 * This call is only useful to retrieve information on the associated resultset.
 * Call OCI_StatementGetResultset() after OCI_StatementDescribeFormat() to access SELECT list
 * information.
 *
 * @note
 * This call prepares the statement (internal call to OCI_StatementPrepare()) and asks
 * the Oracle server to describe the output SELECT list.
 * OCI_StatementExecutePrepared() can be called after OCI_StatementDescribeFormat() in order to execute the
 * statement, which means that the server will parse and describe the SQL
 * order again.
 *
 * @warning
 * Do not use OCI_StatementDescribeFormat() unless you're only interested in the result set
 * information because the statement will be parsed again when executed, thus
 * leading to unnecessary server round-trips and less performance.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_StatementDescribeFormat
(
    OCI_Statement  * stmt,
    const OCI_Char * sql,
    ...
) OCI_ATTR_FORMAT(2, 3);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiHashTables Hash tables
  * @{
  *
  * OCILIB uses hash tables internally for index/name columns mapping.
  *
  * OCILIB makes its hash table implementation public for general purpose
  * uses.
  *
  * OCI_HashTable objects manage string keys / values that can be:
  *
  * - integers
  * - strings
  * - pointers
  *
  * This hash table implementation:
  *
  * - handles collisions
  * - allows multiple values per key
  *
  * @par Internal conception
  *
  * - The hash table is composed of an array of slots.
  * - Each slot can hold a linked list of entries (one per key)
  * - Each entry can hold a linked list of values
  *
  * @note
  * - The internal hash function computes the index in the array where the entry
  *   has to be inserted/looked up.
  *
  *
  * @note
  * Collisions are handled by chaining method.
  *
  * @include hashtable.c
  *
 */

/**
   * @brief
   * Create a hash table
   *
   * @param env - Environment handle
   * @param size     - Size of the hash table
   * @param type     - Type of the hash table
   *
   * @note
   * Parameter can be one of the following values:
   *
   * - OCI_HASH_STRING  : string values.
   * - OCI_HASH_INTEGER : integer values.
   * - OCI_HASH_POINTER : pointer values.
   *
   * @return
   * The Hash handle on success, or NULL on failure.
   *
   * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_HashTable* OCI_API OCI_HashTableCreate
(
    OCI_Environment *env,
    OCI_UInt32       size,
    OCI_HashType     type
);

/**
 * @brief
 * Destroy a hash table
 *
 * @param table - Table handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_HashTableFree
(
    OCI_HashTable* table
);

/**
 * @brief
 * Return the size of the hash table
 *
 * @param table  - Table handle
 *
 * @return
 * The size of the hash table, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_HashTableGetSize
(
    OCI_HashTable* table
);

/**
 * @brief
 * Return the type of the hash table
 *
 * @param table  - Table handle
 *
 * @note
 * The return value can be one of the following values:
 *
 * - OCI_HASH_STRING  : string values.
 * - OCI_HASH_INTEGER : integer values.
 * - OCI_HASH_POINTER : pointer values.
 *
 * @return
 * The hash table data type, or OCI_UNKNOWN if the input handle is NULL.
 *
 */

OCI_SYM_PUBLIC OCI_HashType OCI_API OCI_HashTableGetType
(
    OCI_HashTable* table
);

/**
 * @brief
 * Add a pair string key / string value to the hash table
 *
 * @param table  - Table handle
 * @param key    - String key
 * @param value  - String value
 *
 * @note
 * Ownership: retained copy — the key and string value are copied into the table.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_HashTableAddString
(
    OCI_HashTable  * table,
    const OCI_Char * key,
    const OCI_Char * value
);

/**
 * @brief
 * Return the string value associated with the given key
 *
 * @param table  - Table handle
 * @param key    - String key
 *
 * @return
 * The stored string associated with the key, or NULL if not found.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_HashTable handle. Do not free or modify it.
 * It remains valid until the entry is removed or OCI_HashTableFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_HashTableGetString
(
    OCI_HashTable  * table,
    const OCI_Char * key
);

/**
 * @brief
 * Adds a pair string key / integer value to the hash table
 *
 * @param table  - Table handle
 * @param key    - String key
 * @param value  - Integer value
 *
 * @note
 * Ownership: retained copy — the key string and integer value are copied into the table.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_HashTableAddInt32
(
    OCI_HashTable  * table,
    const OCI_Char * key,
    OCI_Int32        value
);

/**
 * @brief
 * Return the integer value associated with the given key
 *
 * @param table  - Table handle
 * @param key    - String key
 *
 * @return
 * The stored integer associated with the key, or 0 if not found.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_HashTableGetInt32
(
    OCI_HashTable  * table,
    const OCI_Char * key
);

/**
 * @brief
 * Adds a pair string key / pointer value to the hash table
 *
 * @param table  - Table handle
 * @param key    - String key
 * @param value  - Pointer value
 *
 * @note
 * Ownership: retained copy — the key string is copied into the table.
 * Ownership: retained borrowed reference — the pointer value is stored as a
 * non-owning pointer; the table never frees the pointed-to object.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_HashTableAddPointer
(
    OCI_HashTable  * table,
    const OCI_Char * key,
    void           * value
);

/**
 * @brief
 * Return a pointer associated with the given key
 *
 * @param table  - Table handle
 * @param key    - String key
 *
 * @return
 * The stored pointer associated with the key, or NULL if not found.
 *
 * Ownership: borrowed — the returned pointer is the non-owned application pointer stored in the table; the table does not free the pointed-to object.
 */

OCI_SYM_PUBLIC void* OCI_API OCI_HashTableGetPointer
(
    OCI_HashTable  * table,
    const OCI_Char * key
);

/**
 * @brief
 * Look up an entry matching the key in the table
 *
 * @param table  - Table handle
 * @param key    - String key
 * @param create - Create the entry if it does not exist
 *
 * @return
 * The entry handle if key found/added, or NULL otherwise.
 *
 * Ownership: borrowed — the returned entry belongs to the table; do not free or
 * modify it. It remains valid until OCI_HashTableFree() is called.
 *
 */

OCI_SYM_PUBLIC OCI_HashEntry* OCI_API OCI_HashTableLookup
(
    OCI_HashTable  * table,
    const OCI_Char * key,
    OCI_Boolean      create
);

/**
 * @brief
 * Return the first hash slot that matches the key
 *
 * @param table - Table handle
 * @param key   - String key
 *
 * @return
 * The value handle if key found, or NULL otherwise.
 *
 * Ownership: borrowed — the returned value node belongs to the table; do not
 * free or modify it. It remains valid until OCI_HashTableFree() is called.
 *
 */

OCI_SYM_PUBLIC OCI_HashValue* OCI_API OCI_HashTableGetValue
(
    OCI_HashTable  * table,
    const OCI_Char * key
);

/**
 * @brief
 * Return the entry slot of the hash table internal list at the given position
 *
 * @param table - Table handle
 * @param index - Index
 *
 * @warning
 * Index starts at 0.
 *
 * @return
 * The entry handle, or NULL if index is out of bounds.
 *
 * Ownership: borrowed — the returned entry belongs to the table; do not free or
 * modify it. It remains valid until OCI_HashTableFree() is called.
 *
 */

OCI_SYM_PUBLIC OCI_HashEntry* OCI_API OCI_HashTableGetEntry
(
    OCI_HashTable* table,
    OCI_UInt32     index
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiDirectPath Direct Path loading
  * @{
  *
  * OCILIB (from version 3.2.0) supports the OCI direct path API.
  *
  * The current implementation of the direct path API does not support the following
  * elements:
  * - Object data types (User Defined Types and Object References)
  * - Object tables
  * - Nested tables
  * - SQL string functions
  *
  * All scalar data types (numerics, characters and date/time), including LOBs
  * and LONG types are supported.
  *
  * @par Oracle direct API features (from Oracle Documentation)
  *
  * The direct path load interface allows an application to access the direct path
  * load engine of the Oracle database server to perform the functions of the
  * Oracle SQL*Loader utility.
  * This functionality provides the ability to load data from external files
  * into Oracle database objects, either a table or a partition of a partitioned
  * table.
  * The OCI direct path load interface has the ability to load multiple rows by
  * loading a direct path stream which contains data for multiple rows.
  *
  * @par Oracle direct API limitation (from Oracle Documentation)
  * The direct path load interface has the following limitations which are the
  * same as SQL*Loader:
  *   - triggers are not supported
  *   - check constraints are not supported
  *   - referential integrity constraints are not supported
  *   - clustered tables are not supported
  *   - loading of remote objects is not supported
  *   - user-defined types are not supported
  *   - LOBs must be specified after all scalar columns
  *   - LONGs must be specified last
  *
  * @warning
  *
  * It is recommended to use the direct path interface with an Oracle client that is
  * the same version as the database. With versions < 10g, it is mandatory
  * as it causes segmentation faults and Oracle advises to use the same version
  * for client and server (see metalink KB).
  *
  * @par How to use direct path
  *
  * - 1 : Create a direct path handle with OCI_DirectPathCreate()
  * - 2 : Set (optional) some direct path load attributes
  * - 3 : Describe the columns to load with OCI_DirectPathSetColumn()
  * - 4 : Populate data with OCI_DirectPathSetEntry()
  * - 5 : Convert the data with OCI_DirectPathConvert()
  * - 6 : Load the data into the database with OCI_DirectPathLoad()
  * - 7 : Repeat steps 4,5,6 + reset the stream with OCI_DirectPathReset() until all
  *       rows have been loaded
  * - 8 : Commit the load with OCI_DirectPathFinish()
  * - 9 : Free the direct path handle with OCI_DirectPathFree()
  *
  * @par Example
  * @include directpath.c
  *
 */

/**
   * @brief
   * Create a direct path object
   *
   * @param typinf    - Table type info handle
   * @param partition - Partition name
   * @param nb_cols   - Number of columns to load
   * @param nb_rows   - Maximum of rows to handle per load operation
   *
   * @note
   * Retrieve the table type info handle with OCI_TypeInfoGet().
   * The partition name is not mandatory.
   *
   * @note
   * Parameter 'nb_rows' is ignored for Oracle 8i. Prior to Oracle 9i, it's the
   * OCI client that decides of the number of rows to process per convert/load calls.
   * From Oracle 9i, OCI allows application to specify this value. Note that, the
   * OCI client might not accept the input value. After OCI_DirectPathPrepare() has
   * been successfully called, OCI_DirectPathGetMaxRows() returns the final number
   * of rows used for the given direct path operation.
   *
   * @return
   * The direct path handle on success, or NULL on failure.
   *
   * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_DirectPath* OCI_API OCI_DirectPathCreate
(
    OCI_TypeInfo   * typinf,
    const OCI_Char * partition,
    OCI_UInt32       nb_cols,
    OCI_UInt32       nb_rows
);

/**
 * @brief
 * Free an OCI_DirectPath handle
 *
 * @param dp - Direct path Handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DirectPathFree
(
    OCI_DirectPath* dp
);

/**
 * @brief
 * Describe a column to load into the given table
 *
 * @param dp      - Direct path Handle
 * @param index   - Column index
 * @param name    - Column name
 * @param maxsize - Maximum input value size for a column entry
 * @param format  - Date or numeric format to use
 *
 * @note
 * An error is thrown if:
 * - The column specified by the 'name' parameter is not found in the table
 *   referenced by the type info handle passed to OCI_DirectPathCreate().
 * - The index is out of bounds (= 0 or >= number of columns).
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DirectPathSetColumn
(
    OCI_DirectPath * dp,
    OCI_UInt32       index,
    const OCI_Char * name,
    OCI_UInt32       maxsize,
    const OCI_Char * format
);

/**
 * @brief
 * Prepare the OCI direct path load interface before any rows can be converted
 * or loaded.
 *
 * @param dp - Direct path Handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DirectPathPrepare
(
    OCI_DirectPath* dp
);

/**
 * @brief
 * Set the value of the given row/column array entry
 *
 * @param dp        - Direct path Handle
 * @param row       - Row index
 * @param index     - Column index
 * @param value     - Value to set
 * @param size      - Size of the input value
 * @param complete  - Is the entry content fully provided?
 *
 * @note
 * Row and column indexes start at 0.
 *
 * @note
 * The 'size' parameter is expressed in number of:
 * - bytes for binary columns.
 * - characters for other columns.
 *
 * @note
 * Direct path supports piece loading for LONG and LOB columns. When filling
 * these columns, it is possible to provide input buffer piece by piece. In order
 * to do so:
 * - set the 'complete' parameter to FALSE
 * - set the 'size' parameter to the piece size
 * - Repeat calls to OCI_DirectPathSetEntry() until the data is totally provided
 * - The last call that set the last piece or an entry must specify the value
 *   TRUE for the 'complete' parameter
 *
 * @warning
 * Current Direct Path OCILIB implementation DOES NOT support setting entry
 * content piece by piece as mentioned above. It was planned in the original design
 * but not supported yet. So, always set the complete parameter to TRUE.
 * Setting entry content piece by piece may be supported in future releases.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DirectPathSetEntry
(
    OCI_DirectPath* dp,
    OCI_UInt32      row,
    OCI_UInt32      index,
    const void    * value,
    OCI_UInt32      size,
    OCI_Boolean     complete
);

/**
 * @brief
 * Convert provided user data to the direct path stream format
 *
 * @param dp - Direct path Handle
 *
 * @return
 * Possible return values:
 * - OCI_DPR_COMPLETE : conversion has been successful.
 * - OCI_DPR_ERROR    : an error occurred while converting data.
 * - OCI_DPR_FULL     : the internal stream is full.
 * - OCI_DPR_PARTIAL  : a column has not been fully filled yet.
 * - OCI_DPR_EMPTY    : no data was found to convert.
 *
 * @note
 * - When using conversion mode OCI_DCM_DEFAULT, OCI_DirectPathConvert() stops when
 *   any error is encountered and returns OCI_DPR_ERROR
 * - When using conversion mode OCI_DCM_FORCE, OCI_DirectPathConvert() does not stop
 *   on errors. Instead it discards any erred rows and returns OCI_DPR_COMPLETE once
 *   all rows are processed.
 *
 * @note
 * The list of faulted rows and columns can be retrieved using OCI_DirectPathGetErrorRow() and
 * OCI_DirectPathGetErrorColumn().
 *
 * @note
 * OCI_DirectPathGetAffectedRows() returns the number of rows converted in the last call.
 *
 */

OCI_SYM_PUBLIC OCI_DirPathResult OCI_API OCI_DirectPathConvert
(
    OCI_DirectPath* dp
);

/**
 * @brief
 * Loads the data converted to direct path stream format
 *
 * @param dp - Direct path Handle
 *
 * @return
 * Possible return values:
 * - OCI_DPR_COMPLETE : load has been successful.
 * - OCI_DPR_ERROR    : an error occurred while loading data.
 * - OCI_DPR_FULL     : the internal stream is full.
 * - OCI_DPR_PARTIAL  : a column has not been fully filled yet.
 * - OCI_DPR_EMPTY    : no data was found to load.
 *
 * @note
 * The list of faulted rows can be retrieved using OCI_DirectPathGetErrorRow().
 *
 * @note
 * OCI_DirectPathGetAffectedRows() returns the number of rows successfully loaded in the last call.
 *
 */

OCI_SYM_PUBLIC OCI_DirPathResult OCI_API OCI_DirectPathLoad
(
    OCI_DirectPath* dp
);

/**
 * @brief
 * Reset internal arrays and streams to prepare another load
 *
 * @param dp - Direct path Handle
 *
 * @note
 * Once some data have been converted or loaded, OCI_DirectPathReset() resets
 * internal OCI structures in order to prepare another load operation
 * (set entries, convert and load).
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DirectPathReset
(
    OCI_DirectPath* dp
);

/**
 * @brief
 * Terminate a direct path operation and commit changes into the database
 *
 * @param dp - Direct path Handle
 *
 * @warning
 * The direct path handle cannot be used anymore after this call for any more
 * loading operations; the owned handle must be released with OCI_DirectPathFree().
 *
 * @note
 * Some properties functions of the direct path handle, such as
 * OCI_DirectPathGetRowCount() can be called on a terminated direct path handle.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DirectPathFinish
(
    OCI_DirectPath* dp
);

/**
 * @brief
 * Terminate a direct path operation without committing changes
 *
 * @param dp - Direct path Handle
 *
 * @note
 * Any pending loaded data is canceled.
 * Any load completion operations, such as index maintenance operations, are not performed.
 *
 * @warning
 * The direct path handle cannot be used anymore after this call for any more
 * loading operations; the owned handle must be released with OCI_DirectPathFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DirectPathAbort
(
    OCI_DirectPath* dp
);

/**
 * @brief
 * Execute a data save-point (server side)
 *
 * @param dp - Direct path Handle
 *
 * @note
 * Executing a data save-point is not allowed for LOBs.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DirectPathSave
(
    OCI_DirectPath* dp
);

/**
 * @brief
 * Flushes a partially loaded row from server
 *
 * @param dp - Direct path Handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DirectPathFlushRow
(
    OCI_DirectPath* dp
);

/**
 * @brief
 * Set the current number of rows to convert and load
 *
 * @param dp      - Direct path Handle
 * @param nb_rows - Number of rows to process
 *
 * @warning
 * An OCILIB error will be thrown if the value exceeds the maximum number of
 * rows in the internal arrays.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DirectPathSetCurrentRows
(
    OCI_DirectPath* dp,
    OCI_UInt32      nb_rows
);

/**
 * @brief
 * Return the current number of rows used in the OCILIB internal
 * arrays of rows
 *
 * @param dp - Direct path Handle
 *
 * @return
 * The internal current array size on success, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_DirectPathGetCurrentRows
(
    OCI_DirectPath* dp
);

/**
 * @brief
 * Return the maximum number of rows allocated in the OCI and OCILIB
 * internal arrays of rows
 *
 * @param dp - Direct path Handle
 *
 * @return
 * The internal maximum array size on success, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_DirectPathGetMaxRows
(
    OCI_DirectPath* dp
);

/**
 * @brief
 * Set the default date format string for input conversion
 *
 * @param dp     - Direct path Handle
 * @param format - Date format
 *
 * @note
 * For string to date conversion, Oracle uses:
 * - Column date format.
 * - Default date format (modified by this call).
 * - Default global support environment setting.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DirectPathSetDateFormat
(
    OCI_DirectPath * dp,
    const OCI_Char * format
);

/**
 * @brief
 * Set the parallel loading mode
 *
 * @param dp    - Direct path Handle
 * @param value - Enable/disable parallel mode
 *
 * @note
 * Default value is FALSE.
 *
 * @note
 * Setting the value to TRUE allows multiple load sessions to load the same
 * segment concurrently.
 *
 * @par Parallel loading mode (From Oracle documentation)
 *
 * A direct load operation requires that the object being loaded is locked to
 * prevent DML on the object.
 * Note that queries are lock-free and are allowed while the object is being loaded.
 * - For a table load, if the option is set to:
 *   - FALSE, then the table DML X-Lock is acquired.
 *   - TRUE, then the table DML S-Lock is acquired.
 * - For a partition load, if the option is set to:
 *   - FALSE, then the table DML SX-Lock and partition DML X-Lock is acquired.
 *   - TRUE, then the table DML SS-Lock and partition DML S-Lock is acquired.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DirectPathSetParallel
(
    OCI_DirectPath* dp,
    OCI_Boolean     value
);

/**
 * @brief
 * Set the logging mode for the loading operation
 *
 * @param dp    - Direct path Handle
 * @param value - Enable/disable logging
 *
 * @par Logging mode (from Oracle Documentation)
 *
 * The NOLOG attribute of each segment determines whether image redo or
 * invalidation redo is generated:
 * - FALSE : Use the attribute of the segment being loaded.
 * - TRUE  : No logging. Overrides DDL statement, if necessary.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DirectPathSetNoLog
(
    OCI_DirectPath* dp,
    OCI_Boolean     value
);

/**
 * @brief
 * Set number of elements in the date cache
 *
 * @param dp   - Direct path Handle
 * @param size - Buffer size
 *
 * @note
 * Default value is 0.
 *
 * @note
 * Setting the value to 0 disables the cache.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DirectPathSetCacheSize
(
    OCI_DirectPath* dp,
    OCI_UInt32      size
);

/**
 * @brief
 * Set the size of the internal stream transfer buffer
 *
 * @param dp   - Direct path Handle
 * @param size - Buffer size
 *
 * @note
 * Default value is 64KB.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DirectPathSetBufferSize
(
    OCI_DirectPath* dp,
    OCI_UInt32      size
);

/**
 * @brief
 * Set the direct path conversion mode
 *
 * @param dp   - Direct path Handle
 * @param mode - Conversion mode
 *
 * @note
 * Possible values for parameter 'mode':
 *   - OCI_DCM_DEFAULT : conversion fails on error.
 *   - OCI_DCM_FORCE   : conversion does not fail on error.
 *
 * @note
 * See OCI_DirectPathConvert() for conversion mode details.
 *
 * @note
 * Default value is OCI_DCM_DEFAULT.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DirectPathSetConvertMode
(
    OCI_DirectPath       * dp,
    OCI_DirPathConvertMode mode
);

/**
 * @brief
 * Return the number of rows successfully loaded into the database so far
 *
 * @param dp - Direct path Handle
 *
 * @note
 * Insertions are committed with OCI_DirectPathFinish().
 *
 * @return
 * The number of rows loaded, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_DirectPathGetRowCount
(
    OCI_DirectPath* dp
);

/**
 * @brief
 * Return the number of rows successfully processed during the last
 * conversion or loading call
 *
 * @param dp - Direct path Handle
 *
 * @note
 * This function, called after:
 *
 * - OCI_DirectPathConvert(), returns the number of converted rows.
 * - OCI_DirectPathLoad(), returns the number of loaded rows.
 *
 * @return
 * The number of affected rows, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_DirectPathGetAffectedRows
(
    OCI_DirectPath* dp
);

/**
 * @brief
 * Return the index of a column which caused an error during data conversion
 *
 * @param dp - Direct path Handle
 *
 * @warning
 * Direct path column indexes start at 0.
 *
 * @note
 * Errors may happen while data is converted to direct path stream format
 * using OCI_DirectPathConvert().
 * When using conversion mode OCI_DCM_DEFAULT, OCI_DirectPathConvert() returns
 * OCI_DPR_ERROR on error. OCI_DirectPathGetErrorColumn() returns the column index
 * that caused the error.
 * When using conversion mode OCI_DCM_FORCE, OCI_DirectPathConvert() returns
 * OCI_DPR_COMPLETE even on errors. In order to retrieve the list of all column
 * indexes that have erred, the application can call OCI_DirectPathGetErrorColumn()
 * repeatedly until it returns -1.
 *
 * @note
 * The internal value is reset to 0 when calling OCI_DirectPathConvert().
 *
 * @return
 * -1 if no error occurred, otherwise the index of the column which caused the
 * error.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_DirectPathGetErrorColumn
(
    OCI_DirectPath* dp
);

/**
 * @brief
 * Return the index of a row which caused an error during data conversion
 *
 * @param dp - Direct path Handle
 *
 * @warning
 * Direct path row indexes start at 0.
 *
 * @note
 * Errors may happen:
 * - While data is converted to direct path stream format using OCI_DirectPathConvert().
 * - While data is loaded to the database using OCI_DirectPathLoad().
 *
 * @note
 * When using conversion mode OCI_DCM_DEFAULT, OCI_DirectPathConvert() returns
 * OCI_DPR_ERROR on error. OCI_DirectPathGetErrorRow() returns the row index that
 * caused the error.
 * When using conversion mode OCI_DCM_FORCE, OCI_DirectPathConvert() returns
 * OCI_DPR_COMPLETE even on errors. In order to retrieve the list of all row
 * indexes that have erred, the application can call OCI_DirectPathGetErrorRow()
 * repeatedly until it returns -1.
 *
 * @note
 * After a call to OCI_DirectPathLoad(), in order to retrieve the list of all faulted rows
 * indexes, the application can call OCI_DirectPathGetErrorRow() repeatedly until it returns -1.
 *
 * @note
 * The internal value is reset to 0 when calling OCI_DirectPathConvert(),
 * OCI_DirectPathReset() or OCI_DirectPathLoad().
 *
 * @return
 * -1 if no error occurred, otherwise the index of the row which caused the
 * error.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_DirectPathGetErrorRow
(
    OCI_DirectPath* dp
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiAdvancedQueuing Oracle Advanced Queuing (A/Q)
  * @{
  *
  * OCILIB supports Oracle Advanced Queues features.
  *
  * Let Oracle describe these features:
  *
  * @par Oracle Queues (from Oracle Streams - Advanced Queuing User's Guide)
  *
  * Oracle Streams AQ provides database-integrated message queuing functionality.
  * It is built on top of Oracle Streams and leverages the functions of Oracle
  * Database so that messages can be stored persistently, propagated between
  * queues on different computers and databases, and transmitted using Oracle
  * Net Services and HTTP(S).
  * Because Oracle Streams AQ is implemented in database tables, all operational
  * benefits of high availability, scalability, and reliability are also
  * applicable to queue data. Standard database features such as recovery,
  * restart, and security are supported by Oracle Streams AQ. You can use
  * database development and management tools such as Oracle Enterprise Manager
  * to monitor queues. Like other database tables, queue tables can be imported
  * and exported.
  *
  * @par OCILIB implementation
  *
  * OCILIB provides a (nearly) full C implementation of Advanced Queues available in
  * Oracle OCI and proposes the following data types:
  *  - OCI_Message     : Implementation of messages to enqueue/dequeue from/to queues.
  *  - OCI_Enqueue : Implementation of the enqueuing process.
  *  - OCI_Dequeue : Implementation of the dequeuing process.
  *  - OCI_Agent   : Implementation of Advanced Queues Agents.
  *
  * OCILIB supports AQ message notification with Oracle Client 10gR2 or above.
  *
  * Note that the only AQ features not supported yet by OCILIB are:
  *   - Payloads of type AnyData.
  *   - Enqueuing/dequeuing arrays of messages.
  *   - Optional delivery mode introduced in 10gR2.
  *
  * OCILIB also provides a C API to administrate queues and queue tables initially
  * reserved to PL/SQL and Java (wrappers around PL/SQL calls).
  * This API, based on internal PL/SQL calls wrapping the DBMS_AQADM package procedures, allows the
  * following actions:
  *  - Create, alter, drop and purge queue tables (OCI_QueueTableXXX calls).
  *  - Create, alter, drop, start, stop queues (OCI_QueueXXX calls).
  *
  * Note that the user connected to the database needs particular privileges to manipulate or
  * administrate queues (see Oracle Streams - Advanced Queuing User's Guide for more information
  * on these privileges).
  *
  * @par Example
  * @include queue.c
  *
 */

/**
   * @brief
   * Create a message object based on the given payload type
   *
   * @param typinf - Type info handle
   *
   * @note
   * OCILIB supports 2 types of message payload:
   * - Oracle types (UDT).
   * - RAW data.
   *
   * @note
   * Oracle Type AnyData is not supported in the current version of OCILIB.
   *
   * @note
   * The parameter 'typinf' indicates the type of payload:
   * - For object payload, retrieve the object type information handle with
   *   OCI_TypeInfoGet() using the object type name.
   * - For RAW payload, you MUST pass the object type information retrieved with
   *   OCI_TypeInfoGet() using "SYS.RAW" as object type name.
   *
   * @warning
   * Newly created Message handles have NULL payloads.
   * For Message handling Objects payloads, OCI_MessageGetObject() returns NULL until an object handle is
   * assigned to the message.
   *
   * @note
   * When a local OCI_Message handle is enqueued, it keeps its attributes. If it's enqueued again, another
   * identical message is posted into the queue.
   * To reset a message and empty all its properties, call OCI_MessageReset().
   * Note that OCI_MessageReset() clears the message payload.
   *
   * @return
   * The message handle on success, or NULL on failure.
   *
   * Ownership: owned — release the returned handle with the matching
   * OCI_*Free() function when no longer needed.
   */

OCI_SYM_PUBLIC OCI_Message* OCI_API OCI_MessageCreate
(
    OCI_TypeInfo* typinf
);

/**
 * @brief
 * Free a message object
 *
 * @param msg - Message handle
 *
 * @warning
 * Only message handles created with OCI_MessageCreate() should be freed by OCI_MessageFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_MessageFree
(
    OCI_Message* msg
);

/**
 * @brief
 * Reset all attributes of a message object
 *
 * @param msg - Message handle
 *
 * @note
 * This function calls OCI_MsgSetxxx() with default or NULL attributes.
 *
 * @warning
 * OCI_MessageReset() clears the message payload and sets it to NULL.
 * For messages handling object payloads, OCI_MessageSetObject() must be called again to assign a
 * payload.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_MessageReset
(
    OCI_Message* msg
);

/**
 * @brief
 * Get the object payload of the given message
 *
 * @param msg - Message handle
 *
 * @return
 * The object handle on success, or NULL on failure or if the payload is NULL.
 *
 * Ownership: borrowed — the returned handle belongs to the message; do not free it. It remains valid until the message is reused or freed.
 */

OCI_SYM_PUBLIC OCI_Object* OCI_API OCI_MessageGetObject
(
    OCI_Message* msg
);

/**
 * @brief
 * Set the object payload of the given message
 *
 * @param msg - Message handle
 * @param obj - Object handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_MessageSetObject
(
    OCI_Message * msg,
    OCI_Object  * obj
);

/**
 * @brief
 * Get the JSON payload of the given message
 *
 * @param msg - Message handle
 *
 * @note
 * JSON payloads are supported on Oracle 21c and above. The message must have
 * been created with the canonical type information name `SYS.JSON`.
 * Ownership: borrowed — the returned JSON handle belongs to the message;
 * do not free it.
 *
 * @return
 * The JSON handle on success, or NULL on failure or if the payload is NULL.
 *
 */

OCI_SYM_PUBLIC OCI_Json* OCI_API OCI_MessageGetJson
(
    OCI_Message* msg
);

/**
 * @brief
 * Set the JSON payload of the given message
 *
 * @param msg  - Message handle
 * @param json - JSON handle, or NULL to clear the payload
 *
 * @note
 * JSON payloads are supported on Oracle 21c and above. The message must have
 * been created with the canonical type information name `SYS.JSON`.
 * Ownership: retained copy — the input document is copied into the message
 * internal payload and can be reused or freed after this call.
 *
 * @warning
 * Oracle AQ does not accept an empty JSON descriptor as a payload. A JSON
 * message must have a valid non-null document assigned before enqueueing it.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_MessageSetJson
(
    OCI_Message * msg,
    OCI_Json    * json
);

/**
 * @brief
 * Copy the RAW payload of the given message into the given buffer
 *
 * @param msg  - Message handle
 * @param raw  - Input buffer
 * @param size - Input buffer maximum size
 *
 * @note
 * If parameter 'raw' is NULL, parameter 'size' is filled with the required buffer size
 * Otherwise, 'raw' buffer is filled with RAW content and 'size' holds the number of bytes copied into the given buffer
 *
 * @return
 * TRUE on success, otherwise FALSE on failure or if the payload is object-based.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_MessageGetRaw
(
    OCI_Message * msg,
    void        * raw,
    OCI_UInt32  * size
);

/**
 * @brief
 * Set the RAW payload of the given message
 *
 * @param msg  - Message handle
 * @param raw  - Raw data
 * @param size - Raw data size
 *
 * @return
 * TRUE on success, otherwise FALSE on failure or if the payload is object-based.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_MessageSetRaw
(
    OCI_Message * msg,
    const void  * raw,
    OCI_UInt32    size
);

/**
 * @brief
 * Return the number of attempts that have been made to dequeue the message
 *
 * @param msg - Message handle
 *
 * @return
 * The number of attempts, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_MessageGetAttemptCount
(
    OCI_Message* msg
);

/**
 * @brief
 * Return the number of seconds that a message is delayed for dequeuing
 *
 * @param msg - Message handle
 *
 * @note
 * See OCI_MessageSetEnqueueDelay() for more details.
 *
 * @return
 * The delay in seconds, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_MessageGetEnqueueDelay
(
    OCI_Message* msg
);

/**
 * @brief
 * Set the number of seconds to delay the enqueued message
 *
 * @param msg   - Message handle
 * @param value - Delay in seconds
 *
 * @note
 * The delay represents the number of seconds after which a message is available for dequeuing.
 * When the message is enqueued, its state is set to OCI_AMS_WAITING.
 * When the delay expires, its state is set to OCI_AMS_READY.
 *
 * @note
 * If parameter 'value' is set to zero (default value), the message will be immediately available
 * for dequeuing.
 *
 * @warning
 * Dequeuing by Message ID overrides the delay specification.
 *
 * @warning
 * Delaying processing requires the queue monitor to be started.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_MessageSetEnqueueDelay
(
    OCI_Message * msg,
    OCI_Int32     value
);

/**
 * @brief
 * Return the time the message was enqueued
 *
 * @param msg - Message handle
 *
 * @note
 * Only use this function for messages dequeued from queues.
 *
 * @return
 * The enqueue time as a Date handle, or NULL on failure.
 *
 * Ownership: borrowed — the returned handle belongs to the message; do not free it. It remains valid until the message is reused or freed.
 */

OCI_SYM_PUBLIC OCI_Date* OCI_API OCI_MessageGetEnqueueTime
(
    OCI_Message* msg
);

/**
 * @brief
 * Return the duration that the message is available for dequeuing
 *
 * @param msg - Message handle
 *
 * @note
 * See OCI_MessageSetExpiration() for more details.
 *
 * @return
 * The expiration duration in seconds, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_MessageGetExpiration
(
    OCI_Message* msg
);

/**
 * @brief
 * Set the duration that the message is available for dequeuing
 *
 * @param msg   - Message handle
 * @param value - Duration in seconds
 *
 * @note
 * This parameter is an offset from the delay (see OCI_MessageSetEnqueueDelay())
 * While waiting for expiration, the message state is set to OCI_AMS_READY.
 * If the message is not dequeued before it expires, it will be moved to the exception queue
 * with the state OCI_AMS_EXPIRED.
 *
 * @note
 * If parameter 'value' is set to -1 (default value), the message will not expire.
 *
 * @warning
 * Expiration processing requires the queue monitor to be started.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_MessageSetExpiration
(
    OCI_Message * msg,
    OCI_Int32     value
);

/**
 * @brief
 * Return the state of the message at the time of the dequeue
 *
 * @param msg - Message handle
 *
 * @return
 *  - OCI_UNKNOWN       : the function has failed to get the message state.
 *  - OCI_AMS_READY     : the message is ready to be processed.
 *  - OCI_AMS_WAITING   : the message delay has not yet completed.
 *  - OCI_AMS_PROCESSED : the message has been processed.
 *  - OCI_AMS_EXPIRED   : the message has moved to the exception queue.
 *
 */

OCI_SYM_PUBLIC OCI_MsgState OCI_API OCI_MessageGetState
(
    OCI_Message* msg
);

/**
 * @brief
 * Return the priority of the message
 *
 * @param msg - Message handle
 *
 * @note
 * See OCI_MessageSetPriority() for more details.
 *
 * @return
 * The message priority value.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_MessageGetPriority
(
    OCI_Message* msg
);

/**
 * @brief
 * Set the priority of the message
 *
 * @param msg   - Message handle
 * @param value - Message priority
 *
 * @note
 *   - The priority can be any number, including negative numbers.
 *   - A smaller number indicates higher priority.
 *   - Default value is zero.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_MessageSetPriority
(
    OCI_Message * msg,
    OCI_Int32     value
);

/**
 * @brief
 * Return the ID of the message
 *
 * @param msg - Message handle
 * @param id  - Input buffer
 * @param len - Input buffer maximum size
 *
 * @note
 * The message ID is:
 *  - Generated when the message is enqueued in the queue.
 *  - Retrieved when the message is dequeued from the queue.
 *
 * @note
 * On output, parameter 'len' holds the number of bytes copied into the given buffer.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_MessageGetID
(
    OCI_Message * msg,
    void        * id,
    OCI_UInt32  * len
);

/**
 * @brief
 * Return the original ID of the message in the last queue that generated this message
 *
 * @param msg - Message handle
 * @param id  - Input buffer
 * @param len - Input buffer maximum size
 *
 * @warning
 * When a message is propagated from/to different queues, this ID is the one generated for the
 * message in the previous queue.
 *
 * @note
 * On output, parameter 'len' holds the number of bytes copied into the given buffer.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_MessageGetOriginalID
(
    OCI_Message * msg,
    void        * id,
    OCI_UInt32  * len
);

/**
 * @brief
 * Set the original ID of the message in the last queue that generated this message
 *
 * @param msg  - Message handle
 * @param id   - Message ID
 * @param len  - Message ID size
 *
 * @warning
 * When a message is propagated from/to different queues, this ID is the one generated for the
 * message in the previous queue.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_MessageSetOriginalID
(
    OCI_Message * msg,
    const void  * id,
    OCI_UInt32    len
);

/**
 * @brief
 * Return the original sender of a message
 *
 * @param msg    - Message handle
 *
 * @return
 * The Sender handle (OCI_Agent *) on success (if set at enqueue time), or NULL otherwise.
 *
 * Ownership: borrowed — the returned handle belongs to the message; do not free it. It remains valid until the message is reused or freed.
 */

OCI_SYM_PUBLIC OCI_Agent* OCI_API OCI_MessageGetSender
(
    OCI_Message* msg
);

/**
 * @brief
 * Set the original sender of a message
 *
 * @param msg    - Message handle
 * @param sender - Message sender
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_MessageSetSender
(
    OCI_Message * msg,
    OCI_Agent   * sender
);

/**
 * @brief
 * Set the recipient list of a message to enqueue
 *
 * @param msg       - Message handle
 * @param consumers - Recipients list (array of agent handles)
 * @param count     - Number of recipients
 *
 * @warning
 * This function should only be used for queues which allow multiple consumers.
 * The default recipients are the queue subscribers.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_MessageSetConsumers
(
    OCI_Message * msg,
    OCI_Agent  ** consumers,
    OCI_UInt32    count
);

/**
 * @brief
 * Get the correlation identifier of the message
 *
 * @param msg - Message handle
 *
 * @note
 * See OCI_MessageSetCorrelation() for more details.
 *
 * @return
 * The correlation identifier string, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Message handle. Do not free or modify it.
 * It remains valid until OCI_MessageSetCorrelation() is called on it or OCI_MessageFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_MessageGetCorrelation
(
    OCI_Message* msg
);

/**
 * @brief
 * Set the correlation identifier of the message
 *
 * @param msg         - Message handle
 * @param correlation - Message correlation text
 *
 * @note
 * See OCI_DequeueSetCorrelation() for more details.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_MessageSetCorrelation
(
    OCI_Message    * msg,
    const OCI_Char * correlation
);

/**
 * @brief
 * Get the Exception queue name of the message
 *
 * @param msg - Message handle
 *
 * @warning
 * When calling this function on a message retrieved with OCI_DequeueGet(), the returned value is
 * NULL if the default exception queue associated with the current queue is used (e.g. no user-
 * defined queue specified at enqueue time for the message).
 *
 * @note
 * See OCI_MessageSetExceptionQueue() for more details.
 *
 * @return
 * The exception queue name, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Message handle. Do not free or modify it.
 * It remains valid until OCI_MessageSetExceptionQueue() is called on it or OCI_MessageFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_MessageGetExceptionQueue
(
    OCI_Message* msg
);

/**
 * @brief
 * Set the name of the queue to which the message is moved if it cannot be
 * processed successfully
 *
 * @param msg   - Message handle
 * @param queue - Exception queue name
 *
 * @warning
 * From Oracle Documentation:
 *
 * "Messages are moved into exception queues in two cases:
 *  - If the number of unsuccessful dequeue attempts has exceeded the attribute 'max_retries' of
 *    the given queue.
 *  - If the message has expired.
 *
 * All messages in the exception queue are in the EXPIRED state.
 *
 * The default is the exception queue associated with the queue table.
 *
 * If the exception queue specified does not exist at the time of the move the message will be
 * moved to the default exception queue associated with the queue table and a warning will be
 * logged in the alert file.
 *
 * This attribute must refer to a valid queue name."
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_MessageSetExceptionQueue
(
    OCI_Message    * msg,
    const OCI_Char * queue
);

/**
 * @brief
 * Create an Enqueue object for the given queue
 *
 * @param typinf - Type info handle
 * @param name   - Queue name
 *
 * @note
 * OCILIB supports 2 types of message payload:
 * - Oracle types (UDT).
 * - RAW data.
 *
 * @note
 * Oracle Type AnyData is not supported in the current version of OCILIB.
 *
 * @note
 * The parameter 'typinf' indicates the type of payload to enqueue to the given queue:
 * - For object payload, retrieve the object type information handle with
 *   OCI_TypeInfoGet() using the object type name.
 * - For RAW payload, you MUST pass the object type information retrieved with
 *   OCI_TypeInfoGet() using "SYS.RAW" as object type name.
 *
 * @return
 * The Enqueue handle on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Enqueue* OCI_API OCI_EnqueueCreate
(
    OCI_TypeInfo   * typinf,
    const OCI_Char * name
);

/**
 * @brief
 * Free an Enqueue object
 *
 * @param enqueue - Enqueue handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_EnqueueFree
(
    OCI_Enqueue* enqueue
);

/**
 * @brief
 * Enqueue a message on the queue associated with the Enqueue object
 *
 * @param enqueue - Enqueue handle
 * @param msg     - Message handle to enqueue
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_EnqueuePut
(
    OCI_Enqueue * enqueue,
    OCI_Message * msg
);

/**
* @brief
* Set the enqueuing sequence of messages to put in the queue
*
* @param enqueue  - Enqueue handle
* @param sequence - Enqueuing sequence
*
* @note
* Possible values for parameter 'sequence':
*   - OCI_ASD_BEFORE : enqueue message before another message.
*   - OCI_ASD_TOP    : enqueue message before all messages.
*
* @note
* Default value is OCI_ASD_TOP.
*
* @note
* If the parameter 'sequence' is set to OCI_ASD_BEFORE, the application must
* call OCI_EnqueueSetRelativeMsgID() before enqueuing the next message in the queue.
*
* @note
* In order to stop enqueuing messages using a sequence deviation, call
* OCI_EnqueueSetSequenceDeviation() with the value OCI_ASD_TOP.
*
* @return
* TRUE on success, otherwise FALSE.
*
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_EnqueueSetSequenceDeviation
(
    OCI_Enqueue         * enqueue,
    OCI_QueueSeqDeviation sequence
);

/**
 * @brief
 * Return the sequence deviation of messages to enqueue to the queue
 *
 * @param enqueue - Enqueue handle
 *
 * @note
 * See OCI_EnqueueSetSequenceDeviation() for more details.
 *
 * @return
 * The sequence deviation value.
 *
 */

OCI_SYM_PUBLIC OCI_QueueSeqDeviation OCI_API OCI_EnqueueGetSequenceDeviation
(
    OCI_Enqueue* enqueue
);

/**
 * @brief
 * Set whether the new message is enqueued as part of the current transaction
 *
 * @param enqueue    - Enqueue handle
 * @param visibility - Enqueuing visibility
 *
 * @note
 * Possible values for parameter 'visibility':
 *   - OCI_AMV_IMMEDIATE : enqueue is an independent transaction.
 *   - OCI_AMV_ON_COMMIT : enqueue is part of the current transaction.
 *
 * @note
 * Default value is OCI_AMV_ON_COMMIT.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_EnqueueSetVisibility
(
    OCI_Enqueue       * enqueue,
    OCI_QueueVisibility visibility
);

/**
 * @brief
 * Get the enqueuing/locking behavior
 *
 * @param enqueue - Enqueue handle
 *
 * @note
 * See OCI_EnqueueSetVisibility() for more details.
 *
 * @return
 * The visibility mode value.
 *
 */

OCI_SYM_PUBLIC OCI_QueueVisibility OCI_API OCI_EnqueueGetVisibility
(
    OCI_Enqueue* enqueue
);

/**
 * @brief
 * Set a message identifier to use for enqueuing messages using a sequence deviation
 *
 * @param enqueue - Enqueue handle
 * @param id      - Message identifier
 * @param len     - Pointer to message identifier length
 *
 * @note
 * This call is only valid if OCI_EnqueueSetSequenceDeviation() has been called
 * with the value OCI_ASD_BEFORE.
 *
 * @warning
 * If the function cannot assign the message ID, the content of the parameter 'len' is set to zero.
 *
 * @note
 * See OCI_EnqueueSetSequenceDeviation() for more details.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_EnqueueSetRelativeMsgID
(
    OCI_Enqueue* enqueue,
    const void * id,
    OCI_UInt32   len
);

/**
 * @brief
 * Get the current associated message identifier used for enqueuing messages
 * using a sequence deviation
 *
 * @param enqueue - Enqueue handle
 * @param id      - Buffer to receive the message identifier
 * @param len     - Pointer to buffer max length
 *
 * @warning
 * When the function returns, parameter 'len' holds the number of bytes assigned to parameter 'id'.
 *
 * @note
 * See OCI_EnqueueSetRelativeMsgID() for more details.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_EnqueueGetRelativeMsgID
(
    OCI_Enqueue * enqueue,
    void        * id,
    OCI_UInt32  * len
);

/**
 * @brief
 * Create a Dequeue object for the given queue
 *
 * @param typinf - Type info handle
 * @param name   - Queue name
 *
 * @note
 * OCILIB supports 2 types of message payload:
 * - Oracle types (UDT).
 * - RAW data.
 *
 * @note
 * Oracle Type AnyData is not supported in the current version of OCILIB.
 *
 * @note
 * The parameter 'typinf' indicates the type of payload to dequeue from the given queue:
 * - For object payload, retrieve the object type information handle with
 *   OCI_TypeInfoGet() using the object type name.
 * - For RAW payload, you MUST pass the object type information retrieved with
 *   OCI_TypeInfoGet() using "SYS.RAW" as object type name.
 *
 * @return
 * The Dequeue handle on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Dequeue* OCI_API OCI_DequeueCreate
(
    OCI_TypeInfo   * typinf,
    const OCI_Char * name
);

/**
 * @brief
 * Free a Dequeue object
 *
 * @param dequeue - Dequeue handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DequeueFree
(
    OCI_Dequeue* dequeue
);

/**
 * @brief
 * Dequeue messages from the given queue
 *
 * @param dequeue - Dequeue handle
 *
 * @warning
 * The returned message is handled by the dequeue object.
 * Do not release it with OCI_MessageFree().
 *
 * @warning
 * When dequeuing from a multiple consumer queue, you need
 * to set the navigation mode to OCI_ADN_FIRST_MSG using
 * OCI_DequeueSetNavigation().
 *
 * @return
 * The Message handle on success, or NULL on failure or on timeout.
 *
 * Ownership: borrowed — the returned message belongs to the dequeue and is reset by the next dequeue operation; do not free it.
 */

OCI_SYM_PUBLIC OCI_Message* OCI_API OCI_DequeueGet
(
    OCI_Dequeue* dequeue
);

/**
 * @brief
 * Subscribe one or more dequeues for asynchronous messages notifications
 *
 * @param con      - Connection handle
 * @param dequeues - Array of dequeue handles to subscribe
 * @param count    - Number of dequeues in the array
 * @param timeout  - Notification timeout
 * @param callback - User handler callback fired when messages are ready to be dequeued
 * @param ctx      - User context pointer passed back to the callback (optional)
 *
 * @note
 * OCI_ENV_EVENTS flag must be passed to OCI_EnvironmentCreate() to be able to use
 * asynchronous message notifications.
 *
 * @note
 * The notification port is configured on the environment by calling
 * OCI_EnvironmentSetSubscriptionPort() before the first subscription is registered.
 *
 * @note
 * All dequeues are validated before any subscription state is changed, then
 * registered at once. The handler will be called for any of the subscribed
 * dequeues.
 *
 * @note
 * A dequeue that is already subscribed is rejected. To replace an existing
 * subscription, explicitly call OCI_DequeueUnsubscribe() first. Passing the
 * same dequeue more than once in the batch is also rejected.
 *
 * @note
 * If registration fails, OCILIB does not attach any subscription to the
 * dequeues and performs a best-effort rollback of any partially registered
 * Oracle subscription handles.
 *
 * @note
 * Queue and consumer names are composed as "[schema.]queue[:consumer]". An
 * empty consumer string is treated the same as no consumer: no trailing colon
 * is included.
 *
 * @note
 * Each subscribed dequeue can later be unsubscribed with OCI_DequeueUnsubscribe().
 * OCI_DequeueFree() will also automatically unsubscribe a dequeue if needed.
 * Destruction-time unregistration is best effort: local resources are still
 * released if the server-side unregistration cannot be performed.
 *
 * @note
 * Requires Oracle Client 10gR2 or above.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DequeueSubscribe
(
    OCI_Connection    * con,
    OCI_Dequeue      ** dequeues,
    OCI_UInt32          count,
    OCI_UInt32          timeout,
    OCI_AQNotifyHandler callback,
    void               *ctx
);

/**
 * @brief
 * Unsubscribe a dequeue from asynchronous messages notifications
 *
 * @param dequeue - Dequeue handle
 *
 * @note
 * OCI_DequeueFree() automatically unsubscribes the dequeue if it is still subscribed,
 * so an explicit call to OCI_DequeueUnsubscribe() is not required before freeing.
 * Destruction-time unregistration is best effort: local resources are still
 * released if the server-side unregistration cannot be performed.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DequeueUnsubscribe
(
    OCI_Dequeue* dequeue
);

/**
 * @brief
 * Set the current consumer name to retrieve message for.
 *
 * @param dequeue  - Dequeue handle
 * @param consumer - Consumer name
 *
 * @warning
 * If a queue is not set up for multiple consumers, OCI_DequeueSetConsumer()
 * should not be called, or called with parameter 'consumer' set to NULL.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DequeueSetConsumer
(
    OCI_Dequeue   * dequeue,
    const OCI_Char* consumer
);

/**
 * @brief
 * Get the current consumer name associated with the dequeuing process.
 *
 * @param dequeue - Dequeue handle
 *
 * @note
 * See OCI_DequeueSetConsumer() for more details.
 *
 * @return
 * The consumer name, or NULL if not set.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Dequeue handle. Do not free or modify it.
 * It remains valid until OCI_DequeueSetConsumer() is called on it or OCI_DequeueFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_DequeueGetConsumer
(
    OCI_Dequeue* dequeue
);

/**
 * @brief
 * Set the correlation identifier of the message to be dequeued
 *
 * @param dequeue - Dequeue handle
 * @param pattern - Correlation identifier
 *
 * @note
 * Special pattern matching characters, such as "%" or "_" can be used.
 * If more than one message satisfies the pattern, the order of dequeuing is undetermined.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DequeueSetCorrelation
(
    OCI_Dequeue   * dequeue,
    const OCI_Char* pattern
);

/**
 * @brief
 * Get the correlation identifier of the message to be dequeued
 *
 * @param dequeue - Dequeue handle
 *
 * @note
 * See OCI_DequeueSetCorrelation() for more details.
 *
 * @return
 * The correlation identifier, or NULL if not set.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Dequeue handle. Do not free or modify it.
 * It remains valid until OCI_DequeueSetCorrelation() is called on it or OCI_DequeueFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_DequeueGetCorrelation
(
    OCI_Dequeue* dequeue
);

/**
 * @brief
 * Set the message identifier of the message to be dequeued
 *
 * @param dequeue - Dequeue handle
 * @param id      - Message identifier
 * @param len     - Size of the message identifier
 *
 * @warning
 * If the function cannot assign the message ID, the content of the parameter 'len' is set to zero.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DequeueSetRelativeMsgID
(
    OCI_Dequeue* dequeue,
    const void * id,
    OCI_UInt32   len
);

/**
 * @brief
 * Get the message identifier of the message to be dequeued
 *
 * @param dequeue - Dequeue handle
 * @param id      - Message identifier
 * @param len     - Size of the message identifier
 *
 * @warning
 * When the function returns, parameter 'len' holds the number of bytes assigned to parameter 'id'.
 *
 * @note
 * See OCI_DequeueSetRelativeMsgID() for more details.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DequeueGetRelativeMsgID
(
    OCI_Dequeue * dequeue,
    void        * id,
    OCI_UInt32  * len
);

/**
 * @brief
 * Set whether the new message is dequeued as part of the current transaction
 *
 * @param dequeue    - Dequeue handle
 * @param visibility - Dequeuing mode
 *
 * @warning
 * The visibility parameter is ignored when using the OCI_ADM_BROWSE dequeuing
 * mode (see OCI_DequeueSetMode()).
 *
 * @note
 * Possible values for parameter 'visibility':
 *   - OCI_AMV_IMMEDIATE : dequeue is an independent transaction.
 *   - OCI_AMV_ON_COMMIT : dequeue is part of the current transaction.
 *
 * @note
 * Default value is OCI_AMV_ON_COMMIT.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DequeueSetVisibility
(
    OCI_Dequeue       * dequeue,
    OCI_QueueVisibility visibility
);

/**
 * @brief
 * Get the dequeuing/locking behavior
 *
 * @param dequeue - Dequeue handle
 *
 * @note
 * See OCI_DequeueSetVisibility() for more details.
 *
 * @return
 * The visibility mode value.
 *
 */

OCI_SYM_PUBLIC OCI_QueueVisibility OCI_API OCI_DequeueGetVisibility
(
    OCI_Dequeue* dequeue
);

/**
 * @brief
 * Set the dequeuing/locking behavior
 *
 * @param dequeue - Dequeue handle
 * @param mode    - Dequeuing mode
 *
 * @note
 * Possible values for parameter 'mode':
 *   - OCI_ADM_BROWSE        : read message without acquiring a lock.
 *   - OCI_ADM_LOCKED        : read and obtain write lock on message.
 *   - OCI_ADM_REMOVE        : read the message and delete it.
 *   - OCI_ADM_REMOVE_NODATA : confirm receipt of the message, but do not
 *                             deliver the actual message content.
 *
 * @note
 * Default value is OCI_ADM_REMOVE.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DequeueSetMode
(
    OCI_Dequeue   * dequeue,
    OCI_DequeueMode mode
);

/**
 * @brief
 * Get the dequeuing/locking behavior
 *
 * @param dequeue - Dequeue handle
 *
 * @note
 * See OCI_DequeueSetMode() for more details.
 *
 * @return
 * The dequeuing mode value.
 *
 */

OCI_SYM_PUBLIC OCI_DequeueMode OCI_API OCI_DequeueGetMode
(
    OCI_Dequeue* dequeue
);

/**
 * @brief
 * Set the position of messages to be retrieved.
 *
 * @param dequeue  - Dequeue handle
 * @param position - Navigation position
 *
 * @note
 * The dequeuing uses the following sequence:
 *   - Find messages using the navigation position.
 *   - Apply search criteria (message correlation).
 *   - Get message.
 *
 * @note
 * Possible values for parameter 'position':
 *   - OCI_ADN_FIRST_MSG        : retrieves the first message which is available.
 *   - OCI_ADN_NEXT_MSG         : retrieves the next message which is available.
 *   - OCI_ADN_NEXT_TRANSACTION : skips the remainder of the current transaction
 *                                group (if any) and retrieves the first message
 *                                of the next transaction group.
 *
 * @note
 * Default value is OCI_ADN_NEXT_MSG.
 *
 * @warning
 * OCI_ADN_NEXT_TRANSACTION can only be used if message grouping is enabled for the given queue.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DequeueSetNavigation
(
    OCI_Dequeue  * dequeue,
    OCI_DequeueNav position
);

/**
 * @brief
 * Return the navigation position of messages to retrieve from the queue
 *
 * @param dequeue - Dequeue handle
 *
 * @note
 * See OCI_DequeueSetNavigation() for more details.
 *
 * @return
 * The navigation position value.
 *
 */

OCI_SYM_PUBLIC OCI_DequeueNav OCI_API OCI_DequeueGetNavigation
(
    OCI_Dequeue* dequeue
);

/**
 * @brief
 * Set the time that OCI_DequeueGet() waits for messages if no messages are
 * currently available
 *
 * @param dequeue - Dequeue handle
 * @param timeout - Timeout in seconds
 *
 * @note
 * - Any positive values in seconds are valid.
 * - The value 0 is accepted and means OCI_DequeueGet() does not wait for
 *   messages and returns immediately if no messages are available.
 * - The value -1 is accepted and means OCI_DequeueGet() waits forever (until
 *   a message is available in the queue).
 *
 * @note
 * Default value is -1 (wait forever).
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DequeueSetWaitTime
(
    OCI_Dequeue* dequeue,
    OCI_Int32    timeout
);

/**
 * @brief
 * Return the time that OCI_DequeueGet() waits for messages if no messages are currently available
 *
 * @param dequeue - Dequeue handle
 *
 * @note
 * See OCI_DequeueSetWaitTime() for more details.
 *
 * @return
 * The timeout value in seconds.
 *
 */

OCI_SYM_PUBLIC OCI_Int32 OCI_API OCI_DequeueGetWaitTime
(
    OCI_Dequeue* dequeue
);

/**
 * @brief
 * Set the Agent list to listen to messages for
 *
 * @param dequeue   - Dequeue handle
 * @param consumers - Agent handle array
 * @param count     - Number of agents in the array
 *
 * @return
 * TRUE on success, otherwise FALSE.
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DequeueSetAgentList
(
    OCI_Dequeue* dequeue,
    OCI_Agent ** consumers,
    OCI_UInt32   count
);

/**
 * @brief
 * Listen for messages that match any recipient of the associated Agent list
 *
 * @param dequeue - Dequeue handle
 * @param timeout - Timeout in seconds
 *
 * @note
 * If an Agent handle is returned, messages are available for this agent.
 * In order to retrieve its messages:
 * - Call OCI_DequeueSetConsumer() with the name of agent using OCI_AgentGetName().
 * - Call OCI_DequeueGet() to dequeue its pending messages.
 *
 * @warning
 * The return value is valid only until:
 * - OCI_DequeueListen() is called again.
 * - OCI_DequeueFree() is called to free the Dequeue object.
 * Do not store the handle value across calls to OCI_DequeueListen().
 *
 * @return
 * An Agent handle for whom messages are available on success, or NULL otherwise.
 *
 * Ownership: borrowed — the returned agent belongs to the dequeue and is reused by the next listen operation; do not free it.
 */

OCI_SYM_PUBLIC OCI_Agent* OCI_API OCI_DequeueListen
(
    OCI_Dequeue* dequeue,
    OCI_Int32    timeout
);

/**
 * @brief
 * Create an AQ agent object
 *
 * @param con     - Connection handle
 * @param name    - Agent name
 * @param address - Agent address
 *
 * @note
 * An AQ agent object is:
 * - Used as recipient information when enqueuing a message.
 * - Used as sender information when dequeuing a message.
 * - Used for listening to messages only from identified senders.
 *
 * @note
 * The AQ agent address can be any Oracle identifier, up to 128 bytes.
 * The AQ agent name can be any Oracle identifier, up to 30 bytes.
 *
 * @return
 * The AQ agent handle on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Agent* OCI_API OCI_AgentCreate
(
    OCI_Connection * con,
    const OCI_Char * name,
    const OCI_Char * address
);

/**
 * @brief
 * Free an AQ agent object
 *
 * @param agent - AQ agent handle
 *
 * @warning
 * Only AQ agent handles created with OCI_AgentCreate() should be freed by OCI_AgentFree().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_AgentFree
(
    OCI_Agent* agent
);

/**
 * @brief
 * Set the given AQ agent name
 *
 * @param agent - AQ agent handle
 * @param name  - AQ agent name
 *
 * @note
 * The AQ agent name is used to identify a message sender or recipient when enqueuing/dequeuing
 * a message.
 *
 * @note
 * The AQ agent name can be any Oracle identifier, up to 30 bytes.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_AgentSetName
(
    OCI_Agent     * agent,
    const OCI_Char* name
);

/**
 * @brief
 * Get the given AQ agent name
 *
 * @param agent - AQ agent handle
 *
 * @return
 * The AQ agent name on success, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Agent handle. Do not free or modify it.
 * It remains valid until OCI_AgentSetName() is called on it or OCI_AgentFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_AgentGetName
(
    OCI_Agent* agent
);

/**
 * @brief
 * Set the given AQ agent address
 *
 * @param agent   - AQ agent handle
 * @param address - AQ agent address
 *
 * @note
 * The parameter 'address' must be of the form: [schema.]queue_name[\@dblink].
 *
 * @note
 * The AQ agent address can be any Oracle identifier, up to 128 bytes.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_AgentSetAddress
(
    OCI_Agent     * agent,
    const OCI_Char* address
);

/**
 * @brief
 * Get the given AQ agent address
 *
 * @param agent - AQ agent handle
 *
 * @note
 * See OCI_AgentSetAddress() for more details.
 *
 * @return
 * The AQ agent address on success, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Agent handle. Do not free or modify it.
 * It remains valid until OCI_AgentSetAddress() is called on it or OCI_AgentFree() is called.
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_AgentGetAddress
(
    OCI_Agent* agent
);

/**
 * @brief
 * Create a queue
 *
 * @param con                   - Connection handle
 * @param queue_name            - Queue name
 * @param queue_table           - Queue table name
 * @param queue_type            - Queue type
 * @param max_retries           - Maximum number of attempts to dequeue a message
 * @param retry_delay           - Number of seconds between attempts to dequeue a message
 * @param retention_time        - Number of seconds a message is retained in the queue table after
 *                                being dequeued from the queue
 * @param dependency_tracking   - Parameter reserved for future use by Oracle (MUST be set to FALSE)
 * @param comment               - Description of the queue
 *
 * @note
 * Parameter 'queue_name' can specify the schema where to create the queue ([schema.]queue_name).
 * Queue names cannot be longer than 24 characters (Oracle limit for user queues).
 *
 * @note
 * Possible values for parameter 'queue_type':
 *  - OCI_AQT_NORMAL            : Normal queue.
 *  - OCI_AQT_EXCEPTION         : Exception queue.
 *  - OCI_AQT_NON_PERSISTENT    : Non-persistent queue.
 *
 * To set default values, pass:
 *  - queue_type     : OCI_AQT_NORMAL.
 *  - max_retries    : 0.
 *  - retry_delay    : 0.
 *  - retention_time : 0.
 *  - comment        : NULL.
 *
 * @note
 * This call wraps the PL/SQL procedure DBMS_AQADM.CREATE_QUEUE().
 * Refer to Oracle Streams - Advanced Queuing User's Guide for more details.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_QueueCreate
(
    OCI_Connection * con,
    const OCI_Char * queue_name,
    const OCI_Char * queue_table,
    OCI_QueueType    queue_type,
    OCI_UInt32       max_retries,
    OCI_UInt32       retry_delay,
    OCI_UInt32       retention_time,
    OCI_Boolean      dependency_tracking,
    const OCI_Char * comment
);

/**
 * @brief
 * Alter the given queue
 *
 * @param con                   - Connection handle
 * @param queue_name            - Queue name
 * @param max_retries           - Maximum number of attempts to dequeue a message
 * @param retry_delay           - Number of seconds between attempts to dequeue a message
 * @param retention_time        - Number of seconds a message is retained in the queue table after
 *                                being dequeued from the queue
 * @param comment               - Description of the queue
 *
 * @note
 * See OCI_QueueCreate() for more details.
 *
 * @warning
 * This function updates all attributes handled in the parameter list.
 *
 * @note
 * This call wraps the PL/SQL procedure DBMS_AQADM.ALTER_QUEUE().
 * Refer to Oracle Streams - Advanced Queuing User's Guide for more details.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_QueueAlter
(
    OCI_Connection * con,
    const OCI_Char * queue_name,
    OCI_UInt32       max_retries,
    OCI_UInt32       retry_delay,
    OCI_UInt32       retention_time,
    const OCI_Char * comment
);

/**
 * @brief
 * Drop the given queue
 *
 * @param con        - Connection handle
 * @param queue_name - Queue name
 *
 * @warning
 * A queue can be dropped only if it has been stopped before.
 *
 * @note
 * This call wraps the PL/SQL procedure DBMS_AQADM.DROP_QUEUE().
 * Refer to Oracle Streams - Advanced Queuing User's Guide for more details.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_QueueDrop
(
    OCI_Connection * con,
    const OCI_Char * queue_name
);

/**
 * @brief
 * Start the given queue
 *
 * @param con        - Connection handle
 * @param queue_name - Queue name
 * @param enqueue    - Enable enqueue
 * @param dequeue    - Enable dequeue
 *
 * @warning
 * For exception queues, only enqueuing is allowed.
 *
 * @note
 * This call wraps the PL/SQL procedure DBMS_AQADM.START_QUEUE().
 * Refer to Oracle Streams - Advanced Queuing User's Guide for more details.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_QueueStart
(
    OCI_Connection * con,
    const OCI_Char * queue_name,
    OCI_Boolean      enqueue,
    OCI_Boolean      dequeue
);

/**
 * @brief
 * Stop enqueuing or dequeuing or both on the given queue
 *
 * @param con        - Connection handle
 * @param queue_name - Queue name
 * @param enqueue    - Disable enqueue
 * @param dequeue    - Disable dequeue
 * @param wait       - Wait for current pending enqueues/dequeues
 *
 * @warning
 * A queue cannot be stopped if there are pending transactions against the queue.
 *
 * @note
 * This call wraps the PL/SQL procedure DBMS_AQADM.STOP_QUEUE().
 * Refer to Oracle Streams - Advanced Queuing User's Guide for more details.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_QueueStop
(
    OCI_Connection * con,
    const OCI_Char * queue_name,
    OCI_Boolean      enqueue,
    OCI_Boolean      dequeue,
    OCI_Boolean      wait
);

/**
 * @brief
 * Create a queue table for messages of the given type
 *
 * @param con                   - Connection handle
 * @param queue_table           - Queue table name
 * @param queue_payload_type    - Message type name
 * @param storage_clause        - Additional clauses for the table storage
 * @param sort_list             - Additional columns name to use for sorting
 * @param multiple_consumers    - Enable multiple consumers for each message
 * @param message_grouping      - Specifies if messages are grouped within a transaction
 * @param comment               - Description of the queue table
 * @param primary_instance      - Primary owner (instance) of the queue table
 * @param secondary_instance    - Owner of the queue table if the primary instance is not available
 * @param compatible            - Lowest database version with which the queue table is compatible
 *
 * @note
 * Parameter 'queue_table' can specify the schema where to create the queue table ([schema.]queue_table).
 * Queue table names cannot be longer than 24 characters (Oracle limit for user queue tables).
 *
 * @note
 * Possible values for parameter 'queue_payload_type':
 * - For Oracle types (UDT) : use the type name ([schema.].type_name).
 * - For RAW data           : use "SYS.RAW" or "RAW" (depending on Oracle versions - for latest ones, use "RAW").
 *
 * @note
 * Possible values for parameter 'message_grouping':
 *  - OCI_AGM_NONE            : each message is treated individually.
 *  - OCI_AGM_TRANSACTIONNAL  : all messages enqueued in one transaction are considered part of
 *                              the same group and can be dequeued as a group of related messages.
 *
 * @note
 * Possible values for parameter 'compatible':
 * - "8.0", "8.1", "10.0"
 *
 * To set default values, pass:
 *  - storage_clause    : NULL.
 *  - sort_list         : NULL.
 *  - message_grouping  : OCI_AGM_NONE.
 *  - comment           : NULL.
 *  - primary_instance  : 0.
 *  - secondary_instance: 0.
 *  - compatible        : NULL.
 *
 * @note
 * This call wraps the PL/SQL procedure DBMS_AQADM.CREATE_QUEUE_TABLE().
 * Refer to Oracle Streams - Advanced Queuing User's Guide for more details.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_QueueTableCreate
(
    OCI_Connection  * con,
    const OCI_Char  * queue_table,
    const OCI_Char  * queue_payload_type,
    const OCI_Char  * storage_clause,
    const OCI_Char  * sort_list,
    OCI_Boolean       multiple_consumers,
    OCI_QueueGrouping message_grouping,
    const OCI_Char  * comment,
    OCI_UInt32        primary_instance,
    OCI_UInt32        secondary_instance,
    const OCI_Char  * compatible
);

/**
 * @brief
 * Alter the given queue table
 *
 * @param con                   - Connection handle
 * @param queue_table           - Queue table name
 * @param comment               - Description of the queue table
 * @param primary_instance      - Primary owner (instance) of the queue table
 * @param secondary_instance    - Owner of the queue table if the primary instance is not available
 *
 * @note
 * See OCI_QueueTableCreate() for more details.
 *
 * @note
 * This call wraps the PL/SQL procedure DBMS_AQADM.ALTER_QUEUE_TABLE().
 * Refer to Oracle Streams - Advanced Queuing User's Guide for more details.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_QueueTableAlter
(
    OCI_Connection * con,
    const OCI_Char * queue_table,
    const OCI_Char * comment,
    OCI_UInt32       primary_instance,
    OCI_UInt32       secondary_instance
);

/**
 * @brief
 * Drop the given queue table
 *
 * @param con         - Connection handle
 * @param queue_table - Queue table name
 * @param force       - Force the deletion of objects related to the queue table
 *
 * @note
 * Possible values for 'force':
 *  - TRUE  : all queues using the queue table and their associated propagation schedules are
 *            dropped automatically.
 *  - FALSE : all the queues using the given queue table must be stopped and dropped before the
 *            queue table can be dropped.
 *
 * @note
 * This call wraps the PL/SQL procedure DBMS_AQADM.DROP_QUEUE_TABLE().
 * Refer to Oracle Streams - Advanced Queuing User's Guide for more details.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_QueueTableDrop
(
    OCI_Connection * con,
    const OCI_Char * queue_table,
    OCI_Boolean      force
);

/**
 * @brief
 * Purge messages from the given queue table
 *
 * @param con             - Connection handle
 * @param queue_table     - Queue table name
 * @param purge_condition - Optional SQL based conditions (see notes)
 * @param block           - Lock all queues using the queue table while doing the purge
 * @param delivery_mode   - Type of message to purge
 *
 * @note
 * Possible values for parameter 'delivery_mode':
 *  - OCI_APM_BUFFERED      : purge only buffered messages.
 *  - OCI_APM_PERSISTENT    : purge only persistent messages.
 *  - OCI_APM_ALL           : purge all messages.
 *
 * @note
 * For more information about the SQL purge conditions, refer to
 * Oracle Streams - Advanced Queuing User's Guide for more details.
 *
 * @warning
 * This feature is only available from Oracle 10gR2.
 * This function does nothing and returns TRUE if the server version is < Oracle 10gR2.
 *
 * @note
 * This call wraps the PL/SQL procedure DBMS_AQADM.PURGE_QUEUE_TABLE().
 * Refer to Oracle Streams - Advanced Queuing User's Guide for more details.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_QueueTablePurge
(
    OCI_Connection   * con,
    const OCI_Char   * queue_table,
    const OCI_Char   * purge_condition,
    OCI_Boolean        block,
    OCI_QueuePurgeMode delivery_mode
);

/**
 * @brief
 * Migrate a queue table from one version to another
 *
 * @param con             - Connection handle
 * @param queue_table     - Queue table name
 * @param compatible      - Database version with which the queue table has to migrate
 *
 * @note
 * Possible values for parameter 'compatible':
 * - "8.0", "8.1", "10.0"
 *
 * @note
 * This call wraps the PL/SQL procedure DBMS_AQADM.MIGRATE_QUEUE_TABLE().
 * Refer to Oracle Streams - Advanced Queuing User's Guide for more details.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_QueueTableMigrate
(
    OCI_Connection * con,
    const OCI_Char * queue_table,
    const OCI_Char * compatible
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiSubscriptions Database Change notifications (DCN or CQN)
  * @{
  *
  * OCILIB supports the Oracle 10gR2 feature Database Change Notifications (DCN),
  * also named Continuous Query Notifications (CQN).
  *
  * This feature allows a client application to register notifications
  * when some changes are made in a database:
  * - Database status changes: startup and shutdown.
  * - Database object changes:
  *  - DDL changes: alter or drop actions.
  *  - DML changes: insert, delete, update actions.
  *
  * This feature can be really useful in applications that hold
  * a cache of data. Instead of refreshing data periodically by
  * connecting to the server, the application could only refresh
  * modified data when necessary or perform specific tasks depending on
  * the events. It saves application time, network traffic and can help
  * the design of the application logic.
  *
  * The database status change notification is also interesting to be
  * informed of instance startup / shutdown.
  *
  * Check Oracle documentation for more details about this feature.
  *
  * @note
  * No active database connection is required to receive the
  * notifications as they are handled by the Oracle client using a
  * dedicated socket connection to the server.
  *
  * @par Database changes
  *
  * The client application can be notified of any database status
  * change (single DB or multiple DB in a RAC environment).
  *
  * @par Object changes
  *
  * The notifications of object changes are based on the registration
  * of a query ('select' SQL statement).
  *
  * Oracle server will notify of any changes of any object that is
  * part of the statement result set.
  *
  * Registering a statement will notify about any changes on its
  * result set rows performed after the registration of the query.
  *
  * The query can be a simple 'select * from table' or a complex
  * query involving many tables and/or criteria in the where clause.
  *
  * For object changes, the notification can be at:
  *  - Object level: only the object name (schema + object) is given.
  *  - Row level: same as object level + RowID of the altered row.
  *
  * @warning
  * Trying to use this feature with a client/server version < 10gR2 will raise an error.
  *
  * @par Example
  * @include notification.c
  *
 */

/**
   * @brief
   * Register a notification against the given database
   *
   * @param con      - Connection handle
   * @param name     - Notification name
   * @param type     - Subscription type
   * @param handler  - User handler callback
   * @param ctx      - User context pointer passed back to the handler (optional)
   * @param mode     - Subscription registration mode
   * @param timeout  - Notification timeout
   *
   * @note
   * Parameter 'type' can be one of the following values:
   *
   * - OCI_CNT_OBJECTS   : request for changes at object (e.g. tables) level (DDL / DML).
   * - OCI_CNT_ROWS      : request for changes at row level (DML).
   * - OCI_CNT_DATABASES : request for changes at database level (startup, shutdown).
   * - OCI_CNT_ALL       : request for all changes.
   *
   * @note
   * Parameter 'mode' can be one of the following values:
   *
   * - OCI_SRM_DEFAULT             : server initiates the notification listener connection.
   * - OCI_SRM_SECURE_NOTIFICATION : client initiates the notification listener connection
   *                                 (Oracle client 12c and above only).
   *
   * @warning
   * Oracle client bug (not an OCILIB bug): the mode
   * OCI_SRM_SECURE_NOTIFICATION currently fails inside the Oracle client
   * itself when the library is built in OCI_CHARSET_WIDE mode (wide
   * builds). MBCS builds work correctly. Verified with Oracle 23ai; a future
   * Oracle client release may fix this.
   *
   * @warning
   * With OCI_SRM_SECURE_NOTIFICATION, the notification callback address and
   * port must NOT be configured on the environment handle (see
   * OCI_EnvironmentSetSubscriptionAddress() and
   * OCI_EnvironmentSetSubscriptionPort()): the Oracle client rejects the
   * registration with ORA-24912 in that case.
   *
   * @note
   * Parameter 'timeout' is optional (use value 0 as optional value).
   *
   * @note
   * OCI_ENV_EVENTS flag must be passed to OCI_EnvironmentCreate() to be able to use
   * subscriptions.
   *
   * @warning Port usage:
   * All notifications use the same port.
   * The port can be configured before any subscription is registered by calling
   * OCI_EnvironmentSetSubscriptionPort(). If not configured, the Oracle client determines
   * the port automatically and it can be retrieved with OCI_EnvironmentGetSubscriptionPort()
   * or OCI_SubscriptionGetPort().
   *
   * @note
   * Requires Oracle Client 10gR2 or above.
   *
   * @note
   * Subscription handles are automatically managed by the library.
   *
   * @return
   * The Subscription handle on success, or NULL on failure.
   *
   * Ownership: owned — release the returned subscription handle with OCI_SubscriptionFree().
    */

OCI_SYM_PUBLIC OCI_Subscription* OCI_API OCI_SubscriptionCreate
(
    OCI_Connection     * con,
    const OCI_Char     * name,
    OCI_SubscriptionType type,
    OCI_NotifyHandler    handler,
    void                *ctx,
    OCI_SubscriptionMode mode,
    OCI_UInt32           timeout
);

/**
 * @brief
 * Free a subscription handle and unregister the associated notification
 *
 * @param sub - Subscription handle
 *
 * @note
 * OCI_EnvironmentFree() will automatically unregister any registered subscriptions.
 *
 * @note
 * If the database connection passed to OCI_SubscriptionCreate()
 * has been closed by the time that the application calls
 * OCI_SubscriptionFree(), the library internally reconnects
 * to the given database, performs the unregistration and then disconnects.
 *
 * @note
 * OCI_ENV_EVENTS flag must be passed to OCI_EnvironmentCreate() to be able to use
 * subscriptions.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SubscriptionFree
(
    OCI_Subscription* sub
);

/**
 * @brief
 * Add a statement to the notification to monitor
 *
 * @param sub  - Subscription handle
 * @param stmt - Statement handle
 *
 * @note
 * The given statement must be prepared but not executed before being passed to this function.
 * OCI_SubscriptionAddStatement() executes the statement and registers it for notifications.
 *
 * @note
 * OCI_ENV_EVENTS flag must be passed to OCI_EnvironmentCreate() to be able to use
 * subscriptions.
 *
 * @note
 * The given statement must hold a 'SELECT' SQL statement.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SubscriptionAddStatement
(
    OCI_Subscription* sub,
    OCI_Statement   * stmt
);

/**
 * @brief
 * Return the name of the given registered subscription
 *
 * @param sub - Subscription handle
 *
 * @note
 * OCI_ENV_EVENTS flag must be passed to OCI_EnvironmentCreate() to be able to use
 * subscriptions.
 *
 * @return
 * The subscription name, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Subscription handle. Do not free or modify it.
 * It remains valid until OCI_SubscriptionFree() is called (which frees the subscription).
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_SubscriptionGetName
(
    OCI_Subscription* sub
);

/**
 * @brief
 * Return the timeout of the given registered subscription
 *
 * @param sub - Subscription handle
 *
 * @note
 * OCI_ENV_EVENTS flag must be passed to OCI_EnvironmentCreate() to be able to use
 * subscriptions.
 *
 * @return
 * The timeout value in seconds, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_SubscriptionGetTimeout
(
    OCI_Subscription* sub
);

/**
 * @brief
 * Return the connection handle associated with a subscription handle
 *
 * @param sub - Subscription handle
 *
 * @note
 * It may return a NULL handle if the connection used in OCI_SubscriptionCreate() has been closed.
 *
 * @return
 * The connection handle, or NULL if not available.
 *
 * Ownership: borrowed — the returned handle belongs to its parent or owner object; do not free it. It remains valid only while that owner is alive.
 */

OCI_SYM_PUBLIC OCI_Connection* OCI_API OCI_SubscriptionGetConnection
(
    OCI_Subscription* sub
);

/**
 * @brief
 * Return the type of event reported by a notification
 *
 * @param event - Event handle
 *
 * @note
 * The returned value can be one of the following values:
 *
 * - OCI_ENT_STARTUP        : a database has been started up.
 * - OCI_ENT_SHUTDOWN       : a database has been shut down.
 * - OCI_ENT_SHUTDOWN_ANY   : a database has been shut down (RAC).
 * - OCI_ENT_DROP_DATABASE  : a database has been dropped.
 * - OCI_ENT_DEREGISTER     : the notification has timed out.
 * - OCI_ENT_OBJECT_CHANGED : a database object has been modified.
 *
 * @note
 * OCI_EventGetDatabase() returns the affected database.
 *
 * @note
 * OCI_ENV_EVENTS flag must be passed to OCI_EnvironmentCreate() to be able to use
 * subscriptions.
 *
 * @note
 * OCI_EventGetObject() returns the affected object
 * ('schema_name'.'object_name').
 *
 * @return
 * The event type value.
 *
 */

OCI_SYM_PUBLIC OCI_EventType OCI_API OCI_EventGetType
(
    OCI_Event* event
);

/**
 * @brief
 * Return the type of operation reported by a notification
 *
 * @param event - Event handle
 *
 * @note
 * This call is only valid when OCI_EventGetType() reports the
 * event type OCI_ENT_OBJECT_CHANGED.
 *
 * @note
 * The returned value can be one of the following values:
 *
 * - OCI_ONT_INSERT  : an insert has been performed.
 * - OCI_ONT_UPDATE  : an update has been performed.
 * - OCI_ONT_DELETE  : a delete has been performed.
 * - OCI_ONT_ALTER   : an alter has been performed.
 * - OCI_ONT_DROP    : a drop has been performed.
 * - OCI_ONT_GENERIC : generic undefined action.
 *
 * @note
 * OCI_EventGetDatabase() returns the affected database.
 *
 * @note
 * OCI_EventGetObject() returns the affected object ('schema_name'.'object_name').
 *
 * @note
 * OCI_ENV_EVENTS flag must be passed to OCI_EnvironmentCreate() to be able to use
 * subscriptions.
 *
 * @note
 * If OCI_CNT_ROWS is passed to OCI_SubscriptionCreate(),
 * the rowid of the altered row can be retrieved with OCI_EventGetRowid().
 *
 * @return
 * The operation type value.
 *
 */

OCI_SYM_PUBLIC OCI_EventOperation OCI_API OCI_EventGetOperation
(
    OCI_Event* event
);

/**
 * @brief
 * Return the name of the database that generated the event
 *
 * @param event - Event handle
 *
 * @note
 * OCI_ENV_EVENTS flag must be passed to OCI_EnvironmentCreate() to be able to use
 * subscriptions.
 *
 * @warning
 * When using Oracle pluggable databases (PDBs), OCI_EventGetDatabase() returns
 * the container database name and NOT the pluggable database name (Oracle limitation).
 *
 * @return
 * The database name, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Event handle. Do not free or modify it.
 * It remains valid until the notification callback returns (the event is only valid during the callback).
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_EventGetDatabase
(
    OCI_Event* event
);

/**
 * @brief
 * Return the name of the object that generated the event
 *
 * @param event - Event handle
 *
 * @note
 * OCI_ENV_EVENTS flag must be passed to OCI_EnvironmentCreate() to be able to use
 * subscriptions.
 *
 * @return
 * The object name, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Event handle. Do not free or modify it.
 * It remains valid until the notification callback returns (the event is only valid during the callback).
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_EventGetObject
(
    OCI_Event* event
);

/**
 * @brief
 * Return the rowid of the altered database object row
 *
 * @param event - Event handle
 *
 * @note
 * OCI_ENV_EVENTS flag must be passed to OCI_EnvironmentCreate() to be able to use
 * subscriptions.
 *
 * @return
 * The rowid string, or NULL on failure.
 *
 * @par Returned string lifetime
 * Ownership: borrowed — the returned pointer belongs to the OCI_Event handle. Do not free or modify it.
 * It remains valid until the notification callback returns (the event is only valid during the callback).
 *
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_EventGetRowid
(
    OCI_Event* event
);

/**
 * @brief
 * Return the subscription handle that generated this event
 *
 * @param event - Event handle
 *
 * @note
 * OCI_ENV_EVENTS flag must be passed to OCI_EnvironmentCreate() to be able to use
 * subscriptions.
 *
 * @return
 * The subscription handle, or NULL on failure.
 *
 * Ownership: borrowed — the returned subscription handle is non-owning; do not free it through the event. It remains valid while the subscription owned by the application is alive.
 */

OCI_SYM_PUBLIC OCI_Subscription* OCI_API OCI_EventGetSubscription
(
    OCI_Event* event
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiInstancesManagement Remote Instance startup/shutdown
  * @{
  *
  * OCILIB supports Oracle 11g client features for manipulating remote Oracle instances.
  *
  * Oracle instances (on the same computer or on a remote server) can be:
  *
  * - Started with OCI_DatabaseStartup().
  * - Shut down with OCI_DatabaseShutdown().
  *
  * Several options are handled for these actions.
  *
  * @par Example
  * @include instance.c
  *
 */

/**
   * @brief
   * Start a database instance
   *
   * @param env - Environment handle
   * @param auth       - Authentication information handle
   * @param db         - Oracle Service Name
   * @param start_mode - Start mode
   * @param start_flag - Start flags
   * @param spfile     - Client-side spfile to start up the database (optional)
   *
   * @warning
   * The authentication information handle must belong to the given environment and
   * carry one of the following session modes (see OCI_AuthInfoSetSessionMode()):
   * - OCI_SESSION_SYSDBA  | OCI_SESSION_PRELIM_AUTH
   * - OCI_SESSION_SYSOPER | OCI_SESSION_PRELIM_AUTH
   *
   * Preliminary authentication must be supplied explicitly. OCILIB internally
   * normalizes it for the phases where Oracle does not use it.
   * Proxy authentication, sharding keys and token authentication material are
   * not supported for database administration.
   *
   * @note
   * External credentials are supported when the authentication information handle
   * carries no user/password credentials.
   * If the param 'db' is NULL then a connection to the default local DB is done.
   *
   * Possible (combined) values for parameter start_mode:
   * - OCI_DB_SPM_START : start the instance.
   * - OCI_DB_SPM_MOUNT : mount the instance.
   * - OCI_DB_SPM_OPEN  : open the instance.
   * - OCI_DB_SPM_FULL  : start, mount and open the instance.
   *
   * Possible (combined) values for parameter start_flag:
   * - OCI_DB_SPF_DEFAULT  : default startup.
   * - OCI_DB_SPF_FORCE    : shuts down a running instance (if needed) using
   *                         ABORT command and starts a new instance.
   * - OCI_DB_SPF_RESTRICT : allows database access only to users with both
   *                         CREATE SESSION and RESTRICTED SESSION privileges.
   *
   * @note
   * If the client-side spfile is not provided, the database is started with its server-side spfile.
   *
   * @return
   * TRUE on success, otherwise FALSE.
   *
    */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DatabaseStartup
(
    OCI_Environment      *env,
    OCI_AuthInfo         *auth,
    const OCI_Char       *db,
    OCI_DatabaseStartMode start_mode,
    OCI_DatabaseStartFlag start_flag,
    const OCI_Char       *spfile
);

/**
 * @brief
 * Shutdown a database instance
 *
 * @param env - Environment handle
 * @param auth       - Authentication information handle
 * @param db         - Oracle Service Name
 * @param shut_mode  - Shutdown mode
 * @param shut_flag  - Shutdown flag
 *
 * @warning
 * The authentication information handle must belong to the given environment and
 * carry one of the following session modes (see OCI_AuthInfoSetSessionMode()):
 * - OCI_SESSION_SYSDBA  | OCI_SESSION_PRELIM_AUTH
 * - OCI_SESSION_SYSOPER | OCI_SESSION_PRELIM_AUTH
 *
 * Preliminary authentication must be supplied explicitly for uniformity with
 * OCI_DatabaseStartup(), allowing the same authentication information handle to
 * be used for both operations. OCILIB internally masks it out because Oracle
 * requires a regular active privileged session for shutdown.
 * Proxy authentication, sharding keys and token authentication material are
 * not supported for database administration.
 *
 * @note
 * External credentials are supported when the authentication information handle
 * carries no user/password credentials.
 * If the param 'db' is NULL then a connection to the default local DB is done.
 *
 * Possible (combined) values for parameter shut_mode:
 * - OCI_DB_SDM_SHUTDOWN : shutdown the instance.
 * - OCI_DB_SDM_CLOSE    : close the instance.
 * - OCI_DB_SDM_DISMOUNT : dismount the instance.
 * - OCI_DB_SDM_FULL     : shutdown, close and dismount the instance.
 *
 * Possible (exclusive) values for parameter shut_flag (from Oracle documentation):
 * - OCI_DB_SDF_DEFAULT     :
 *   - Further connects are prohibited.
 *   - Waits for users to disconnect from the database.
 * - OCI_DB_SDF_TRANS       :
 *   - Further connects are prohibited.
 *   - No new transactions are allowed.
 *   - Waits for active transactions to complete.
 * - OCI_DB_SDF_TRANS_LOCAL :
 *   - Further connects are prohibited.
 *   - No new transactions are allowed.
 *   - Waits only for local transactions to complete.
 * - OCI_DB_SDF_IMMEDIATE   :
 *   - Does not wait for current calls to complete or users to disconnect from the database.
 *   - All uncommitted transactions are terminated and rolled back.
 * - OCI_DB_SDF_ABORT       :
 *   - Does not wait for current calls to complete or users to disconnect from the database.
 *   - All uncommitted transactions are terminated and are not rolled back.
 *   - This is the fastest possible way to shut down the database, but the next
 *     database startup may require instance recovery.
 *   - Therefore, this option should be used only in unusual circumstances.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DatabaseShutdown
(
    OCI_Environment         *env,
    OCI_AuthInfo            *auth,
    const OCI_Char          *db,
    OCI_DatabaseShutdownMode shut_mode,
    OCI_DatabaseShutdownFlag shut_flag
);

/**
 * @brief
 * Change the password of a user on the given database
 *
 * @param auth    - Authentication information handle carrying the user name and current password
 * @param db      - Oracle Service Name
 * @param new_pwd - New Oracle user password
 *
 * @note
 * This function does not require an active connection; it connects internally
 * to perform the password change (works with expired passwords).
 * It replaces the v4 OCI_SetUserPassword() / OCI_EnvironmentSetUserPassword().
 *
 * @note
 * The authentication information handle must carry user/password credentials
 * (see OCI_AuthInfoSetCredentials()).
 * Its retained password is not updated: call OCI_AuthInfoSetCredentials() with the new
 * password before reusing it to connect.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_DatabaseChangePassword
(
    OCI_AuthInfo   *auth,
    const OCI_Char *db,
    const OCI_Char *new_pwd
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiRawHandles Using OCI Handles directly
  * @{
  *
  * OCILIB conception was focused on a full but closed encapsulation of OCI.
  *
  * All OCI headers, data types, prototypes are imported internally
  * (linkage or runtime import).
  *
  * OCILIB public interface exposes only ISO C scalar types and OCILIB objects.
  *
  * OCI is a wide and rich API that can deal with hundreds of options.
  *
  * OCILIB tries to implement most of it. But, sometimes in really specific
  * contexts, it might be necessary to directly call OCI APIs in order to use
  * uncovered OCI functionalities or options.
  *
  * OCILIB proposes a set of functions to retrieve its internal OCI handles.
  *
  * @warning
  *
  * The OCILIB author strongly <b>advises</b> against the use of internal handles,
  * unless there is no other way to accomplish the task.
  *
  * @warning
  *
  * Using these handles for direct application calls to OCI might lead
  * to OCILIB instability or crash if handles are incorrectly used.
  *
 */

/**
   * @brief
   * Return the OCILIB Environment Handle (OCI_Environment *) of the given OCILIB object
   *
   * @param handle - Handle to any OCILIB object
   *
   * @return
   * The OCILIB Environment handle, or NULL on failure. For error handles, also NULL
   * once the environment the error belongs to has been destroyed: the environment
   * link of an error is severed at environment teardown, while its diagnostic
   * content (code, message, row) remains available through the OCI_ErrorGet*()
   * accessors.
   *
   * Ownership: borrowed — the returned environment handle is the owning root environment; do not free it through the child handle.
    */

OCI_SYM_PUBLIC OCI_Environment* OCI_API OCI_HandleGetEnvironment
(
    void* handle
);

/**
 * @}
 */

/**
  * @defgroup OcilibCApiDemoApplication OCILIB main demo application code
  * @{
  *
  * Portable Main demo application header
  * @include ocilib_demo.h
  *
  * Portable Main demo application source
  * @include ocilib_demo.c
  *
  * @}
 */

/**
 * @defgroup OcilibCApiSoda SODA for C (Simple Oracle Document Access)
 * @{
 *
 * Oracle SODA is a set of APIs that let you create and store collections of
 * documents (for example JSON documents) in Oracle Database and perform
 * create, retrieve, update, and delete (CRUD) operations on them without
 * writing SQL.
 *
 * @par SODA principles
 * - A <b>collection</b> (OCI_SodaCollection) is backed by a database table holding
 *   one document per row. Collections are created with OCI_SodaDatabaseCreateCollection()
 *   and opened with OCI_SodaDatabaseOpenCollection(); existing collections can be listed
 *   with OCI_SodaDatabaseGetCollections(). A collection's shape is described by an
 *   optional JSON metadata descriptor (key/content columns, versioning
 *   method, timestamps) passed at creation time and returned later by
 *   OCI_SodaCollectionGetMetadata(). The keyColumn "assignmentMethod" metadata
 *   field selects how document keys are generated: UUID (default), GUID,
 *   SEQUENCE, IDENTITY or CLIENT for client-assigned keys.
 * - A <b>document</b> (OCI_SodaDocument) bundles a key, content, media type,
 *   version and creation/last-modification timestamps. Documents are created
 *   standalone with OCI_SodaDocumentCreateFromText() or OCI_SodaDocumentCreateFromJson()
 *   (optionally with a client-assigned key) and inserted into a collection
 *   with OCI_SodaCollectionInsertDocument() which also refreshes the document components
 *   updated by the server on insert. Document components are read with
 *   OCI_SodaDocumentGetText(), OCI_SodaDocumentGetJson(), OCI_SodaDocumentGetKey(),
 *   OCI_SodaDocumentGetVersion(), OCI_SodaDocumentGetCreatedOn(),
 *   OCI_SodaDocumentGetLastModified() and OCI_SodaDocumentGetMediaType().
 * - <b>Operation options</b> (OCI_SodaOptions) carry a Query-By-Example
 *   filter (OCI_SodaOptionsSetFilter()), a single key
 *   (OCI_SodaOptionsSetKey()) or a key list (OCI_SodaOptionsSetKeys()), a
 *   version (OCI_SodaOptionsSetVersion()) and pagination
 *   (OCI_SodaOptionsSetSkip() / OCI_SodaOptionsSetLimit()) used by find,
 *   replace, remove and count operations.
 * - Reads produce cursors: OCI_SodaDocumentCursor iterates documents
 *   (OCI_SodaCollectionFind() / OCI_SodaDocumentCursorGetNext()) and OCI_SodaCollectionCursor
 *   iterates collections (OCI_SodaDatabaseGetCollections() / OCI_SodaCollectionCursorGetNext()).
 *
 * @note Requires Oracle client library 18.1+ and Oracle Database 18.1+.
 *       OCI_SodaCollectionTruncate() requires Oracle client 20.1+.
 *
 * @par Example
 * The OCILIB SODA usage example in demo/soda.c
 * @example soda.c
 *
 */

/**
 * @brief
 * Create a SODA database handle bound to a connection
 *
 * @param con - Connection handle
 *
 * @warning
 * SODA support has been introduced in Oracle 18.1.
 *
 * @return
 * The SODA database handle on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_SodaDatabase* OCI_API OCI_SodaDatabaseCreate
(
    OCI_Connection* con
);

/**
 * @brief
 * Free a SODA database handle
 *
 * @param sdb - SODA database handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaDatabaseFree
(
    OCI_SodaDatabase* sdb
);

/**
 * @brief
 * Return the connection associated with a SODA database handle
 *
 * @param sdb - SODA database handle
 *
 * @return
 * The connection handle on success, or NULL on failure.
 *
 * Ownership: borrowed — the returned handle belongs to its parent or owner object; do not free it. It remains valid only while that owner is alive.
 */

OCI_SYM_PUBLIC OCI_Connection* OCI_API OCI_SodaDatabaseGetConnection
(
    OCI_SodaDatabase* sdb
);

/**
 * @brief
 * Create a SODA collection
 *
 * @param sdb      - SODA database handle
 * @param name     - Collection name
 * @param metadata - Collection metadata descriptor (JSON), or NULL for defaults
 *
 * @return
 * The SODA collection handle on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_SodaCollection* OCI_API OCI_SodaDatabaseCreateCollection
(
    OCI_SodaDatabase * sdb,
    const OCI_Char   * name,
    const OCI_Char   * metadata
);

/**
 * @brief
 * Open an existing SODA collection
 *
 * @param sdb  - SODA database handle
 * @param name - Collection name
 *
 * @return
 * The SODA collection handle on success, or NULL if the collection does not
 * exist or on failure.
 *
 * Ownership: owned — release the returned collection handle with OCI_SodaCollectionFree().
 */

OCI_SYM_PUBLIC OCI_SodaCollection* OCI_API OCI_SodaDatabaseOpenCollection
(
    OCI_SodaDatabase * sdb,
    const OCI_Char   * name
);

/**
 * @brief
 * Return a cursor over the SODA collections in the current schema
 *
 * @param sdb       - SODA database handle
 * @param startName - Starting collection name for the cursor, or NULL to start
 *                    from the first collection
 *
 * @return
 * The SODA collection cursor handle on success, or NULL on failure.
 *
 * Ownership: owned — release the returned cursor handle with OCI_SodaCollectionCursorFree().
 */

OCI_SYM_PUBLIC OCI_SodaCollectionCursor* OCI_API OCI_SodaDatabaseGetCollections
(
    OCI_SodaDatabase * sdb,
    const OCI_Char   * startName
);

/**
 * @brief
 * List the names of all SODA collections in the database
 *
 * @param sdb   - SODA database handle
 *
 * @return
 * A string list handle holding the collection names on success, NULL on failure.
 * Ownership: owned — release with OCI_StringListFree().
 *
 */

OCI_SYM_PUBLIC OCI_StringList* OCI_API OCI_SodaDatabaseGetCollectionNames
(
    OCI_SodaDatabase * sdb
);

/**
 * @brief
 * Create a SODA document from raw text
 *
 * @param sdb         - SODA database handle
 * @param content     - Document content text
 * @param contentSize - Length of the content text in bytes (0 = length
 *                      computed internally for a NUL-terminated string as
 *                      ostrlen(content) * sizeof(OCI_Char))
 * @param key         - Document key, or NULL to let the server assign it
 *
 * @return
 * The SODA document handle on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_SodaDocument* OCI_API OCI_SodaDocumentCreateFromText
(
    OCI_SodaDatabase * sdb,
    const OCI_Char   * content,
    OCI_UInt32         contentSize,
    const OCI_Char   * key
);

/**
 * @brief
 * Create a SODA document from an OCI JSON descriptor
 *
 * @param sdb   - SODA database handle
 * @param json  - OCI JSON handle whose contents are cloned into the document
 * @param key   - Document key, or NULL to let the server assign it
 *
 * @warning
 * Requires an Oracle client 23.4 or higher.
 *
 * @return
 * The SODA document handle on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_SodaDocument* OCI_API OCI_SodaDocumentCreateFromJson
(
    OCI_SodaDatabase * sdb,
    OCI_Json         * json,
    const OCI_Char   * key
);

/**
 * @brief
 * Free a SODA document handle
 *
 * @param doc - SODA document handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaDocumentFree
(
    OCI_SodaDocument* doc
);

/**
 * @brief
 * Return the collection name
 *
 * @param coll - SODA collection handle
 *
 * @return
 * The collection name on success, or NULL on failure.
 *
 * Ownership: borrowed — the returned string belongs to the collection; do not free or modify it. It remains valid until the collection is freed.
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_SodaCollectionGetName
(
    OCI_SodaCollection* coll
);

/**
 * @brief
 * Return the collection metadata descriptor (JSON)
 *
 * @param coll - SODA collection handle
 *
 * @return
 * The metadata descriptor on success, or NULL on failure.
 *
 * Ownership: borrowed — the returned string belongs to the collection; do not free or modify it. It remains valid until the collection is freed.
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_SodaCollectionGetMetadata
(
    OCI_SodaCollection* coll
);

/**
 * @brief
 * Return the connection associated with a SODA collection
 *
 * @param coll - SODA collection handle
 *
 * @return
 * The connection handle on success, or NULL on failure.
 *
 * Ownership: borrowed — the returned handle belongs to its parent or owner object; do not free it. It remains valid only while that owner is alive.
 */

OCI_SYM_PUBLIC OCI_Connection* OCI_API OCI_SodaCollectionGetConnection
(
    OCI_SodaCollection* coll
);

/**
 * @brief
 * Check whether a SODA collection is mapped to an existing table
 *
 * @param coll - SODA collection handle
 *
 * @warning
 * Requires an Oracle client 23.4 or higher.
 *
 * @return
 * TRUE if the collection is mapped, FALSE otherwise.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaCollectionIsMapped
(
    OCI_SodaCollection* coll
);

/**
 * @brief
 * Drop a SODA collection
 *
 * @param coll - SODA collection handle
 *
 * @warning
 * OCISodaCollDrop() does not implicitly commit. Any pending uncommitted
 * changes to the collection must be committed (OCI_ConnectionCommit()) or rolled back
 * (OCI_ConnectionRollback()) before dropping it, otherwise the drop fails with
 * ORA-40626.
 *
 * @return
 * TRUE if the collection was dropped, FALSE otherwise.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaCollectionDrop
(
    OCI_SodaCollection * coll
);

/**
 * @brief
 * Truncate a SODA collection (delete all documents)
 *
 * @param coll - SODA collection handle
 *
 * @warning
 * Requires an Oracle client 20.1 or higher.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaCollectionTruncate
(
    OCI_SodaCollection * coll
);

/**
 * @brief
 * Free a SODA collection handle
 *
 * @param coll - SODA collection handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaCollectionFree
(
    OCI_SodaCollection* coll
);

/**
 * @brief
 * Return the document key
 *
 * @param doc - SODA document handle
 *
 * @return
 * The document key on success, or NULL on failure.
 *
 * @note
 * NULL means either that the read failed or that no key is assigned — a document
 * created without an explicit key has none until it is inserted (or otherwise
 * written) into a collection. Use OCI_GetLastError() to disambiguate: a failed
 * read records an error, an absent key does not. Do not pass the result unchecked
 * to APIs that require non-NULL strings (e.g. printf with %s).
 *
 * Ownership: borrowed — the returned string belongs to the document; do not free or modify it. It remains valid until the document is freed or its metadata/content is refreshed.
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_SodaDocumentGetKey
(
    OCI_SodaDocument* doc
);

/**
 * @brief
 * Return the document version
 *
 * @param doc - SODA document handle
 *
 * @return
 * The document version on success, or NULL on failure.
 *
 * @note
 * NULL means either that the read failed or that the metadata is absent: versions
 * are only maintained when the collection metadata declares a versionColumn, and
 * are not populated at all before the document is written. Use OCI_GetLastError()
 * to disambiguate: a failed read records an error, an absent value does not.
 * Do not pass the result unchecked to APIs that require non-NULL strings
 * (e.g. printf with %s).
 *
 * Ownership: borrowed — the returned string belongs to the document; do not free or modify it. It remains valid until the document is freed or its metadata/content is refreshed.
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_SodaDocumentGetVersion
(
    OCI_SodaDocument* doc
);

/**
 * @brief
 * Return the document creation timestamp
 *
 * @param doc - SODA document handle
 *
 * @return
 * The creation timestamp on success, or NULL on failure.
 *
 * @note
 * NULL means either that the read failed or that the metadata is absent: creation
 * timestamps are only maintained when the collection metadata declares a
 * creationTimeColumn, and are not populated at all before the document is written.
 * Use OCI_GetLastError() to disambiguate: a failed read records an error, an
 * absent value does not. Do not pass the result unchecked to APIs that require
 * non-NULL strings (e.g. printf with %s).
 *
 * Ownership: borrowed — the returned string belongs to the document; do not free or modify it. It remains valid until the document is freed or its metadata/content is refreshed.
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_SodaDocumentGetCreatedOn
(
    OCI_SodaDocument* doc
);

/**
 * @brief
 * Return the document last modification timestamp
 *
 * @param doc - SODA document handle
 *
 * @return
 * The last modification timestamp on success, or NULL on failure.
 *
 * @note
 * NULL means either that the read failed or that the metadata is absent: last
 * modification timestamps are only maintained when the collection metadata
 * declares a lastModifiedColumn, and are not populated at all before the document
 * is written. Use OCI_GetLastError() to disambiguate: a failed read records an
 * error, an absent value does not. Do not pass the result unchecked to APIs that
 * require non-NULL strings (e.g. printf with %s).
 *
 * Ownership: borrowed — the returned string belongs to the document; do not free or modify it. It remains valid until the document is freed or its metadata/content is refreshed.
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_SodaDocumentGetLastModified
(
    OCI_SodaDocument* doc
);

/**
 * @brief
 * Return the document media type
 *
 * @param doc - SODA document handle
 *
 * @return
 * The media type on success, or NULL on failure.
 *
 * @note
 * NULL means either that the read failed or that the document carries no explicit
 * media type (such documents are JSON documents — see OCI_SodaDocumentIsJson()).
 * Use OCI_GetLastError() to disambiguate: a failed read records an error, an
 * absent value does not. Do not pass the result unchecked to APIs that require
 * non-NULL strings (e.g. printf with %s).
 *
 * Ownership: borrowed — the returned string belongs to the document; do not free or modify it. It remains valid until the document is freed or its metadata/content is refreshed.
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_SodaDocumentGetMediaType
(
    OCI_SodaDocument* doc
);

/**
 * @brief
 * Check if a SODA document is a JSON document
 *
 * @param doc - SODA document handle
 *
 * @note
 * Documents without an explicit media type are JSON documents (JSON is the
 * SODA default). Otherwise the document is considered JSON if its media
 * type is "application/json".
 *
 * @return
 * TRUE if the document is a JSON document, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaDocumentGetIsJson
(
    OCI_SodaDocument* doc
);

/**
 * @brief
 * Return the document content converted to an OCI_Char string
 *
 * @param doc - SODA document handle
 *
 * @return
 * The document text content on success, or NULL on failure.
 *
 * Ownership: borrowed — the returned string belongs to the document; do not free or modify it. It remains valid until the document is freed or its metadata/content is refreshed.
 */

OCI_SYM_PUBLIC const OCI_Char* OCI_API OCI_SodaDocumentGetText
(
    OCI_SodaDocument* doc
);

/**
 * @brief
 * Return the document content as an OCI_Json descriptor
 *
 * @param doc - SODA document handle
 *
 * @warning
 * Requires an Oracle client 23.4 or higher.
 *
 * @note
 * Ownership: borrowed — the returned OCI_Json handle belongs to the document;
 * do not free it.
 * It remains valid until the document is freed or updated by an insert or
 * replace operation.
 *
 * @return
 * The document JSON content on success, or NULL on failure.
 *
 */

OCI_SYM_PUBLIC OCI_Json* OCI_API OCI_SodaDocumentGetJson
(
    OCI_SodaDocument* doc
);

/**
 * @brief
 * Create a SODA operation options handle
 *
 * @param sdb - SODA database handle
 *
 * @return
 * The SODA options handle on success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with the matching
 * OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_SodaOptions* OCI_API OCI_SodaOptionsCreate
(
    OCI_SodaDatabase* sdb
);

/**
 * @brief
 * Free a SODA operation options handle
 *
 * @param options - SODA options handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaOptionsFree
(
    OCI_SodaOptions* options
);

/**
 * @brief
 * Set the single document key on a SODA options handle
 *
 * @param options - SODA options handle
 * @param key     - Document key
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaOptionsSetKey
(
    OCI_SodaOptions * options,
    const OCI_Char  * key
);

/**
 * @brief
 * Set multiple document keys on a SODA options handle
 *
 * @param options - SODA options handle
 * @param keys    - Array of document keys (may be NULL when count is zero)
 * @param count   - Number of keys in the array; zero clears the key list
 *
 * @warning
 * Requires an Oracle client 18.3 or higher.
 *
 * @note
 * Setting a key list overrides a previously set single key, and setting a
 * single key overrides a previously set key list. Key lists are passed to the
 * Oracle client in a single operation; document lookup, counting and removal
 * with a key list are performed server-side in one round trip.
 *
 * @note
 * Oracle does not support replace operations with a key list: replace
 * operations require a single key.
 *
 * @warning
 * Known Oracle client defect: the underlying OCI call OCISodaOperKeysSet()
 * crashes inside the Oracle client library when the OCI environment is UTF-16
 * (wide/Unicode builds of OCILIB), on all tested client versions (21c to
 * 23ai). Oracle's own drivers never hit it because they only run UTF-8
 * client environments. As a consequence, multi-key operations are effectively
 * unavailable in wide builds of OCILIB; use single-key operations instead.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaOptionsSetKeys
(
    OCI_SodaOptions * options,
    const OCI_Char ** keys,
    OCI_UInt32        count
);

/**
 * @brief
 * Set the document version on a SODA options handle
 *
 * @param options - SODA options handle
 * @param version - Document version
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaOptionsSetVersion
(
    OCI_SodaOptions * options,
    const OCI_Char  * version
);

/**
 * @brief
 * Set the query-by-example filter on a SODA options handle
 *
 * @param options    - SODA options handle
 * @param filterSpec - Filter specification (JSON), or NULL to clear
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaOptionsSetFilter
(
    OCI_SodaOptions * options,
    const OCI_Char  * filterSpec
);

/**
 * @brief
 * Set the number of documents to skip on a SODA options handle
 *
 * @param options - SODA options handle
 * @param count   - Number of documents to skip
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaOptionsSetSkip
(
    OCI_SodaOptions * options,
    OCI_UInt32        count
);

/**
 * @brief
 * Set the maximum number of documents to return on a SODA options handle
 *
 * @param options - SODA options handle
 * @param count   - Maximum number of documents
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaOptionsSetLimit
(
    OCI_SodaOptions * options,
    OCI_UInt32        count
);

/**
 * @brief
 * Set the fetch array size of a SODA find operation
 *
 * @param options - SODA options handle
 * @param count   - Maximum number of documents to retrieve per server
 *                  round-trip when iterating a find result cursor
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaOptionsSetFetchArraySize
(
    OCI_SodaOptions * options,
    OCI_UInt32        count
);

/**
 * @brief
 * Set a SQL hint for a SODA operation
 *
 * @param options - SODA options handle
 * @param hint    - SQL hint text (without the comment delimiters)
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaOptionsSetHint
(
    OCI_SodaOptions * options,
    const OCI_Char  * hint
);

/**
 * @brief
 * Set pessimistic locking for a SODA operation
 *
 * @param options - SODA options handle
 * @param lock    - TRUE to lock the selected documents for update
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaOptionsSetLock
(
    OCI_SodaOptions * options,
    OCI_Boolean       lock
);

/**
 * @brief
 * Return the next collection of a SODA collection cursor
 *
 * @param cursor - SODA collection cursor handle
 *
 * @return
 * The SODA collection handle on success, or NULL when there is no more
 * collection or on failure.
 *
 * Ownership: owned — release each returned collection handle with OCI_SodaCollectionFree().
 */

OCI_SYM_PUBLIC OCI_SodaCollection* OCI_API OCI_SodaCollectionCursorGetNext
(
    OCI_SodaCollectionCursor* cursor
);

/**
 * @brief
 * Free a SODA collection cursor handle
 *
 * @param cursor - SODA collection cursor handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaCollectionCursorFree
(
    OCI_SodaCollectionCursor* cursor
);

/**
 * @brief
 * Return the next document of a SODA document cursor
 *
 * @param cursor - SODA document cursor handle
 *
 * @return
 * The SODA document handle on success, or NULL when there is no more
 * document or on failure.
 *
 * Ownership: owned — release each returned document handle with OCI_SodaDocumentFree().
 */

OCI_SYM_PUBLIC OCI_SodaDocument* OCI_API OCI_SodaDocumentCursorGetNext
(
    OCI_SodaDocumentCursor * cursor
);

/**
 * @brief
 * Free a SODA document cursor handle
 *
 * @param cursor - SODA document cursor handle
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaDocumentCursorFree
(
    OCI_SodaDocumentCursor* cursor
);

/**
 * @brief
 * Insert a document into a SODA collection
 *
 * @param coll - SODA collection handle
 * @param doc  - SODA document handle
 *
 * @note
 * On success, the document handle is refreshed with the attributes assigned
 * by the server (key, version, creation and last-modification timestamps),
 * which can then be read with OCI_SodaDocumentGetKey(), OCI_SodaDocumentGetVersion(),
 * OCI_SodaDocumentGetCreatedOn() and OCI_SodaDocumentGetLastModified().
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaCollectionInsertDocument
(
    OCI_SodaCollection * coll,
    OCI_SodaDocument   * doc
);

/**
 * @brief
 * Find documents in a SODA collection
 *
 * @param coll    - SODA collection handle
 * @param options - SODA options handle (may be NULL)
 *
 * @return
 * The SODA document cursor handle on success, or NULL on failure.
 *
 * Ownership: owned — release the returned document cursor with OCI_SodaDocumentCursorFree().
 */

OCI_SYM_PUBLIC OCI_SodaDocumentCursor* OCI_API OCI_SodaCollectionFind
(
    OCI_SodaCollection * coll,
    OCI_SodaOptions    * options
);

/**
 * @brief
 * Find one document in a SODA collection
 *
 * @param coll    - SODA collection handle
 * @param options - SODA options handle (may be NULL)
 *
 * @return
 * The SODA document handle on success, or NULL if no document matches or on
 * failure.
 *
 * Ownership: owned — release the returned document handle with OCI_SodaDocumentFree().
 */

OCI_SYM_PUBLIC OCI_SodaDocument* OCI_API OCI_SodaCollectionFindOne
(
    OCI_SodaCollection * coll,
    OCI_SodaOptions    * options
);

/**
 * @brief
 * Find one document by key in a SODA collection
 *
 * @param coll - SODA collection handle
 * @param key  - Document key
 *
 * @return
 * The SODA document handle on success, or NULL if the document does not
 * exist or on failure.
 *
 * Ownership: owned — release the returned document handle with OCI_SodaDocumentFree().
 */

OCI_SYM_PUBLIC OCI_SodaDocument* OCI_API OCI_SodaCollectionFindOneByKey
(
    OCI_SodaCollection * coll,
    const OCI_Char     * key
);

/**
 * @brief
 * Return the number of documents in a SODA collection
 *
 * @param coll    - SODA collection handle
 * @param options - SODA options handle (may be NULL)
 *
 * @return
 * The document count on success, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt64 OCI_API OCI_SodaCollectionDocumentCount
(
    OCI_SodaCollection * coll,
    OCI_SodaOptions    * options
);

/**
 * @brief
 * Return the number of documents matching a filter in a SODA collection
 *
 * @param coll       - SODA collection handle
 * @param filterSpec - Filter specification (JSON)
 *
 * @return
 * The document count on success, or 0 on failure.
 *
 */

OCI_SYM_PUBLIC OCI_UInt64 OCI_API OCI_SodaCollectionDocumentCountWithFilter
(
    OCI_SodaCollection * coll,
    const OCI_Char     * filterSpec
);

/**
 * @brief
 * Replace one document in a SODA collection
 *
 * @param coll    - SODA collection handle
 * @param options - SODA options handle identifying the document (key and/or
 *                  version)
 * @param doc     - SODA document handle with the new content
 * @param refresh - TRUE to refresh p doc in place with the server-assigned
 *                  attributes (key, version, timestamps) of the replaced
 *                  document; FALSE for a plain replace
 *
 * @return
 * TRUE if a document was replaced, FALSE otherwise.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaCollectionReplaceOne
(
    OCI_SodaCollection * coll,
    OCI_SodaOptions    * options,
    OCI_SodaDocument   * doc,
    OCI_Boolean          refresh
);

/**
 * @brief
 * Replace one document by key in a SODA collection
 *
 * @param coll    - SODA collection handle
 * @param key     - Document key
 * @param doc     - SODA document handle with the new content
 * @param refresh - TRUE to refresh p doc in place with the server-assigned
 *                  attributes (key, version, timestamps) of the replaced
 *                  document; FALSE for a plain replace
 *
 * @return
 * TRUE if the document was replaced, FALSE otherwise.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaCollectionReplaceOneByKey
(
    OCI_SodaCollection * coll,
    const OCI_Char     * key,
    OCI_SodaDocument   * doc,
    OCI_Boolean          refresh
);

/**
 * @brief
 * Remove documents from a SODA collection
 *
 * @param coll    - SODA collection handle
 * @param options - SODA options handle selecting the documents to remove
 *                  (may be NULL to remove all documents)
 * @param count   - Optional pointer that receives the number of removed
 *                  documents (may be NULL)
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaCollectionRemove
(
    OCI_SodaCollection * coll,
    OCI_SodaOptions    * options,
    OCI_UInt64         * count
);

/**
 * @brief
 * Remove one document by key from a SODA collection
 *
 * @param coll - SODA collection handle
 * @param key  - Document key
 *
 * @return
 * TRUE if the document was removed, FALSE otherwise.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaCollectionRemoveOneByKey
(
    OCI_SodaCollection * coll,
    const OCI_Char     * key
);

/**
 * @brief
 * Insert multiple documents into a SODA collection in a single request
 *
 * @param coll    - SODA collection handle
 * @param docs    - Array of SODA document handles to insert
 * @param count   - Number of documents in the array
 * @param refresh - TRUE to refresh each document in p docs in place with its
 *                  server-assigned attributes (key, version, timestamps);
 *                  FALSE for a plain insert
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaCollectionInsertMany
(
    OCI_SodaCollection * coll,
    OCI_SodaDocument  ** docs,
    OCI_UInt32           count,
    OCI_Boolean          refresh
);

/**
 * @brief
 * Create an index on a SODA collection
 *
 * @param coll      - SODA collection handle
 * @param indexSpec - JSON index specification
 *
 * @warning
 * Oracle client bug (not an OCILIB bug): the OCISodaIndexCreate() OCI call
 * fails inside the Oracle client itself when the library is built in
 * OCI_CHARSET_WIDE mode (wide builds) — ORA-40671 is returned. MBCS
 * builds work correctly. Verified with Oracle 23ai; a future Oracle client
 * release may fix this.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaCollectionCreateIndex
(
    OCI_SodaCollection * coll,
    const OCI_Char     * indexSpec
);

/**
 * @brief
 * Drop an index on a SODA collection
 *
 * @param coll - SODA collection handle
 * @param name - Index name
 *
 * @warning
 * Oracle client bug (not an OCILIB bug): the OCISodaIndexDrop() OCI call
 * fails inside the Oracle client itself when the library is built in
 * OCI_CHARSET_WIDE mode (wide builds) — it can even crash the process.
 * MBCS builds work correctly. Verified with Oracle 23ai; a future Oracle
 * client release may fix this.
 *
 * @return
 * TRUE if the index was dropped, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaCollectionDropIndex
(
    OCI_SodaCollection * coll,
    const OCI_Char     * name
);

/**
 * @brief
 * Return the JSON data guide of a SODA collection
 *
 * @param coll - SODA collection handle
 *
 * @note
 * A data guide must have been created on the collection (JSON search index
 * with data guide support). Ownership: owned — release the returned document
 * handle with OCI_SodaDocumentFree().
 *
 * @return
 * The SODA document handle containing the data guide on success, or NULL if
 * the collection has no data guide or on failure.
 *
 */

OCI_SYM_PUBLIC OCI_SodaDocument* OCI_API OCI_SodaCollectionGetDataGuide
(
    OCI_SodaCollection * coll
);

/**
 * @brief
 * List the index names defined on a SODA collection
 *
 * @param coll  - SODA collection handle
 *
 * @warning
 * Oracle client bug (not an OCILIB bug): the OCISodaIndexList() OCI call
 * fails inside the Oracle client itself when the library is built in
 * OCI_CHARSET_WIDE mode (wide builds) — OCI-22303 is returned. MBCS
 * builds work correctly. Verified with Oracle 23ai; a future Oracle client
 * release may fix this.
 *
 * @return
 * A string list handle holding the index names on success, NULL on failure.
 * Ownership: owned — release with OCI_StringListFree().
 *
 */

OCI_SYM_PUBLIC OCI_StringList* OCI_API OCI_SodaCollectionListIndexes
(
    OCI_SodaCollection * coll
);

/**
 * @brief
 * Save a document into a SODA collection (insert or replace by key)
 *
 * @param coll    - SODA collection handle
 * @param doc     - SODA document handle
 * @param refresh - TRUE to refresh \p doc in place with its server-assigned
 *                  attributes (key, version, timestamps) after the save;
 *                  FALSE for a plain save
 *
 * @note
 * If the document has a key already present in the collection, its content
 * is replaced; otherwise it is inserted.
 *
 * @return
 * TRUE on success, otherwise FALSE.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_SodaCollectionSave
(
    OCI_SodaCollection * coll,
    OCI_SodaDocument   * doc,
    OCI_Boolean          refresh
);

/**
 * @}
 */

/**
 * @defgroup OcilibCApiJson JSON
 * @ingroup OcilibCApi
 * @{
 *
 * @brief
 * SQL JSON datatype support
 *
 * @par Native JSON
 * These functions allow manipulating SQL JSON values using Oracle 21c+ native JSON
 * descriptors. They are gated by the client version and require OCI 21.1 or newer.
 *
 * @par JSON DOM manipulation
 * - OCI_JsonLoadText() and OCI_JsonLoadBinary() parse JSON text or OSON
 *   binary data into an OCI_Json document; OCI_JsonToText() and
 *   OCI_JsonToBinary() serialize it back. OCI_JsonCopy() deep-copies a
 *   document.
 * - OCI_JsonGetRoot() materializes the in-memory DOM tree of the document
 *   as an OCI_JsonNode: objects, arrays and scalars (string, number,
 *   boolean, binary, date, timestamp, interval, null). The node type is
 *   reported by OCI_JsonNodeGetType() and OCI_JsonNodeIsNull().
 * - Objects are navigated with OCI_JsonNodeGetFieldCount(),
 *   OCI_JsonNodeGetFieldByName(), OCI_JsonNodeGetFieldByIndex() and
 *   OCI_JsonNodeGetFieldName(); fields are added or replaced with
 *   OCI_JsonNodeSetField(). Arrays are navigated with
 *   OCI_JsonNodeGetItemCount() and OCI_JsonNodeGetItem(); items are added
 *   or replaced with OCI_JsonNodeAppendItem() and OCI_JsonNodeSetItem().
 * - Scalar nodes are created with the OCI_JsonNodeCreate*() family
 *   (OCI_JsonNodeCreateString(), OCI_JsonNodeCreateNumber(),
 *   OCI_JsonNodeCreateBoolean(), OCI_JsonNodeCreateBinary(),
 *   OCI_JsonNodeCreateDate(), OCI_JsonNodeCreateTimestamp(),
 *   OCI_JsonNodeCreateInterval(), OCI_JsonNodeCreateNull()) and read back
 *   with the OCI_JsonNodeGet*() accessors; existing nodes are updated with
 *   the OCI_JsonNodeSet*() setters.
 * - DOM mutation requires the document to be mutable: mutability is toggled
 *   with OCI_JsonSetMutable() and queried with OCI_JsonIsMutable(). An
 *   immutable fetched document must be cloned or made mutable before its
 *   tree can be edited.
 *
 * @par JSON DOM node ownership and lifetime
 * An OCI_JsonNode handle is a small wrapper around a DOM node; it is not the
 * DOM node itself. Every OCI_JsonNode handle returned by the API, including
 * the document root and nodes returned by navigation, is owned by the caller
 * and must be released exactly once with OCI_JsonNodeFree().
 *
 * A node created with an OCI_JsonNodeCreate*() function is initially
 * detached (an orphan). While it is detached, its wrapper owns the underlying
 * DOM node: freeing the wrapper destroys that node and its descendants. A
 * successful OCI_JsonSetRoot(), OCI_JsonNodeSetField(),
 * OCI_JsonNodeSetItem(), OCI_JsonNodeAppendItem() or
 * OCI_JsonNodeInsertItem() call attaches the same DOM node to the tree; it
 * does not deep-copy it. Once attached, the DOM structure owns the node and
 * freeing the wrapper releases only the wrapper. If the receiving container
 * is itself detached, the inserted node remains part of that detached subtree.
 * Inserted nodes must belong to the same document and must be detached when
 * inserted: only a node created with an OCI_JsonNodeCreate*() function (or
 * OCI_JsonNodeClone()) and not yet attached can be attached. Attaching a
 * node obtained by navigation (a document-owned node) fails with
 * OCI_ERR_JSON_NODE_NOT_OWNED; attaching a node into itself or its own
 * subtree fails with OCI_ERR_JSON_NODE_CYCLE. To place a copy of an existing
 * node at a new position, use OCI_JsonNodeClone() and attach the clone, or
 * OCI_JsonNodeCopy() when the target node handle is already held. The
 * document must outlive all node wrappers: OCI_JsonFree() destroys the DOM
 * and invalidates every wrapper obtained from it.
 *
 * Structural replacement and removal destroy the replaced or removed DOM
 * subtree. This includes replacing the root or an existing field/item,
 * removing fields/items, clearing a container, and scalar setters or
 * OCI_JsonNodeCopy() replacing the node they mutate. Because replacing a
 * detached node destroys it, such a replacement is only accepted through the
 * wrapper that owns it; the same call through a navigation alias fails with
 * OCI_ERR_JSON_NODE_NOT_OWNED. Freeing the wrapper of a
 * detached node likewise destroys its whole detached subtree. Every other
 * wrapper referring to the destroyed node or one of its descendants becomes
 * invalid and must not be used afterwards; unlike in earlier versions, such a
 * stale wrapper can always be safely freed with OCI_JsonNodeFree() - wrapper
 * destruction never queries the DOM. Keep node wrappers short-lived
 * regardless: using a stale wrapper is undefined behavior.
 *
 * @par Example
 * The OCILIB JSON/DOM usage example in demo/json.c
 * @example json.c
 *
 */

/**
 * @brief
 * Create a new empty JSON document
 *
 * @param con - Connection handle (or NULL for environment-owned JSON)
 *
 * @return New JSON document handle on success, NULL otherwise

 *
 * Ownership: owned — release the returned handle with the matching OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Json * OCI_API OCI_JsonCreate
(
    OCI_Connection *con
);

/**
 * @brief
 * Create an array of JSON document handles
 *
 * @param con    - Connection handle
 * @param nbelem - Number of elements
 *
 * @return Array of JSON document handles on success, NULL otherwise

 *
 * Ownership: owned — release the returned handle with the matching OCI_*Free() function when no longer needed.
 */

OCI_SYM_PUBLIC OCI_Json ** OCI_API OCI_JsonArrayCreate
(
    OCI_Connection *con,
    OCI_UInt32      nbelem
);

/**
 * @brief
 * Free a JSON document
 *
 * @param json - JSON document handle
 *
 * @note
 * Freeing the document destroys its DOM and invalidates every OCI_JsonNode
 * wrapper obtained from it. Release all node wrappers before freeing the
 * document.
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonFree
(
    OCI_Json *json
);

/**
 * @brief
 * Free an array of JSON document handles
 *
 * @param jsons - Array of JSON document handles
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonArrayFree
(
    OCI_Json **jsons
);

/**
 * @brief
 * Return the connection associated with a JSON document
 *
 * @param json - JSON document handle
 *
 * @return Connection handle, or NULL if environment-owned
 *
 * Ownership: borrowed — the returned connection handle belongs to the JSON
 * document hierarchy; do not free it.
 */

OCI_SYM_PUBLIC OCI_Connection * OCI_API OCI_JsonGetConnection
(
    OCI_Json *json
);

/**
 * @brief
 * Validate a JSON document instance against a JSON schema (23ai)
 *
 * @param json   - JSON document to validate
 * @param schema - JSON schema document
 * @param errors - out: error-report JSON doc (may be NULL); caller frees via OCI_JsonFree.
 *                 Filled with a report object whose "errors" array lists each
 *                 validation error (path, message, keyword)
 *
 * @note
 * Requires Oracle client 23ai+. Returns TRUE when the document validates
 * cleanly; FALSE when invalid (the errors report explains why).
 *
 */
OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonValidate
(
    OCI_Json  * json,
    OCI_Json  * schema,
    OCI_Json ** errors
);

/**
 * @brief
 * Load a JSON document from a text buffer
 *
 * @param json       - JSON document handle
 * @param text       - Text buffer
 * @param length     - Text length in characters
 * @param validation - Validation flags (see OCI_JTV_* values)
 * @param encoding   - Input text encoding (see OCI_JTE_* values)
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonLoadText
(
    OCI_Json          *json,
    const OCI_Char    *text,
    OCI_UInt32         length,
    OCI_JsonValidation validation,
    OCI_JsonEncoding   encoding
);

/**
 * @brief
 * Load a JSON document from an OSON binary buffer
 *
 * @param json   - JSON document handle
 * @param data   - Binary buffer
 * @param length - Buffer length in bytes
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonLoadBinary
(
    OCI_Json   *json,
    const void *data,
    OCI_UInt32  length
);

/**
 * @brief
 * Serialize a JSON document to text
 *
 * @param json   - JSON document handle
 * @param print  - Print flags (see OCI_JTP_* values)
 * @param buffer - Destination buffer (NULL to query the output length)
 * @param length - In: buffer capacity in characters, terminating NUL included
 *                 Out: number of characters written, or output length on query/failure, NUL excluded
 *
 * @note
 * Uses the unified text output convention: call it with a NULL buffer to get a length sufficient
 * to hold the output. The queried length is exact when it can be computed directly; otherwise it is
 * the smallest safe upper bound that can be determined without rendering the value.
 * If the buffer is too small, \p length receives the required length, the buffer is set to an
 * empty string and the call fails with OCI_ERR_BUFFER_TOO_SMALL.
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonToText
(
    OCI_Json     *json,
    OCI_JsonPrint print,
    OCI_Char     *buffer,
    OCI_Size     *length
);

/**
 * @brief
 * Serialize a JSON document to OSON binary
 *
 * @param json   - JSON document handle
 * @param buffer - Output buffer (can be NULL to request length)
 * @param length - In: buffer size, Out: number of bytes written
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonToBinary
(
    OCI_Json   *json,
    void       *buffer,
    OCI_UInt32 *length
);

/**
 * @brief
 * Copy a JSON document
 *
 * @param dest - Destination JSON document
 * @param src  - Source JSON document
 *
 * Copying is serialization-based: the source content is serialized to OSON
 * binary and loaded into the destination.
 *
 * A document created with OCI_JsonCreate() and never populated with content
 * is empty: it has no transferable content. Copying an empty source resets
 * the destination to the empty state when the destination owns its document
 * (created with OCI_JsonCreate() or OCI_JsonClone()). When the destination
 * does not own its document, emptiness cannot be transferred: the copy is a
 * no-op success if the destination already is empty and fails otherwise.
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonCopy
(
    OCI_Json *dest,
    OCI_Json *src
);

/**
 * @brief
 * Clone a JSON handle
 *
 * @param json - Json handle to clone
 *
 * @return
 * A new json handle holding an independent copy of the source value on
 * success, or NULL on failure.
 *
 * Ownership: owned — release the returned handle with OCI_JsonFree().

 * @note
 * The clone is created on the same connection as the source handle.
 * Cloning an empty document (created, never populated) yields a valid
 * empty clone.
 *
 */

OCI_SYM_PUBLIC OCI_Json* OCI_API OCI_JsonClone
(
    OCI_Json *json
);

/**
 * @brief
 * Set the mutability of a JSON document DOM
 *
 * @param json  - JSON document handle
 * @param value - TRUE for mutable, FALSE otherwise
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonSetMutable
(
    OCI_Json   *json,
    OCI_Boolean value
);

/**
 * @brief
 * Return the mutability of a JSON document DOM
 *
 * @param json - JSON document handle
 *
 * @return TRUE if mutable, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonIsMutable
(
    OCI_Json *json
);

/**
 * @brief
 * Return the root node of a JSON document
 *
 * @param json - JSON document handle
 *
 * @note
 * Ownership: owned — the returned wrapper refers to the root DOM node owned by
 * the document; release the wrapper with OCI_JsonNodeFree(). Freeing this wrapper
 * does not alter the document.
 *
 * @return Root JSON node, or NULL on error
 */

OCI_SYM_PUBLIC OCI_JsonNode * OCI_API OCI_JsonGetRoot
(
    OCI_Json *json
);

/**
 * @brief
 * Set the root node of a JSON document
 *
 * @param json - JSON document handle
 * @param node - Detached JSON node to set as root; it must belong to the
 *               same document
 *
 * @note
 * The node is attached, not deep-copied. The previous root DOM node and its
 * descendants are destroyed; existing wrappers to that subtree become
 * invalid and must already have been released.
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonSetRoot
(
    OCI_Json     *json,
    OCI_JsonNode *node
);

/**
 * @brief
 * Create a JSON node of a given type
 *
 * @param json - JSON document handle
 * @param type - Node type
 *
 * @return New JSON node, or NULL on error

 *
 * Ownership: owned — the returned wrapper refers to a detached DOM node.
 * Until the node is attached, release the wrapper with OCI_JsonNodeFree(); doing so
 * destroys the DOM node and its descendants.
 */

OCI_SYM_PUBLIC OCI_JsonNode * OCI_API OCI_JsonNodeCreate
(
    OCI_Json    *json,
    OCI_JsonType type
);

/**
 * @brief
 * Create a JSON string node
 *
 * @param json   - JSON document handle
 * @param value  - String value
 * @param length - String length in characters
 *
 * @return New JSON node, or NULL on error

 *
 * Ownership: owned — the returned wrapper refers to a detached DOM node.
 * Until the node is attached, release the wrapper with OCI_JsonNodeFree(); doing so
 * destroys the DOM node and its descendants.
 */

OCI_SYM_PUBLIC OCI_JsonNode * OCI_API OCI_JsonNodeCreateString
(
    OCI_Json       *json,
    const OCI_Char *value,
    OCI_UInt32      length
);

/**
 * @brief
 * Create a JSON number node
 *
 * @param json  - JSON document handle
 * @param value - Number value
 *
 * @return New JSON node, or NULL on error

 *
 * Ownership: owned — the returned wrapper refers to a detached DOM node.
 * Until the node is attached, release the wrapper with OCI_JsonNodeFree(); doing so
 * destroys the DOM node and its descendants.
 */

OCI_SYM_PUBLIC OCI_JsonNode * OCI_API OCI_JsonNodeCreateNumber
(
    OCI_Json   *json,
    OCI_Number *value
);

/**
 * @brief
 * Create a JSON boolean node
 *
 * @param json  - JSON document handle
 * @param value - Boolean value
 *
 * @return New JSON node, or NULL on error

 *
 * Ownership: owned — the returned wrapper refers to a detached DOM node.
 * Until the node is attached, release the wrapper with OCI_JsonNodeFree(); doing so
 * destroys the DOM node and its descendants.
 */

OCI_SYM_PUBLIC OCI_JsonNode * OCI_API OCI_JsonNodeCreateBoolean
(
    OCI_Json   *json,
    OCI_Boolean value
);

/**
 * @brief
 * Create a JSON null node
 *
 * @param json - JSON document handle
 *
 * @return New JSON node, or NULL on error

 *
 * Ownership: owned — the returned wrapper refers to a detached DOM node.
 * Until the node is attached, release the wrapper with OCI_JsonNodeFree(); doing so
 * destroys the DOM node and its descendants.
 */

OCI_SYM_PUBLIC OCI_JsonNode * OCI_API OCI_JsonNodeCreateNull
(
    OCI_Json *json
);

/**
 * @brief
 * Create a JSON binary node
 *
 * @param json   - JSON document handle
 * @param value  - Binary data
 * @param length - Data length in bytes
 *
 * @return New JSON node, or NULL on error

 *
 * Ownership: owned — the returned wrapper refers to a detached DOM node.
 * Until the node is attached, release the wrapper with OCI_JsonNodeFree(); doing so
 * destroys the DOM node and its descendants.
 */

OCI_SYM_PUBLIC OCI_JsonNode * OCI_API OCI_JsonNodeCreateBinary
(
    OCI_Json   *json,
    const void *value,
    OCI_UInt32  length
);

/**
 * @brief
 * Create a JSON date node
 *
 * @param json  - JSON document handle
 * @param value - Date value
 *
 * @return New JSON node, or NULL on error

 *
 * Ownership: owned — the returned wrapper refers to a detached DOM node.
 * Until the node is attached, release the wrapper with OCI_JsonNodeFree(); doing so
 * destroys the DOM node and its descendants.
 */

OCI_SYM_PUBLIC OCI_JsonNode * OCI_API OCI_JsonNodeCreateDate
(
    OCI_Json *json,
    OCI_Date *value
);

/**
 * @brief
 * Create a JSON timestamp node
 *
 * @param json  - JSON document handle
 * @param value - Timestamp value
 *
 * @return New JSON node, or NULL on error

 *
 * Ownership: owned — the returned wrapper refers to a detached DOM node.
 * Until the node is attached, release the wrapper with OCI_JsonNodeFree(); doing so
 * destroys the DOM node and its descendants.
 */

OCI_SYM_PUBLIC OCI_JsonNode * OCI_API OCI_JsonNodeCreateTimestamp
(
    OCI_Json      *json,
    OCI_Timestamp *value
);

/**
 * @brief
 * Create a JSON interval node
 *
 * @param json  - JSON document handle
 * @param value - Interval value
 *
 * @return New JSON node, or NULL on error

 *
 * Ownership: owned — the returned wrapper refers to a detached DOM node.
 * Until the node is attached, release the wrapper with OCI_JsonNodeFree(); doing so
 * destroys the DOM node and its descendants.
 */

OCI_SYM_PUBLIC OCI_JsonNode * OCI_API OCI_JsonNodeCreateInterval
(
    OCI_Json     *json,
    OCI_Interval *value
);

/**
 * @brief
 * Create a JSON object node
 *
 * @param json - JSON document handle
 *
 * @return New JSON node, or NULL on error

 *
 * Ownership: owned — the returned wrapper refers to a detached DOM node.
 * Until the node is attached, release the wrapper with OCI_JsonNodeFree(); doing so
 * destroys the DOM node and its descendants.
 */

OCI_SYM_PUBLIC OCI_JsonNode * OCI_API OCI_JsonNodeCreateObject
(
    OCI_Json *json
);

/**
 * @brief
 * Create a JSON array node
 *
 * @param json - JSON document handle
 *
 * @return New JSON node, or NULL on error

 *
 * Ownership: owned — the returned wrapper refers to a detached DOM node.
 * Until the node is attached, release the wrapper with OCI_JsonNodeFree(); doing so
 * destroys the DOM node and its descendants.
 */

OCI_SYM_PUBLIC OCI_JsonNode * OCI_API OCI_JsonNodeCreateArray
(
    OCI_Json *json
);

/**
 * @brief
 * Free a JSON node wrapper
 *
 * @param node - JSON node handle
 *
 * @note
 * This function always releases the wrapper itself. If the underlying DOM
 * node is linked into a tree (the document tree or a detached subtree), that
 * tree is unchanged. If the node itself is detached (for example a created
 * node that was never inserted), the DOM node and its descendants are
 * destroyed as well. The handle must not be used if its DOM node has
 * already been destroyed by a removal or
 * replacement operation.
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeFree
(
    OCI_JsonNode *node
);

/**
 * @brief
 * Return the type of a JSON node
 *
 * @param node - JSON node handle
 *
 * @return Node type
 */

OCI_SYM_PUBLIC OCI_JsonType OCI_API OCI_JsonNodeGetType
(
    OCI_JsonNode *node
);

/**
 * @brief
 * Check if a JSON node is null
 *
 * @param node - JSON node handle
 *
 * @return TRUE if null, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeIsNull
(
    OCI_JsonNode *node
);

/**
 * @brief
 * Return the number of fields of a JSON object node
 *
 * @param node - JSON object node handle
 *
 * @return Number of fields
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_JsonNodeGetFieldCount
(
    OCI_JsonNode *node
);

/**
 * @brief
 * Return the name of a JSON object field by index
 *
 * @param node  - JSON object node handle
 * @param index - Field index (0-based)
 *
 * @return Field name, or NULL on error
 *
 * Ownership: borrowed — the returned pointer belongs to the node wrapper cache; do not free or modify it. It remains valid until the next string or field-name getter call on the same wrapper, or until the wrapper is freed.
 */

OCI_SYM_PUBLIC const OCI_Char * OCI_API OCI_JsonNodeGetFieldName
(
    OCI_JsonNode *node,
    OCI_UInt32    index
);

/**
 * @brief
 * Return a JSON object field by name
 *
 * @param node - JSON object node handle
 * @param name - Field name
 *
 * @note
 * If the field does not exist, the function returns NULL and raises an
 * error. Use OCI_JsonNodeHasField() first to test for the presence of a
 * field without raising an error.
 *
 * Ownership: owned — the returned wrapper refers to the DOM node; release it
 * with OCI_JsonNodeFree().
 *
 * @return Field node, or NULL on error or if the field does not exist
 */

OCI_SYM_PUBLIC OCI_JsonNode * OCI_API OCI_JsonNodeGetFieldByName
(
    OCI_JsonNode   *node,
    const OCI_Char *name
);

/**
 * @brief
 * Return a JSON object field by index
 *
 * @param node  - JSON object node handle
 * @param index - Field index (0-based)
 *
 * @note
 * Ownership: owned — the returned wrapper refers to the DOM node; release it
 * with OCI_JsonNodeFree().
 *
 * @return Field node, or NULL on error
 */

OCI_SYM_PUBLIC OCI_JsonNode * OCI_API OCI_JsonNodeGetFieldByIndex
(
    OCI_JsonNode *node,
    OCI_UInt32    index
);

/**
 * @brief
 * Return the number of items of a JSON array node
 *
 * @param node - JSON array node handle
 *
 * @return Number of items
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_JsonNodeGetItemCount
(
    OCI_JsonNode *node
);

/**
 * @brief
 * Return a JSON array item by index
 *
 * @param node  - JSON array node handle
 * @param index - Item index (0-based)
 *
 * @note
 * Ownership: owned — the returned wrapper refers to the DOM node; release it
 * with OCI_JsonNodeFree().
 *
 * @return Item node, or NULL on error
 */

OCI_SYM_PUBLIC OCI_JsonNode * OCI_API OCI_JsonNodeGetItem
(
    OCI_JsonNode *node,
    OCI_UInt32    index
);

/**
 * @brief
 * Return the string value of a JSON string node
 *
 * @param node   - JSON string node handle
 * @param length - Optional output length
 *
 * @return String value, or NULL on error
 *
 * @note
 * JSON DOM strings are stored as UTF-8. OCILIB converts them to the native
 * OCI_Char encoding and caches the converted value in the node wrapper. In
 * wide-character builds, repeated accesses or mutations of many strings therefore
 * have an inherent UTF-8/native conversion cost; reuse the returned value while
 * it remains valid instead of repeatedly calling the getter in hot paths.
 *
 * Ownership: borrowed — the returned pointer belongs to the node wrapper cache; do not free or modify it. It remains valid until the next string or field-name getter call on the same wrapper, or until the wrapper is freed.
 */

OCI_SYM_PUBLIC const OCI_Char * OCI_API OCI_JsonNodeGetString
(
    OCI_JsonNode *node,
    OCI_UInt32   *length
);

/**
 * @brief
 * Return the number value of a JSON number node
 *
 * @param node - JSON number node handle
 *
 * @note
 * Ownership: owned — release the returned OCI_Number handle with OCI_NumberFree().
 *
 * @return Number value, or NULL on error
 */

OCI_SYM_PUBLIC OCI_Number * OCI_API OCI_JsonNodeGetNumber
(
    OCI_JsonNode *node
);

/**
 * @brief
 * Return the boolean value of a JSON boolean node
 *
 * @param node - JSON boolean node handle
 *
 * @return Boolean value
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeGetBoolean
(
    OCI_JsonNode *node
);

/**
 * @brief
 * Return the binary value of a JSON binary node
 *
 * @param node   - JSON binary node handle
 * @param length - Optional output length
 *
 * @return Binary value, or NULL on error
 *
 * Ownership: borrowed — the returned pointer refers to DOM storage; do not free or modify it. It remains valid until the node or its document is mutated or destroyed.
 */

OCI_SYM_PUBLIC const void * OCI_API OCI_JsonNodeGetBinary
(
    OCI_JsonNode *node,
    OCI_UInt32   *length
);

/**
 * @brief
 * Return the date value of a JSON date node
 *
 * @param node - JSON date node handle
 *
 * @note
 * Ownership: owned — release the returned OCI_Date handle with OCI_DateFree().
 *
 * @return Date value, or NULL on error
 */

OCI_SYM_PUBLIC OCI_Date * OCI_API OCI_JsonNodeGetDate
(
    OCI_JsonNode *node
);

/**
 * @brief
 * Return the timestamp value of a JSON timestamp node
 *
 * @param node - JSON timestamp node handle
 *
 * @note
 * Ownership: owned — release the returned OCI_Timestamp handle with OCI_TimestampFree().
 *
 * @return Timestamp value, or NULL on error
 */

OCI_SYM_PUBLIC OCI_Timestamp * OCI_API OCI_JsonNodeGetTimestamp
(
    OCI_JsonNode *node
);

/**
 * @brief
 * Return the interval value of a JSON interval node
 *
 * @param node - JSON interval node handle
 *
 * @note
 * Ownership: owned — release the returned OCI_Interval handle with OCI_IntervalFree().
 *
 * @return Interval value, or NULL on error
 */

OCI_SYM_PUBLIC OCI_Interval * OCI_API OCI_JsonNodeGetInterval
(
    OCI_JsonNode *node
);

/**
 * @brief
 * Set the string value of a JSON string node
 *
 * @param node   - JSON string node handle
 * @param value  - New string value
 * @param length - String length in characters
 *
 * @note
 * JSON DOM strings are stored as UTF-8. Setting a string converts the native
 * OCI_Char input to UTF-8; in wide-character builds this conversion cost is
 * inherent. Applications performing bulk mutations should batch application-side
 * work and avoid repeatedly rewriting the same node.
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeSetString
(
    OCI_JsonNode   *node,
    const OCI_Char *value,
    OCI_UInt32      length
);

/**
 * @brief
 * Set the number value of a JSON number node
 *
 * @param node  - JSON number node handle
 * @param value - New number value
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeSetNumber
(
    OCI_JsonNode *node,
    OCI_Number   *value
);

/**
 * @brief
 * Set the boolean value of a JSON boolean node
 *
 * @param node  - JSON boolean node handle
 * @param value - New boolean value
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeSetBoolean
(
    OCI_JsonNode *node,
    OCI_Boolean   value
);

/**
 * @brief
 * Set the binary value of a JSON binary node
 *
 * @param node   - JSON binary node handle
 * @param value  - New binary value
 * @param length - Data length in bytes
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeSetBinary
(
    OCI_JsonNode *node,
    const void   *value,
    OCI_UInt32    length
);

/**
 * @brief
 * Set a JSON node to null
 *
 * @param node - JSON node handle
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeSetNull
(
    OCI_JsonNode *node
);

/**
 * @brief
 * Set the date value of a JSON date node
 *
 * @param node  - JSON date node handle
 * @param value - New date value
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeSetDate
(
    OCI_JsonNode *node,
    OCI_Date     *value
);

/**
 * @brief
 * Set the timestamp value of a JSON timestamp node
 *
 * @param node  - JSON timestamp node handle
 * @param value - New timestamp value
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeSetTimestamp
(
    OCI_JsonNode  *node,
    OCI_Timestamp *value
);

/**
 * @brief
 * Set the interval value of a JSON interval node
 *
 * @param node  - JSON interval node handle
 * @param value - New interval value
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeSetInterval
(
    OCI_JsonNode *node,
    OCI_Interval *value
);

/**
 * @brief
 * Set a JSON object field
 *
 * @param obj   - JSON object node handle
 * @param name  - Field name
 * @param value - Detached field value belonging to the same document
 *
 * @note
 * The value is attached, not deep-copied. If the field already exists, its
 * previous DOM subtree is destroyed and existing wrappers to that subtree
 * become invalid.
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeSetField
(
    OCI_JsonNode   *obj,
    const OCI_Char *name,
    OCI_JsonNode   *value
);

/**
 * @brief
 * Set a JSON array item by index
 *
 * @param arr   - JSON array node handle
 * @param index - Item index (0-based)
 * @param value - Detached item value belonging to the same document
 *
 * @note
 * The value is attached, not deep-copied. The replaced DOM subtree is
 * destroyed and existing wrappers to that subtree become invalid.
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeSetItem
(
    OCI_JsonNode *arr,
    OCI_UInt32    index,
    OCI_JsonNode *value
);

/**
 * @brief
 * Append an item to a JSON array
 *
 * @param arr   - JSON array node handle
 * @param value - Detached item value belonging to the same document
 *
 * @note
 * The value is attached, not deep-copied. Once attached, the receiving DOM
 * structure owns its node; the caller still owns only the OCI_JsonNode wrapper.
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeAppendItem
(
    OCI_JsonNode *arr,
    OCI_JsonNode *value
);

/**
 * @brief
 * Insert a JSON node at a given position in a JSON array node
 *
 * @param arr   - JSON array node handle
 * @param index - Position at which to insert the item (0-based). Index may
 *                be equal to the item count to append at the end
 * @param value - Detached JSON node handle to insert; it must belong to
 *                the same JSON document. The node is attached, not
 *                deep-copied.
 *
 * @note
 * All items at and after the given index are shifted by one position.
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeInsertItem
(
    OCI_JsonNode *arr,
    OCI_UInt32    index,
    OCI_JsonNode *value
);

/**
 * @brief
 * Remove an item from a JSON array node
 *
 * @param arr   - JSON array node handle
 * @param index - Index of the item to remove (0-based)
 *
 * @note
 * The removed DOM subtree is destroyed. Existing wrappers to that subtree
 * become invalid and must already have been released.
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeRemoveItem
(
    OCI_JsonNode *arr,
    OCI_UInt32    index
);

/**
 * @brief
 * Check if a JSON object node has a field with the given name
 *
 * @param node - JSON object node handle
 * @param name - Field name
 *
 * @note
 * Use this function to test for the presence of a field without triggering
 * an error when it does not exist, unlike OCI_JsonNodeGetFieldByName().
 *
 * @return TRUE if the field exists, FALSE if it does not exist or on error.
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeHasField
(
    OCI_JsonNode   *node,
    const OCI_Char *name
);

/**
 * @brief
 * Remove a range of items from a JSON array node
 *
 * @param arr   - JSON array node handle
 * @param start - Index of the first item to remove (0-based)
 * @param count - Number of items to remove
 *
 * @note
 * The removed DOM subtrees are destroyed. Existing wrappers to those
 * subtrees become invalid and must already have been released.
 *
 * @return The number of items actually removed.
 */

OCI_SYM_PUBLIC OCI_UInt32 OCI_API OCI_JsonNodeRemoveItems
(
    OCI_JsonNode *arr,
    OCI_UInt32    start,
    OCI_UInt32    count
);

/**
 * @brief
 * Rename a field of a JSON object node
 *
 * @param node     - JSON object node handle
 * @param old_name - Current field name
 * @param new_name - New field name
 *
 * @return TRUE on success, FALSE on error.
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeRenameField
(
    OCI_JsonNode   *node,
    const OCI_Char *old_name,
    const OCI_Char *new_name
);

/**
 * @brief
 * Compare two JSON nodes for deep equality
 *
 * @param node1 - First JSON node handle
 * @param node2 - Second JSON node handle (may belong to a different document)
 *
 * @return TRUE if both nodes are deeply equal, FALSE otherwise.
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeEquals
(
    OCI_JsonNode *node1,
    OCI_JsonNode *node2
);

/**
 * @brief
 * Copy the content of a JSON node to another node
 *
 * @param node - Target JSON node handle (receives a deep copy of \p src)
 * @param src  - Source JSON node handle (may belong to a different document)
 *
 * @note
 * \p src is deep-copied into \p node's document and \p node is repointed at the
 * copy. The source node is left unchanged. If \p node was attached, the copy
 * takes its place in the tree; if it was detached, the copy remains detached.
 * The previous DOM node is destroyed, so other wrappers to it or its
 * descendants become invalid.
 *
 * @return TRUE on success, FALSE on error.
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeCopy
(
    OCI_JsonNode* node,
    OCI_JsonNode* src
);

/**
 * @brief
 * Deep-copy a JSON node into a new detached node owned by the caller
 *
 * @param json - Target JSON document handle (receives the copy)
 * @param src  - Source JSON node handle (may belong to a different document)
 *
 * @note
 * The copy is detached: its wrapper owns it and it can be attached with
 * OCI_JsonSetRoot(), OCI_JsonNodeSetField(), OCI_JsonNodeSetItem(),
 * OCI_JsonNodeAppendItem() or OCI_JsonNodeInsertItem(). The source node is
 * only read and is left unchanged. This is the prescribed way to place a copy
 * of an existing node at a new position; use OCI_JsonNodeCopy() instead when
 * the target node handle is already held.
 *
 * @return New JSON node, or NULL on error
 *
 * Ownership: owned — the returned wrapper refers to a detached DOM node.
 * Until the node is attached, release the wrapper with OCI_JsonNodeFree(); doing so
 * destroys the DOM node and its descendants.
 */

OCI_SYM_PUBLIC OCI_JsonNode * OCI_API OCI_JsonNodeClone
(
    OCI_Json    *json,
    OCI_JsonNode *src
);

/**
 * @brief
 * Return the document owning a JSON node
 *
 * @param node - JSON node handle
 *
 * @return The owning document.
 *
 * Ownership: borrowed — do not free the returned document handle; it remains
 * valid until the document is freed.
 */

OCI_SYM_PUBLIC OCI_Json * OCI_API OCI_JsonNodeGetJson
(
    OCI_JsonNode *node
);

/**
 * @brief
 * Remove a field from a JSON object node
 *
 * @param node - JSON object node handle
 * @param name - Field name to remove
 *
 * @note
 * If the field does not exist, the function returns FALSE and an error is
 * raised. Use OCI_JsonNodeHasField() to check for presence beforehand.
 * On success, the removed DOM subtree is destroyed; existing wrappers to
 * that subtree become invalid and must already have been released.
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeRemoveField
(
    OCI_JsonNode   *node,
    const OCI_Char *name
);

/**
 * @brief
 * Remove all fields of a JSON object node or all items of a JSON array node
 *
 * @param node - JSON object or array node handle
 *
 * @note
 * For scalar nodes, the function fails with a type compatibility error.
 * Removed child DOM subtrees are destroyed; existing wrappers to those
 * subtrees become invalid and must already have been released.
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeClear
(
    OCI_JsonNode *node
);

/**
 * @brief
 * Return the parent of a JSON DOM node
 *
 * @param node - JSON node handle
 *
 * @note
 * Ownership: owned — release the returned node wrapper with OCI_JsonNodeFree().
 * It refers to the parent DOM node owned by the document; freeing the wrapper does
 * not alter the tree.
 *
 * @return
 * The parent node handle on success, or NULL on error or if the node is the
 * document root (which has no parent).
 */

OCI_SYM_PUBLIC OCI_JsonNode * OCI_API OCI_JsonNodeGetParent
(
    OCI_JsonNode *node
);

/**
 * @brief
 * Return the JSON node matching a JSON path expression
 *
 * @param node - JSON node handle to start the navigation from
 * @param path - JSON path expression (e.g. OCI_TEXT("$.a.b[0]")); the leading
 *               '$' is optional and object fields and array indexes are
 *               separated with '.' and '[n]'
 *
 * @note
 * Array indices inside the path string are 0-BASED, following the JSONPath
 * convention used by Oracle's JSON_VALUE()/json_query() '$.arr[0]' is the
 * FIRST item of 'arr'. Programmatic index arguments of
 * OCI_JsonNodeGetItem()/OCI_JsonNodeSetItem()/OCI_JsonNodeInsertItem()/
 * OCI_JsonNodeRemoveItem() use the same 0-based convention.
 *
 * @note
 * The path is resolved client-side by walking the DOM. A missing field or
 * an out-of-range index is not an error: NULL is returned without error in
 * that case.
 *
 * Ownership: owned — the returned wrapper refers to the DOM node; release it
 * with OCI_JsonNodeFree().
 *
 * @return The node handle on success, or NULL if the path does not match
 *         any node or on failure.
 */

OCI_SYM_PUBLIC OCI_JsonNode * OCI_API OCI_JsonNodeGetByPath
(
    OCI_JsonNode   *node,
    const OCI_Char *path
);

/**
 * @brief
 * Return the numeric value of a JSON number node
 *
 * @param node  - JSON node handle
 * @param value - Pointer to a variable receiving the value
 *
 * @note
 * Typed convenience wrappers over OCI_JsonNodeGetNumber() +
 * OCI_NumberGetValue().
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeGetInt16
(
    OCI_JsonNode *node,
    OCI_Int16    *value
);

/**
 * @copydoc OCI_JsonNodeGetInt16
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeGetUInt16
(
    OCI_JsonNode *node,
    OCI_UInt16   *value
);

/**
 * @copydoc OCI_JsonNodeGetInt16
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeGetInt32
(
    OCI_JsonNode *node,
    OCI_Int32    *value
);

/**
 * @copydoc OCI_JsonNodeGetInt16
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeGetUInt32
(
    OCI_JsonNode *node,
    OCI_UInt32   *value
);

/**
 * @copydoc OCI_JsonNodeGetInt16
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeGetInt64
(
    OCI_JsonNode *node,
    OCI_Int64    *value
);

/**
 * @copydoc OCI_JsonNodeGetInt16
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeGetUInt64
(
    OCI_JsonNode *node,
    OCI_UInt64   *value
);

/**
 * @copydoc OCI_JsonNodeGetInt16
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeGetFloat
(
    OCI_JsonNode *node,
    OCI_Float    *value
);

/**
 * @copydoc OCI_JsonNodeGetInt16
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeGetDouble
(
    OCI_JsonNode *node,
    OCI_Double   *value
);

/**
 * @brief
 * Set the numeric value of a JSON node
 *
 * @param node  - JSON node handle
 * @param value - Numeric value
 *
 * @note
 * Typed convenience wrappers over OCI_NumberSetValue() +
 * OCI_JsonNodeSetNumber().
 *
 * @return TRUE on success, FALSE otherwise
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeSetInt16
(
    OCI_JsonNode *node,
    OCI_Int16     value
);

/**
 * @copydoc OCI_JsonNodeSetInt16
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeSetUInt16
(
    OCI_JsonNode *node,
    OCI_UInt16    value
);

/**
 * @copydoc OCI_JsonNodeSetInt16
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeSetInt32
(
    OCI_JsonNode *node,
    OCI_Int32     value
);

/**
 * @copydoc OCI_JsonNodeSetInt16
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeSetUInt32
(
    OCI_JsonNode *node,
    OCI_UInt32    value
);

/**
 * @copydoc OCI_JsonNodeSetInt16
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeSetInt64
(
    OCI_JsonNode *node,
    OCI_Int64     value
);

/**
 * @copydoc OCI_JsonNodeSetInt16
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeSetUInt64
(
    OCI_JsonNode *node,
    OCI_UInt64    value
);

/**
 * @copydoc OCI_JsonNodeSetInt16
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeSetFloat
(
    OCI_JsonNode *node,
    OCI_Float     value
);

/**
 * @copydoc OCI_JsonNodeSetInt16
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_JsonNodeSetDouble
(
    OCI_JsonNode *node,
    OCI_Double    value
);

/**
 * @}
 */

/**
 * @defgroup OcilibCApiLogging Logging
 * @{
 *
 * OCILIB emits structured, opt-in logging configured through environment
 * variables - no code changes needed - or programmatically with
 * OCI_LogSetConfiguration(). The logger is process-wide state shared
 * by all OCI_Environment instances: the variables are read once, when the
 * first environment of the process is created (unless logging was already
 * configured programmatically), and apply to every environment. There is no
 * per-environment logging configuration.
 *
 * Configuration:
 *
 *   OCILIB_LOG_LEVEL   = ERROR | WARN | INFO | DEBUG | TRACE  (default: off)
 *   OCILIB_LOG_CAT     = LIB | MEM | OCI | ALL, comma list    (default: ALL)
 *   OCILIB_LOG_OUTPUT  = file path | STDERR | STDOUT          (default: stderr)
 *
 * Every line carries a severity + category + thread id + function + message:
 *   `YYYY-MM-DD HH:MM:SS.mmm [LVL] [CAT] [TID] fn: message`
 *   `[LVL]` 3 chars — `ERR` `WRN` `INF` `DBG` `TRC`. Call tracing has no
 *   dedicated field: `ENTER`, `LEAVE` and `LEAVE (ret=...)` are the message
 *   body of TRACE-level lines.
 *
 * Levels are cumulative — a level shows itself plus every lower level:
 *
 *   OCI_LOG_LEVEL_NONE    — logging disabled
 *   OCI_LOG_LEVEL_ERROR   — ocilib exceptions, memory leaks
 *   OCI_LOG_LEVEL_WARN    — OCI exception warnings
 *   OCI_LOG_LEVEL_INFO    — connect / disconnect, statement prepared / executed,
 *                     OcilibDatabaseXXX() successful operations
 *   OCI_LOG_LEVEL_DEBUG   — other non-critical diagnostics (execute results, etc.)
 *   OCI_LOG_LEVEL_TRACE   — ENTER / LEAVE call tracing + the deepest diagnostics
 *                     (most verbose — shows everything)
 *
 * Categories (bitmask, `OCILIB_LOG_CAT` accepts a comma list):
 *
 *   OCI_LOG_CAT_LIB — OCILIB diagnostics, exceptions, connect / prepare /
 *                     execute, API ENTER / LEAVE call trace
 *   OCI_LOG_CAT_MEM — OcilibMemory* alloc / free, OCI handle alloc / free,
 *                     memory-leak reports
 *   OCI_LOG_CAT_OCI — ENTER / LEAVE trace of raw `env->api->Xxx` OCI calls
 *   OCI_LOG_CAT_ALL — LIB | MEM | OCI
 *
 * `OCIErrorGet` is deliberately untraced — it runs inside error handling.
 *
 * MEM allocation diagnostics use stable key/value fields. Allocation and
 * release lines share the same `ptr=[...] bytes=[...] type=[...]` format
 * so pairs can be correlated by pointer; realloc lines emit `old_ptr`/`ptr`.
 *
 * Typical lines:
 *   `[TRC] [LIB] [23876] OcilibConnectionCreate: ENTER`
 *   `[TRC] [LIB] [23876] OcilibConnectionCreate: LEAVE (ret=0000000000484510)`
 *   `[DBG] [MEM] [23876] OcilibMemoryAlloc: ptr=[0000000000484510] bytes=[27] type=[7]`
 *   `[DBG] [MEM] [23876] OcilibMemoryFree:  ptr=[0000000000484510] bytes=[27] type=[7]`
 *   `[INF] [LIB] [23876] OcilibConnectionCreateInternal: handle=[...] connected ...`
 *   `[TRC] [OCI] [23876] OCIServerAttach: LEAVE (ret=0000000000000000)`
 *
 */

/**
 * @brief
 * Configure process-wide logging programmatically.
 *
 * @param config - Logging configuration; see OCI_LogConfig
 *
 * @return
 * TRUE on success, FALSE on failure - call OCI_GetLastError() for details.
 *
 * @note
 * The configuration is applied atomically: every field is validated first
 * (level in range, output file openable) and the new configuration either
 * fully replaces the previous one or the state is left unchanged.
 *
 * @note
 * Text output and callback are independent consumers: every enabled line is
 * delivered to the text output (formatted, with the prefix described above)
 * and/or to the handler (as a structured OCI_LogMessage), whichever is set.
 * A NULL output with a non-NULL handler selects pure callback operation; both
 * NULL is valid and simply produces no output at all.
 *
 * @note
 * The output string is copied internally: memory passed in the configuration
 * only needs to outlive the call. Replacing the configuration closes the
 * previously library-opened file, if any.
 *
 * @note
 * Environment variables seed the initial configuration when the logger first
 * initializes (first environment creation). Calling this function before any
 * environment exists initializes the logger directly and the environment
 * variables are never read.
 *
 * @warning
 * The handler is invoked synchronously on the logging thread while the
 * internal logger lock is held: it must be fast and must never call back
 * into OCILIB, even indirectly, or it deadlocks.
 *
 * @warning
 * This function intentionally does not emit ENTER/LEAVE trace lines.
 *
 */

OCI_SYM_PUBLIC OCI_Boolean OCI_API OCI_LogSetConfiguration
(
    OCI_LogConfig *config
);

/**
 * @}
 */

/**
  * @}
 */

#endif /* OCILIB_OCILIBC_API_H_INCLUDED */
