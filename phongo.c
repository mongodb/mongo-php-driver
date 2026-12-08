/*
 * Copyright 2014-present MongoDB, Inc.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *   http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "bson/bson.h"
#include "mongoc/mongoc.h"

#ifdef MONGOC_ENABLE_CLIENT_SIDE_ENCRYPTION
#include <mongocrypt/mongocrypt.h>
#endif

#include <php.h>
#include <ext/standard/info.h>

#include "SAPI.h"

#include "phongo.h"
#include "src/phongo_atomic.h"
#include "src/phongo_client.h"
#include "src/phongo_error.h"
#include "src/phongo_ini.h"
#include "src/phongo_log.h"
#include "src/functions_arginfo.h"

ZEND_DECLARE_MODULE_GLOBALS(mongodb)
#if defined(ZTS) && defined(COMPILE_DL_MONGODB)
ZEND_TSRMLS_CACHE_DEFINE();
#endif

/* Track whether libmongoc has been initialized in this process. libmongoc
 * state is process-wide: the C driver documents that mongoc_init() must be
 * called exactly once and that it does not reinitialize the driver after
 * mongoc_cleanup(). */
static bool phongo_libmongoc_initialized = false;

/* Set once libmongoc has been shut down, which makes any new engine startup in
 * the same process invalid. */
static bool phongo_libmongoc_cleaned_up = false;

/* Number of running PHP threads. In NTS builds, this is 0 or 1. GSHUTDOWN
 * decrements it and shuts libmongoc down when the last one stops, after all
 * persistent clients have been destroyed. */
static int32_t phongo_num_threads = 0;

/* SAPIs that terminate the process right after the PHP module is shut down.
 * Only these can safely shut libmongoc down, because every other SAPI may
 * start a new engine in the same process, and mongoc_init() does not
 * reinitialize the driver after mongoc_cleanup(). For those other SAPIs,
 * libmongoc is never shut down, including when the extension is unloaded, so
 * the process reclaims the memory at exit. The only cost is leak checker
 * noise. */
static bool phongo_sapi_ends_process(void)
{
	const char* name = sapi_module.name;

	if (name == NULL) {
		return false;
	}

	/* apache2handler, embed, frankenphp and phpdbg restart the engine in the same process. */
	return strcmp(name, "cli") == 0 || strcmp(name, "cli-server") == 0 || strcmp(name, "cgi-fcgi") == 0 || strcmp(name, "fpm-fcgi") == 0;
}

/* Declare zend_class_entry dependencies, which are initialized in MINIT */
zend_class_entry* phongo_json_serializable_ce;

/* {{{ phongo_std_object_handlers */
zend_object_handlers phongo_std_object_handlers;

zend_object_handlers* phongo_get_std_object_handlers(void)
{
	return &phongo_std_object_handlers;
}
/* }}} */

/* {{{ Memory allocation wrappers */
static void* phongo_malloc(size_t num_bytes)
{
	return pemalloc(num_bytes, 1);
}

static void* phongo_calloc(size_t num_members, size_t num_bytes)
{
	return pecalloc(num_members, num_bytes, 1);
}

static void* phongo_realloc(void* mem, size_t num_bytes)
{
	return perealloc(mem, num_bytes, 1);
}

static void phongo_free(void* mem)
{
	if (mem) {
		pefree(mem, 1);
	}
}
/* }}} */

