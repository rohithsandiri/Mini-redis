#ifndef DATABASE_H
#define DATABASE_H

#include <stddef.h>
#include <time.h>
#include <pthread.h>
#include <stdbool.h>

/* ── Hash-table bucket (chained) ──────────────────────────── */
typedef struct HashEntry {
    char *key;
    char *value;
    time_t expiry;           /* 0 = no expiry */
    struct HashEntry *next;
} HashEntry;

/* ── LRU doubly-linked list node ──────────────────────────── */
typedef struct LruNode {
    char *key;
    struct LruNode *prev;
    struct LruNode *next;
} LruNode;

/* ── Database ─────────────────────────────────────────────── */
#define DB_HASH_SIZE 1024

typedef struct {
    HashEntry *buckets[DB_HASH_SIZE];
    LruNode   *lru_head;     /* most recently used */
    LruNode   *lru_tail;     /* least recently used */
    size_t     count;        /* current number of keys */
    size_t     max_keys;
    pthread_rwlock_t lock;
} Database;

/* Lifecycle */
void db_init(Database *db, size_t max_keys);
void db_destroy(Database *db);

/* Core commands */
void  db_set(Database *db, const char *key, const char *value);
void  db_set_with_ttl(Database *db, const char *key, const char *value,
                      int seconds);
bool  db_get(Database *db, const char *key, char *out_value, size_t out_size);
bool  db_del(Database *db, const char *key);
bool  db_exists(Database *db, const char *key);

/*
 * db_keys: writes all live keys into `out_keys` (up to `max_count`).
 * Returns the number of keys written.
 * Caller supplies the buffer and its capacity.
 */
int   db_keys(Database *db, char **out_keys, int max_count);

/* Persistence */
bool  db_save(Database *db, const char *filename);
bool  db_load(Database *db, const char *filename);

#endif /* DATABASE_H */
