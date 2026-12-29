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

#include <php.h>
#include <ext/standard/php_var.h>
#include <Zend/zend_interfaces.h>

#include "phongo.h"
#include "phongo_error.h"
#include "Regex_arginfo.h"

zend_class_entry* phongo_regex_ce;

/* qsort() compare callback for alphabetizing regex flags upon initialization */
static int phongo_regex_compare_flags(const void* f1, const void* f2)
{
	if (*(const char*) f1 == *(const char*) f2) {
		return 0;
	}

	return (*(const char*) f1 > *(const char*) f2) ? 1 : -1;
}

/* Initialize the object and return whether it was successful. An exception will
 * be thrown on error. */
static bool phongo_regex_init(phongo_regex_t* intern, const char* pattern, size_t pattern_len, const char* flags, size_t flags_len)
{
	if (pattern_len > PHONGO_BSON_MAX_LENGTH) {
		phongo_throw_exception(PHONGO_ERROR_INVALID_ARGUMENT, "Expected pattern length to be <= %" PRId32 " bytes, %zu given", (int32_t) PHONGO_BSON_MAX_LENGTH, pattern_len);
		return false;
	}

	if (flags_len > PHONGO_BSON_MAX_LENGTH) {
		phongo_throw_exception(PHONGO_ERROR_INVALID_ARGUMENT, "Expected flags length to be <= %" PRId32 " bytes, %zu given", (int32_t) PHONGO_BSON_MAX_LENGTH, flags_len);
		return false;
	}

	if (strlen(pattern) != (size_t) pattern_len) {
		phongo_throw_exception(PHONGO_ERROR_INVALID_ARGUMENT, "Pattern cannot contain null bytes");
		return false;
	}

	if (flags && strlen(flags) != (size_t) flags_len) {
		phongo_throw_exception(PHONGO_ERROR_INVALID_ARGUMENT, "Flags cannot contain null bytes");
		return false;
	}

	if (intern->pattern) {
		efree(intern->pattern);
	}
	if (intern->flags) {
		efree(intern->flags);
	}

	intern->pattern     = estrndup(pattern, pattern_len);
	intern->pattern_len = pattern_len;

	if (flags) {
		intern->flags     = estrndup(flags, flags_len);
		intern->flags_len = flags_len;
		/* Ensure flags are alphabetized upon initialization */
		qsort((void*) intern->flags, flags_len, 1, phongo_regex_compare_flags);
	} else {
		intern->flags     = estrdup("");
		intern->flags_len = 0;
	}

	return true;
}

/* Initialize the object from a HashTable and return whether it was successful.
 * An exception will be thrown on error. */
static bool phongo_regex_init_from_hash(phongo_regex_t* intern, HashTable* props)
{
	zval *pattern, *flags;

	if ((pattern = zend_hash_str_find(props, "pattern", sizeof("pattern") - 1)) && Z_TYPE_P(pattern) == IS_STRING &&
		(flags = zend_hash_str_find(props, "flags", sizeof("flags") - 1)) && Z_TYPE_P(flags) == IS_STRING) {

		return phongo_regex_init(intern, Z_STRVAL_P(pattern), Z_STRLEN_P(pattern), Z_STRVAL_P(flags), Z_STRLEN_P(flags));
	}

	phongo_throw_exception(PHONGO_ERROR_INVALID_ARGUMENT, "%s initialization requires \"pattern\" and \"flags\" string fields", ZSTR_VAL(phongo_regex_ce->name));
	return false;
}

static HashTable* phongo_regex_get_properties_hash(zend_object* object, bool is_temp)
{
	PHONGO_INTERN_FROM_Z_OBJ(regex, object);

	HashTable* props;

	PHONGO_GET_PROPERTY_HASH_INIT_PROPS(is_temp, intern, props, 2);

	if (!intern->pattern) {
		return props;
	}

	{
		zval pattern, flags;

		ZVAL_STRINGL(&pattern, intern->pattern, intern->pattern_len);
		zend_hash_str_update(props, "pattern", sizeof("pattern") - 1, &pattern);

		ZVAL_STRINGL(&flags, intern->flags, intern->flags_len);
		zend_hash_str_update(props, "flags", sizeof("flags") - 1, &flags);
	}

	return props;
}

/* Constructs a new BSON regular expression type. */
static PHP_METHOD(MongoDB_BSON_Regex, __construct)
{
	PHONGO_INTERN_FROM_THIS(regex);

	char*  pattern;
	size_t pattern_len;
	char*  flags     = NULL;
	size_t flags_len = 0;

	PHONGO_PARSE_PARAMETERS_START(1, 2)
	Z_PARAM_STRING(pattern, pattern_len)
	Z_PARAM_OPTIONAL
	Z_PARAM_STRING(flags, flags_len)
	PHONGO_PARSE_PARAMETERS_END();

	phongo_regex_init(intern, pattern, pattern_len, flags, flags_len);
}

static PHP_METHOD(MongoDB_BSON_Regex, getPattern)
{
	PHONGO_INTERN_FROM_THIS(regex);

	PHONGO_PARSE_PARAMETERS_NONE();

	RETURN_STRINGL(intern->pattern, intern->pattern_len);
}

static PHP_METHOD(MongoDB_BSON_Regex, getFlags)
{
	PHONGO_INTERN_FROM_THIS(regex);

	PHONGO_PARSE_PARAMETERS_NONE();

	RETURN_STRINGL(intern->flags, intern->flags_len);
}