PHP_RINIT_FUNCTION(mongodb) /* {{{ */
{
	/* Initialize HashTable for non-persistent clients, which is initialized to
	 * NULL in GINIT and destroyed and reset to NULL in RSHUTDOWN. Although we
	 * specify an element destructor here, all request clients should be freed
	 * naturally via garbage collection (i.e. the HashTable should be empty at
	 * the time it is destroyed in RSHUTDOWN). */
	if (MONGODB_G(request_clients) == NULL) {
		ALLOC_HASHTABLE(MONGODB_G(request_clients));
		zend_hash_init(MONGODB_G(request_clients), 0, NULL, phongo_pclient_destroy_ptr, 0);
	}

	/* Initialize HashTable for loggers, which is initialized to NULL in GINIT
	 * and destroyed and reset to NULL in RSHUTDOWN. Since this HashTable will
	 * store logger object zvals, we specify ZVAL_PTR_DTOR as its element
	 * destructor so that any still-registered loggers can be freed in
	 * RSHUTDOWN. */
	if (MONGODB_G(loggers) == NULL) {
		ALLOC_HASHTABLE(MONGODB_G(loggers));
		zend_hash_init(MONGODB_G(loggers), 0, NULL, ZVAL_PTR_DTOR, 0);
	}

	/* Initialize HashTable for APM subscribers, which is initialized to NULL in
	 * GINIT and destroyed and reset to NULL in RSHUTDOWN. Since this HashTable
	 * will store subscriber object zvals, we specify ZVAL_PTR_DTOR as its
	 * element destructor so that any still-registered subscribers can be freed
	 * in RSHUTDOWN. */
	if (MONGODB_G(subscribers) == NULL) {
		ALLOC_HASHTABLE(MONGODB_G(subscribers));
		zend_hash_init(MONGODB_G(subscribers), 0, NULL, ZVAL_PTR_DTOR, 0);
	}

	/* Initialize HashTable for registering Manager objects. This is initialized
	 * to NULL in GINIT and destroyed and reset to NULL in RSHUTDOWN. Since this
	 * HashTable stores pointers to existing phongo_manager_t objects (not
	 * counted references), the element destructor is intentionally NULL. */
	if (MONGODB_G(managers) == NULL) {
		ALLOC_HASHTABLE(MONGODB_G(managers));
		zend_hash_init(MONGODB_G(managers), 0, NULL, NULL, 0);
	}

	return SUCCESS;
} /* }}} */

PHP_GINIT_FUNCTION(mongodb) /* {{{ */
{
#if defined(COMPILE_DL_MONGODB) && defined(ZTS)
	ZEND_TSRMLS_CACHE_UPDATE();
#endif

	/* Increment the thread counter. */
	phongo_atomic_int32_fetch_add(&phongo_num_threads, 1, phongo_memory_order_seq_cst);

	/* Clear extension globals */
	memset(mongodb_globals, 0, sizeof(zend_mongodb_globals));

	/* Initialize HashTable for persistent clients, which will be destroyed in
	 * GSHUTDOWN. We specify an element destructor so that persistent clients
	 * can be destroyed along with the HashTable. The HashTable's struct is
	 * nested within globals, so no allocation is needed (unlike the HashTables
	 * allocated in RINIT). */
	zend_hash_init(&mongodb_globals->persistent_clients, 0, NULL, phongo_pclient_destroy_ptr, 1);
} /* }}} */

static zend_class_entry* phongo_fetch_internal_class(const char* class_name, size_t class_name_len)
{
	zend_class_entry* pce;

	if ((pce = zend_hash_str_find_ptr(CG(class_table), class_name, class_name_len))) {
		return pce;
	}

	return NULL;
}

static HashTable* phongo_std_get_gc(zend_object* object, zval** table, int* n)
{
	/* Classes defining a custom get_properties handler (BSON value types,
	 * ServerApi, ServerDescription, TopologyDescription) expose a
	 * property cache in intern->properties. Do not invoke that handler from the
	 * GC, and do not materialize object->properties: the ZEND_FE_RESET_R opcode
	 * prefers object->properties over get_properties, so materializing it
	 * changes how foreach iterates the object. User-assigned dynamic properties
	 * live in object->properties and are still scanned for cycles.
	 *
	 * These classes declare no PHP properties, so there is nothing to scan in
	 * properties_table. If that ever changes (e.g. PHPC-2705 adds typed
	 * properties), this handler must scan both sources. */
	if (object->handlers->get_properties != zend_std_get_properties) {
		ZEND_ASSERT(object->ce->default_properties_count == 0);

		*table = NULL;
		*n     = 0;
		return object->properties;
	}

	return zend_std_get_gc(object, table, n);
}

/*
 * Remove this handler when support for PHP 8.x is dropped. Starting with
 * PHP 9.0, creating dynamic properties on these objects will throw an Error.
 */
static void phongo_std_unset_property(zend_object* object, zend_string* name, void** cache_slot)
{
	HashTable* properties = object->properties;

	/* Only consider discarding the standard table when removing its last
	 * property from an object that exposes synthetic properties to foreach. */
	if (!properties || object->handlers->get_properties == zend_std_get_properties || object->ce->get_iterator ||
		object->ce->default_properties_count != 0 || zend_hash_num_elements(properties) != 1 || !zend_hash_exists(properties, name)) {
		zend_std_unset_property(object, name, cache_slot);
		return;
	}

	/* The removed value's destructor can release the object or change its properties. */
	GC_ADDREF(object);
	zend_std_unset_property(object, name, cache_slot);
	properties = object->properties;

	if (properties && zend_hash_num_elements(properties) == 0) {
		object->properties = NULL;
		zend_array_release(properties);
	}

	OBJ_RELEASE(object);
}

