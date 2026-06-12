#ifndef INCLUDE_SRC_MAPS_H_
#define INCLUDE_SRC_MAPS_H_

#include "common.h"

typedef struct {
    string key;
    string value;
} StrStrEntry;

typedef struct {
    StrStrEntry *items;
    size_t cnt, cap;
} StrStrMap;

bool StrStrMapContains(StrStrMap *map, string key);
bool StrStrMapGet(StrStrMap *map, string key, string *value);
bool StrStrMapSet(StrStrMap *map, string key, string value);
bool StrStrMapDelete(StrStrMap *map, string key);
void StrStrMapClear(StrStrMap *map);
void freeStrStrMap(StrStrMap *map);

#endif // INCLUDE_SRC_MAPS_H_
