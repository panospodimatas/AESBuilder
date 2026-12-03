/* AESBuilder: JSON, as much as the language server needs -- text read into a tree, strings written escaped.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef JSON_H
#define JSON_H

#include <stddef.h>

typedef enum { JS_NULL, JS_BOOL, JS_NUMBER, JS_STRING, JS_ARRAY, JS_OBJECT } JsType;

typedef struct Json {
    JsType type;
    double num;                     /* a number; a boolean: 0 or 1 */
    char *str;                      /* a string (UTF-8) */
    char *key;                      /* its name in its object */
    struct Json **items;            /* an array's or an object's */
    int n;
} Json;

Json *json_parse(const char *text, size_t n);   /* NULL: not JSON */
void json_free(Json *j);
const Json *json_get(const Json *j, const char *key);
const Json *json_path(const Json *j, const char *path);     /* "result.items" */
const Json *json_at(const Json *j, int i);
int json_count(const Json *j);
const char *json_str(const Json *j);            /* NULL: not a string */
double json_num(const Json *j, double def);

/* a growing text, for the messages written */
typedef struct JBuf {
    char *s;
    size_t n, cap;
} JBuf;
void jb_add(JBuf *b, const char *fmt, ...);
void jb_str(JBuf *b, const char *s);            /* a JSON string, quoted and escaped */
void jb_free(JBuf *b);

#endif