PHP_MINIT_FUNCTION(mongodb) /* {{{ */
{
	/* libmongoc cannot be reinitialized after mongoc_cleanup(). This should not
	 * happen, because the SAPIs that shut it down end the process afterwards. */
	if (phongo_libmongoc_cleaned_up) {
		php_error_docref(NULL, E_CORE_ERROR, "libmongoc cannot be reinitialized in the same process after mongoc_cleanup()");
		return FAILURE;
	}

	bson_mem_vtable_t bson_mem_vtable = {
		phongo_malloc,
		phongo_calloc,
		phongo_realloc,
		phongo_free,
	};

	(void) type; /* We don't care if we are loaded via dl() or extension= */

	/* Start by disabling libmongoc's default log handler, which could write to
	 * stdout/stderr. The PHP driver's log handler may be assigned below when
	 * parsing INI options or at a later point during a request when registering
	 * a logger. */
	mongoc_log_set_handler(NULL, NULL);

	/* Disable trace logging. This will be enabled in phongo_log_sync_handlers()
	 * if the "mongodb.debug" INI option is set. */
	mongoc_log_trace_disable();

	phongo_register_ini_entries(INIT_FUNC_ARGS_PASSTHRU);

	/* Assign our custom vtable to libbson, so all memory allocation in libbson
	 * (and libmongoc) will use PHP's persistent memory API. The vtable must be
	 * assigned on every engine startup because libmongoc outlives the engine.
	 * libmongoc is initialized once per process and shut down, together with
	 * the vtable restoration, in GSHUTDOWN when the SAPI ends the process. */
	bson_mem_set_vtable(&bson_mem_vtable);

	if (!phongo_libmongoc_initialized) {
		mongoc_init();
		phongo_libmongoc_initialized = true;
	}

	/* Prep default object handlers to be used when we register the classes */
	memcpy(&phongo_std_object_handlers, zend_get_std_object_handlers(), sizeof(zend_object_handlers));
	/* Disable cloning by default. Individual classes can opt in if they need to
	 * support this (e.g. BSON objects). */
	phongo_std_object_handlers.clone_obj = NULL;
	/* Ensure get_gc does not invoke a custom get_properties handler, whose
	 * result is a cache that must not be exposed to the GC (PHPC-1598),
	 * and does not materialize object->properties, which would make foreach
	 * iteration inconsistent before and after a GC run (PHPC-2505). */
	phongo_std_object_handlers.get_gc         = phongo_std_get_gc;
	phongo_std_object_handlers.unset_property = phongo_std_unset_property;

	/* Initialize zend_class_entry dependencies.
	 *
	 * Although JsonSerializable was introduced in PHP 5.4.0,
	 * php_json_serializable_ce is not exported in PHP versions before 5.4.26
	 * and 5.5.10. For later PHP versions, looking up the class manually also
	 * helps with distros that disable LTDL_LAZY for dlopen() (e.g. Fedora).
	 */
	phongo_json_serializable_ce = phongo_fetch_internal_class(ZEND_STRL("jsonserializable"));

	if (phongo_json_serializable_ce == NULL) {
		zend_error(E_ERROR, "JsonSerializable class is not defined. Please ensure that the 'json' module is loaded before the 'mongodb' module.");
		return FAILURE;
	}

	/* Register base BSON classes first */
	phongo_type_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_serializable_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_unserializable_init_ce(INIT_FUNC_ARGS_PASSTHRU);

	phongo_binary_interface_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_decimal128_interface_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_javascript_interface_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_maxkey_interface_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_minkey_interface_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_objectid_interface_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_regex_interface_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_timestamp_interface_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_utcdatetime_interface_init_ce(INIT_FUNC_ARGS_PASSTHRU);

	phongo_iterator_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_packedarray_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_document_init_ce(INIT_FUNC_ARGS_PASSTHRU);

	phongo_binary_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_dbpointer_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_decimal128_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_int64_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_javascript_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_maxkey_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_minkey_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_objectid_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_persistable_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_regex_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_symbol_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_timestamp_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_undefined_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_utcdatetime_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_vectortype_init_ce(INIT_FUNC_ARGS_PASSTHRU);

	phongo_cursor_interface_init_ce(INIT_FUNC_ARGS_PASSTHRU);

	phongo_bulkwrite_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_bulkwritecommand_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_bulkwritecommandresult_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_clientencryption_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_command_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_cursor_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_manager_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_query_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_readconcern_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_readpreference_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_server_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_serverapi_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_serverdescription_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_topologydescription_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_session_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_writeconcern_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_writeconcernerror_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_writeerror_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_writeresult_init_ce(INIT_FUNC_ARGS_PASSTHRU);

	/* Register base exception classes first */
	phongo_exception_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_runtimeexception_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_serverexception_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_connectionexception_init_ce(INIT_FUNC_ARGS_PASSTHRU);

	phongo_authenticationexception_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_bulkwriteexception_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_bulkwritecommandexception_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_commandexception_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_connectiontimeoutexception_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_encryptionexception_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_executiontimeoutexception_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_invalidargumentexception_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_logicexception_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_unexpectedvalueexception_init_ce(INIT_FUNC_ARGS_PASSTHRU);

	/* Register base APM classes first */
	phongo_subscriber_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_commandsubscriber_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_commandfailedevent_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_commandstartedevent_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_commandsucceededevent_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_logsubscriber_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_sdamsubscriber_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_serverchangedevent_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_serverclosedevent_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_serverheartbeatfailedevent_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_serverheartbeatstartedevent_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_serverheartbeatsucceededevent_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_serveropeningevent_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_topologychangedevent_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_topologyclosedevent_init_ce(INIT_FUNC_ARGS_PASSTHRU);
	phongo_topologyopeningevent_init_ce(INIT_FUNC_ARGS_PASSTHRU);

	REGISTER_STRING_CONSTANT("MONGODB_VERSION", (char*) PHP_MONGODB_VERSION, CONST_CS | CONST_PERSISTENT);
	REGISTER_STRING_CONSTANT("MONGODB_STABILITY", (char*) PHP_MONGODB_STABILITY, CONST_CS | CONST_PERSISTENT);

	return SUCCESS;
} /* }}} */