static PHP_METHOD(MongoDB_BSON_Regex, __set_state)
{
	HashTable* props;
	zval*      array;

	PHONGO_PARSE_PARAMETERS_START(1, 1)
	Z_PARAM_ARRAY(array)
	PHONGO_PARSE_PARAMETERS_END();

	PHONGO_INTERN_INIT_EX(regex, return_value);
	props = Z_ARRVAL_P(array);

	phongo_regex_init_from_hash(intern, props);
}

/* Returns a string in the form: /pattern/flags */
static PHP_METHOD(MongoDB_BSON_Regex, __toString)
{
	PHONGO_INTERN_FROM_THIS(regex);

	PHONGO_PARSE_PARAMETERS_NONE();

	if (UNEXPECTED(intern->pattern_len > ZSTR_MAX_LEN - intern->flags_len - 2)) {
		zend_error_noreturn(E_ERROR, "Regex string is too long");
	}

	zend_string* regex = zend_string_alloc(intern->pattern_len + intern->flags_len + 2, false);
	char*        str   = ZSTR_VAL(regex);

	str[0] = '/';
	memcpy(str + 1, intern->pattern, intern->pattern_len);
	str[intern->pattern_len + 1] = '/';
	memcpy(str + intern->pattern_len + 2, intern->flags, intern->flags_len + 1);

	RETURN_STR(regex);
}

static PHP_METHOD(MongoDB_BSON_Regex, jsonSerialize)
{
	PHONGO_INTERN_FROM_THIS(regex);

	PHONGO_PARSE_PARAMETERS_NONE();

	array_init_size(return_value, 2);
	ADD_ASSOC_STRINGL(return_value, "$regex", intern->pattern, intern->pattern_len);
	ADD_ASSOC_STRINGL(return_value, "$options", intern->flags, intern->flags_len);
}

static PHP_METHOD(MongoDB_BSON_Regex, __serialize)
{
	PHONGO_PARSE_PARAMETERS_NONE();

	RETURN_ARR(phongo_regex_get_properties_hash(Z_OBJ_P(getThis()), true));
}

static PHP_METHOD(MongoDB_BSON_Regex, __unserialize)
{
	zval* data;

	PHONGO_PARSE_PARAMETERS_START(1, 1)
	Z_PARAM_ARRAY(data)
	PHONGO_PARSE_PARAMETERS_END();

	phongo_regex_init_from_hash(Z_REGEX_OBJ_P(getThis()), Z_ARRVAL_P(data));
}

/* MongoDB\BSON\Regex object handlers */
static zend_object_handlers phongo_handler_regex;

static void phongo_regex_free_object(zend_object* object)
{
	PHONGO_INTERN_FROM_Z_OBJ(regex, object);

	zend_object_std_dtor(&intern->std);

	if (intern->pattern) {
		efree(intern->pattern);
	}

	if (intern->flags) {
		efree(intern->flags);
	}

	if (intern->properties) {
		zend_hash_release(intern->properties);
	}
}

static zend_object* phongo_regex_create_object(zend_class_entry* class_type)
{
	PHONGO_INTERN_OBJECT_ALLOC(regex, class_type);

	intern->std.handlers = &phongo_handler_regex;

	return &intern->std;
}

static zend_object* phongo_regex_clone_object(zend_object* object)
{
	PHONGO_INTERN_FROM_Z_OBJ(regex, object);

	phongo_regex_t* new_intern;
	zend_object*    new_object;

	new_object = phongo_regex_create_object(object->ce);

	new_intern = Z_OBJ_REGEX(new_object);
	zend_objects_clone_members(&new_intern->std, &intern->std);

	phongo_regex_init(new_intern, intern->pattern, intern->pattern_len, intern->flags, intern->flags_len);

	return new_object;
}

static int phongo_regex_compare_objects(zval* o1, zval* o2)
{
	phongo_regex_t *intern1, *intern2;
	int             retval;

	ZEND_COMPARE_OBJECTS_FALLBACK(o1, o2);

	intern1 = Z_REGEX_OBJ_P(o1);
	intern2 = Z_REGEX_OBJ_P(o2);

	/* MongoDB compares the pattern string before the flags. */
	retval = strcmp(intern1->pattern, intern2->pattern);

	if (retval != 0) {
		return retval;
	}

	return strcmp(intern1->flags, intern2->flags);
}

static HashTable* phongo_regex_get_debug_info(zend_object* object, int* is_temp)
{
	*is_temp = 1;
	return phongo_regex_get_properties_hash(object, true);
}

static HashTable* phongo_regex_get_properties(zend_object* object)
{
	return phongo_regex_get_properties_hash(object, false);
}

void phongo_regex_init_ce(INIT_FUNC_ARGS)
{
	phongo_regex_ce                = register_class_MongoDB_BSON_Regex(phongo_regex_interface_ce, phongo_json_serializable_ce, phongo_type_ce, zend_ce_stringable);
	phongo_regex_ce->create_object = phongo_regex_create_object;

	memcpy(&phongo_handler_regex, phongo_get_std_object_handlers(), sizeof(zend_object_handlers));
	phongo_handler_regex.compare        = phongo_regex_compare_objects;
	phongo_handler_regex.clone_obj      = phongo_regex_clone_object;
	phongo_handler_regex.get_debug_info = phongo_regex_get_debug_info;
	phongo_handler_regex.get_properties = phongo_regex_get_properties;
	phongo_handler_regex.free_obj       = phongo_regex_free_object;
	phongo_handler_regex.offset         = offsetof(phongo_regex_t, std);
}

bool phongo_regex_new(zval* object, const char* pattern, const char* flags)
{
	PHONGO_INTERN_INIT_EX(regex, object);

	return phongo_regex_init(intern, pattern, strlen(pattern), flags, strlen(flags));
}
