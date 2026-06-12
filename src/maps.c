#include "maps.h"
#include "common.h"

#define MAP_MAX_LOAD 0.75

void freeStrStrMap(StrStrMap *map) {
    for (size_t i = 0; i < map->cap; i++) {
        StrStrEntry entry = map->items[i];
        if (stringEmpty(entry.key)) continue;

        free_string(entry.key);
        free_string(entry.value);
    }

    da_free(*map);
    *map = (StrStrMap){0};
}

void StrStrMapClear(StrStrMap *map) {
    for (size_t i = 0; i < map->cap; i++) {
        StrStrEntry entry = map->items[i];
        if (!stringEmpty(entry.key)) {
            free_string(entry.key);
            free_string(entry.value);
        }
        map->items[i] = (StrStrEntry){0};
    }
    map->cnt = 0;
}

static StrStrEntry *findStrStrEntry(StrStrEntry *entries, int cap, string key) {
    uint32_t idx = hashString(key) & (cap - 1);
    StrStrEntry *tombstone = NULL;

    for (;;) {
        StrStrEntry *entry = &entries[idx];
        if (stringEmpty(entry->key)) {
            if (stringEmpty(entry->value)) {
                // Empty entry.
                return tombstone != NULL ? tombstone : entry;
            } else {
                // We found a tombstone.
                if (tombstone == NULL) tombstone = entry;
            }
        } else if (stringsEqual(key, entry->key)) {
            // We found the key.
            return entry;
        }

        idx = (idx + 1) & (cap - 1);
    }
}

bool StrStrMapContains(StrStrMap *map, string key) {
    if (map->cnt == 0) return false;

    StrStrEntry *entry = findStrStrEntry(map->items, map->cap, key);
    return !stringEmpty(entry->key);
}

bool StrStrMapGet(StrStrMap *map, string key, string *value) {
    if (map->cnt == 0) return false;

    StrStrEntry *entry = findStrStrEntry(map->items, map->cap, key);
    if (stringEmpty(entry->key)) return false;

    *value = entry->value;
    return true;
}

static void adjustCapStrStrMap(StrStrMap *map, int cap) {
    StrStrEntry *entries = (StrStrEntry *)malloc(sizeof(*entries) * cap);
    for (int i = 0; i < cap; i++) {
        entries[i] = (StrStrEntry){0};
    }

    map->cnt = 0;
    for (size_t i = 0; i < map->cap; i++) {
        StrStrEntry *entry = &map->items[i];
        if (stringEmpty(entry->key)) continue;

        StrStrEntry *dest = findStrStrEntry(entries, cap, entry->key);
        *dest = (StrStrEntry){entry->key, entry->value};
        map->cnt++;
    }

    da_free(*map);
    map->items = entries;
    map->cap = cap;
}

bool StrStrMapSet(StrStrMap *map, string key, string value) {
    if (map->cnt + 1 > map->cap * MAP_MAX_LOAD) {
        int cap = map->cap < 16 ? 16 : map->cap * 2;
        adjustCapStrStrMap(map, cap);
    }

    StrStrEntry *entry = findStrStrEntry(map->items, map->cap, key);
    bool isNewKey = stringEmpty(entry->key);
    if (isNewKey && stringEmpty(entry->value)) map->cnt++;

    if (!stringEmpty(entry->value)) free_string(entry->value);

    *entry = (StrStrEntry){key, value};
    return isNewKey;
}

bool StrStrMapDelete(StrStrMap *map, string key) {
    if (map->cnt == 0) return false;

    StrStrEntry *entry = findStrStrEntry(map->items, map->cnt, key);
    if (stringEmpty(entry->key)) return false;

    free_string(entry->key);
    free_string(entry->value);
    *entry = (StrStrEntry){0};
    return true;
}