PHP_MSHUTDOWN_FUNCTION(mongodb) /* {{{ */
{
	phongo_unregister_ini_entries(SHUTDOWN_FUNC_ARGS_PASSTHRU);

	return SUCCESS;
} /* }}} */

PHP_RSHUTDOWN_FUNCTION(mongodb) /* {{{ */
{
	/* Destroy HashTable for loggers, which was initialized in RINIT. */
	if (MONGODB_G(loggers)) {
		zend_hash_release(MONGODB_G(loggers));
		MONGODB_G(loggers) = NULL;
	}

	/* TODO: consider calling phongo_log_sync_handler here since logging may no
	 * longer be enabled. */

	/* Destroy HashTable for APM subscribers, which was initialized in RINIT. */
	if (MONGODB_G(subscribers)) {
		zend_hash_release(MONGODB_G(subscribers));
		MONGODB_G(subscribers) = NULL;
	}

	/* Destroy HashTable for non-persistent clients, which was initialized in
	 * RINIT. This is intentionally done after the APM subscribers to allow any
	 * non-persistent clients still referenced by a subscriber (not freed prior
	 * to RSHUTDOWN) to be naturally garbage collected and freed by the Manager
	 * free_object handler rather than the HashTable's element destructor. There
	 * is no need to use zend_hash_graceful_reverse_destroy here like we do for
	 * persistent clients; moreover, the HashTable should already be empty. */
	if (MONGODB_G(request_clients)) {
		zend_hash_release(MONGODB_G(request_clients));
		MONGODB_G(request_clients) = NULL;
	}

	/* Destroy HashTable for Managers, which was initialized in RINIT. */
	if (MONGODB_G(managers)) {
		zend_hash_release(MONGODB_G(managers));
		MONGODB_G(managers) = NULL;
	}

	return SUCCESS;
} /* }}} */

