/* SPDX-License-Identifier: MIT */
#include "env.h"
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"

static const char *const TYPES[] = { "router", "gateway", "node", "wall", "door", "window", "furniture", "metal", "block" };

static bool number(const cJSON *from, cJSON *to, const char *key, double min, double max)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(from, key);
    if (!cJSON_IsNumber(v) || !isfinite(v->valuedouble) || v->valuedouble < min || v->valuedouble > max) return false;
    return cJSON_AddNumberToObject(to, key, v->valuedouble) != NULL;
}

static bool text(const cJSON *from, cJSON *to, const char *key, size_t max)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(from, key);
    if (!cJSON_IsString(v) || strlen(v->valuestring) > max) return false;
    return cJSON_AddStringToObject(to, key, v->valuestring) != NULL;
}

static bool known_type(const cJSON *object)
{
    const cJSON *t = cJSON_GetObjectItemCaseSensitive(object, "type");
    for (size_t i = 0; cJSON_IsString(t) && i < sizeof(TYPES) / sizeof(TYPES[0]); i++)
        if (strcmp(t->valuestring, TYPES[i]) == 0) return true;
    return false;
}

static bool copy(const cJSON *in, cJSON *out)
{
    const cJSON *version = cJSON_GetObjectItemCaseSensitive(in, "version");
    const cJSON *room = cJSON_GetObjectItemCaseSensitive(in, "room");
    const cJSON *objects = cJSON_GetObjectItemCaseSensitive(in, "objects");
    if (!cJSON_IsNumber(version) || version->valuedouble != 1 || !cJSON_IsObject(room) || !cJSON_IsArray(objects)
        || cJSON_GetArraySize(objects) > ENV_MAX_OBJECTS) return false;
    cJSON_AddNumberToObject(out, "version", 1);
    if (!text(in, out, "name", 48)) return false;
    cJSON *r = cJSON_AddObjectToObject(out, "room");
    if (!number(room, r, "w", 1, 30) || !number(room, r, "d", 1, 30) || !number(room, r, "h", 1, 8)) return false;
    cJSON *list = cJSON_AddArrayToObject(out, "objects");
    const cJSON *o;
    cJSON_ArrayForEach(o, objects) {
        cJSON *n = cJSON_CreateObject();
        cJSON_AddItemToArray(list, n);
        if (!known_type(o) || !text(o, n, "type", 12) || !text(o, n, "name", 48)
            || !number(o, n, "id", 1, 100000) || !number(o, n, "node", 0, 6)
            || !number(o, n, "x", -30, 30) || !number(o, n, "y", 0, 8) || !number(o, n, "z", -30, 30)
            || !number(o, n, "w", 0.02, 30) || !number(o, n, "h", 0.02, 8) || !number(o, n, "d", 0.02, 30)
            || !number(o, n, "ry", -360, 360)) return false;
    }
    return true;
}

int json_shallow(const char *json)
{
    int depth = 0;
    bool quoted = false;
    for (const char *c = json; *c; c++) {
        if (quoted) {
            if (*c == '\\' && c[1]) c++;
            else if (*c == '"') quoted = false;
        } else if (*c == '"') quoted = true;
        else if ((*c == '{' || *c == '[') && ++depth > 6) return 0;
        else if (*c == '}' || *c == ']') depth--;
    }
    return 1;
}

char *env_sanitise(const char *json)
{
    if (!json || strlen(json) > ENV_MAX_BYTES || !json_shallow(json)) return NULL;
    cJSON *in = cJSON_Parse(json), *out = cJSON_CreateObject();
    char *result = in && out && copy(in, out) ? cJSON_PrintUnformatted(out) : NULL;
    cJSON_Delete(in);
    cJSON_Delete(out);
    if (result && strlen(result) > ENV_MAX_BYTES) {
        free(result);
        return NULL;
    }
    return result;
}