PHP_GSHUTDOWN_FUNCTION(mongodb) /* {{{ */
{
	/* Destroy persistent client HashTable in reverse order. This is necessary
	 * to prevent segmentation faults as clients may reference other clients in
	 * encryption settings. */
	zend_hash_graceful_reverse_destroy(&mongodb_globals->persistent_clients);

	/* TODO: Check that logging actually gets disabled. The logger HashTable
	 * should be empty by this point. */
	phongo_log_set_stream(NULL);

	/* Decrement the thread counter. If it reaches zero, this is the last engine
	 * of the process, and every persistent client has been destroyed. Detach the
	 * callbacks that point into this extension, then shut libmongoc down when
	 * the SAPI ends the process after the module shutdown. GSHUTDOWN runs during
	 * php_module_shutdown(), before the CLI frees argv. */
	if (phongo_atomic_int32_fetch_sub(&phongo_num_threads, 1, phongo_memory_order_seq_cst) - 1 == 0) {
		/* A host using system libbson or libmongoc can keep them loaded after
		 * PHP unloads the extension. Never leave a callback pointing into this
		 * extension. */
		mongoc_log_set_handler(NULL, NULL);

		if (phongo_sapi_ends_process()) {
			mongoc_cleanup();
			phongo_libmongoc_cleaned_up = true;
		}

		bson_mem_restore_vtable();
	}
} /* }}} */

PHP_MINFO_FUNCTION(mongodb) /* {{{ */
{
	php_info_print_table_start();
	php_info_print_table_header(2, "MongoDB support", "enabled");
	php_info_print_table_row(2, "MongoDB extension version", PHP_MONGODB_VERSION);
	php_info_print_table_row(2, "MongoDB extension stability", PHP_MONGODB_STABILITY);

#ifdef HAVE_SYSTEM_LIBBSON
	php_info_print_table_row(2, "libbson headers version", BSON_VERSION_S);
	php_info_print_table_row(2, "libbson library version", bson_get_version());
#else
	php_info_print_table_row(2, "libbson bundled version", BSON_VERSION_S);
#endif

#ifdef HAVE_SYSTEM_LIBMONGOC
	php_info_print_table_row(2, "libmongoc headers version", MONGOC_VERSION_S);
	php_info_print_table_row(2, "libmongoc library version", mongoc_get_version());
#else
	/* Bundled libraries, buildtime = runtime */
	php_info_print_table_row(2, "libmongoc bundled version", MONGOC_VERSION_S);
#endif

#ifdef MONGOC_ENABLE_SSL
	php_info_print_table_row(2, "libmongoc SSL", "enabled");
#if defined(MONGOC_ENABLE_SSL_OPENSSL)
	php_info_print_table_row(2, "libmongoc SSL library", "OpenSSL");
#elif defined(MONGOC_ENABLE_SSL_SECURE_TRANSPORT)
	php_info_print_table_row(2, "libmongoc SSL library", "Secure Transport");
#elif defined(MONGOC_ENABLE_SSL_SECURE_CHANNEL)
	php_info_print_table_row(2, "libmongoc SSL library", "Secure Channel");
#else
	php_info_print_table_row(2, "libmongoc SSL library", "unknown");
#endif
#else /* MONGOC_ENABLE_SSL */
	php_info_print_table_row(2, "libmongoc SSL", "disabled");
#endif

#ifdef MONGOC_ENABLE_CRYPTO
	php_info_print_table_row(2, "libmongoc crypto", "enabled");
#if defined(MONGOC_ENABLE_CRYPTO_LIBCRYPTO)
	php_info_print_table_row(2, "libmongoc crypto library", "libcrypto");
#elif defined(MONGOC_ENABLE_CRYPTO_COMMON_CRYPTO)
	php_info_print_table_row(2, "libmongoc crypto library", "Common Crypto");
#elif defined(MONGOC_ENABLE_CRYPTO_CNG)
	php_info_print_table_row(2, "libmongoc crypto library", "CNG");
#else
	php_info_print_table_row(2, "libmongoc crypto library", "unknown");
#endif
#ifdef MONGOC_ENABLE_CRYPTO_SYSTEM_PROFILE
	php_info_print_table_row(2, "libmongoc crypto system profile", "enabled");
#else
	php_info_print_table_row(2, "libmongoc crypto system profile", "disabled");
#endif
#else /* MONGOC_ENABLE_CRYPTO */
	php_info_print_table_row(2, "libmongoc crypto", "disabled");
#endif

#ifdef MONGOC_ENABLE_SASL
	php_info_print_table_row(2, "libmongoc SASL", "enabled");
#else
	php_info_print_table_row(2, "libmongoc SASL", "disabled");
#endif

#ifdef MONGOC_ENABLE_SRV
	php_info_print_table_row(2, "libmongoc SRV", "enabled");
#else
	php_info_print_table_row(2, "libmongoc SRV", "disabled");
#endif

#ifdef MONGOC_ENABLE_COMPRESSION
	php_info_print_table_row(2, "libmongoc compression", "enabled");
#ifdef MONGOC_ENABLE_COMPRESSION_SNAPPY
	php_info_print_table_row(2, "libmongoc compression snappy", "enabled");
#else
	php_info_print_table_row(2, "libmongoc compression snappy", "disabled");
#endif
#ifdef MONGOC_ENABLE_COMPRESSION_ZLIB
	php_info_print_table_row(2, "libmongoc compression zlib", "enabled");
#else
	php_info_print_table_row(2, "libmongoc compression zlib", "disabled");
#endif
#ifdef MONGOC_ENABLE_COMPRESSION_ZSTD
	php_info_print_table_row(2, "libmongoc compression zstd", "enabled");
#else
	php_info_print_table_row(2, "libmongoc compression zstd", "disabled");
#endif
#else /* MONGOC_ENABLE_COMPRESSION */
	php_info_print_table_row(2, "libmongoc compression", "disabled");
#endif

#ifdef MONGOC_ENABLE_CLIENT_SIDE_ENCRYPTION
#ifdef HAVE_SYSTEM_LIBMONGOCRYPT
	php_info_print_table_row(2, "libmongocrypt headers version", MONGOCRYPT_VERSION);
	php_info_print_table_row(2, "libmongocrypt library version", mongocrypt_version(NULL));
#else
	php_info_print_table_row(2, "libmongocrypt bundled version", MONGOCRYPT_VERSION);
#endif

#ifdef MONGOCRYPT_ENABLE_CRYPTO
	php_info_print_table_row(2, "libmongocrypt crypto", "enabled");

#if defined(MONGOCRYPT_ENABLE_CRYPTO_LIBCRYPTO)
	php_info_print_table_row(2, "libmongocrypt crypto library", "libcrypto");
#elif defined(MONGOCRYPT_ENABLE_CRYPTO_COMMON_CRYPTO)
	php_info_print_table_row(2, "libmongocrypt crypto library", "Common Crypto");
#elif defined(MONGOCRYPT_ENABLE_CRYPTO_CNG)
	php_info_print_table_row(2, "libmongocrypt crypto library", "CNG");
#else
	php_info_print_table_row(2, "libmongocrypt crypto library", "unknown");
#endif
#else /* MONGOCRYPT_ENABLE_CRYPTO */
	php_info_print_table_row(2, "libmongocrypt crypto", "disabled");
#endif

	{
		const char* crypt_shared_version = phongo_crypt_shared_version();

		if (crypt_shared_version) {
			php_info_print_table_row(2, "crypt_shared library version", crypt_shared_version);
		} else {
			php_info_print_table_row(2, "crypt_shared library version", "unknown");
		}
	}

#else /* MONGOC_ENABLE_CLIENT_SIDE_ENCRYPTION */
	php_info_print_table_row(2, "libmongocrypt", "disabled");
#endif

	php_info_print_table_end();

	phongo_display_ini_entries(ZEND_MODULE_INFO_FUNC_ARGS_PASSTHRU);
} /* }}} */

/* {{{ Module dependencies and module entry */
static const zend_module_dep mongodb_deps[] = {
	/* clang-format off */
	ZEND_MOD_REQUIRED("date")
	ZEND_MOD_REQUIRED("json")
	ZEND_MOD_REQUIRED("spl")
	ZEND_MOD_REQUIRED("standard")
	ZEND_MOD_END
	/* clang-format on */
};

zend_module_entry mongodb_module_entry = {
	STANDARD_MODULE_HEADER_EX,
	NULL,
	mongodb_deps,
	"mongodb",
	ext_functions,
	PHP_MINIT(mongodb),
	PHP_MSHUTDOWN(mongodb),
	PHP_RINIT(mongodb),
	PHP_RSHUTDOWN(mongodb),
	PHP_MINFO(mongodb),
	PHP_MONGODB_VERSION,
	PHP_MODULE_GLOBALS(mongodb),
	PHP_GINIT(mongodb),
	PHP_GSHUTDOWN(mongodb),
	NULL,
	STANDARD_MODULE_PROPERTIES_EX
};
/* }}} */

#ifdef COMPILE_DL_MONGODB
ZEND_GET_MODULE(mongodb)
#endif
