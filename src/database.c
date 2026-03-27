#include "database.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ──────────────────────────────────────────────────────────
 *  FNV-1a hash (simple, good enough)
 * ────────────────────────────────────────────────────────── */
static unsigned int hash_str(const char *s) {
    unsigned int h = 2166136261u;
    for (; *s; ++s) {
        h ^= (unsigned char)*s;
        h *= 16777619u;
    }
    return h % DB_HASH_SIZE;
}

/* ──────────────────────────────────────────────────────────
 *  Hash-table helpers
 * ────────────────────────────────────────────────────────── */
static HashEntry *find_entry(Database *db, const char *key) {
    unsigned int idx = hash_str(key);
    HashEntry *e = db->buckets[idx];
    while (e) {
        if (strcmp(e->key, key) == 0) return e;
        e = e->next;
    }
    return NULL;
}

static void remove_entry(Database *db, const char *key) {
    unsigned int idx = hash_str(key);
    HashEntry **pp = &db->buckets[idx];
    while (*pp) {
        if (strcmp((*pp)->key, key) == 0) {
            HashEntry *doomed = *pp;
            *pp = doomed->next;
            free(doomed->key);
            free(doomed->value);
            free(doomed);
            db->count--;
            return;
        }
        pp = &(*pp)->next;
    }
}

static void insert_entry(Database *db, const char *key, const char *value,
                          time_t expiry) {
    HashEntry *existing = find_entry(db, key);
    if (existing) {
        free(existing->value);
        existing->value = strdup(value);
        existing->expiry = expiry;
        return;
    }

    unsigned int idx = hash_str(key);
    HashEntry *e = malloc(sizeof(HashEntry));
    e->key    = strdup(key);
    e->value  = strdup(value);
    e->expiry = expiry;
    e->next   = db->buckets[idx];
    db->buckets[idx] = e;
    db->count++;
}

/* ──────────────────────────────────────────────────────────
 *  LRU helpers (caller must hold the lock)
 * ────────────────────────────────────────────────────────── */
static LruNode *lru_find(Database *db, const char *key) {
    LruNode *n = db->lru_head;
    while (n) {
        if (strcmp(n->key, key) == 0) return n;
        n = n->next;
    }
    return NULL;
}

static void lru_remove_node(Database *db, LruNode *n) {
    if (!n) return;
    if (n->prev) n->prev->next = n->next;
    else         db->lru_head  = n->next;
    if (n->next) n->next->prev = n->prev;
    else         db->lru_tail  = n->prev;
    free(n->key);
    free(n);
}

static void lru_touch(Database *db, const char *key) {
    LruNode *n = lru_find(db, key);
    if (n) {
        /* Detach from current position */
        if (n->prev) n->prev->next = n->next;
        else         db->lru_head  = n->next;
        if (n->next) n->next->prev = n->prev;
        else         db->lru_tail  = n->prev;
    } else {
        n = malloc(sizeof(LruNode));
        n->key = strdup(key);
    }
    /* Push to front */
    n->prev = NULL;
    n->next = db->lru_head;
    if (db->lru_head) db->lru_head->prev = n;
    db->lru_head = n;
    if (!db->lru_tail) db->lru_tail = n;
}

static void lru_remove_key(Database *db, const char *key) {
    LruNode *n = lru_find(db, key);
    if (n) lru_remove_node(db, n);
}

/* ──────────────────────────────────────────────────────────
 *  TTL helpers (caller must hold the lock)
 * ────────────────────────────────────────────────────────── */
static bool is_expired(HashEntry *e) {
    if (!e || e->expiry == 0) return false;
    return time(NULL) >= e->expiry;
}

static void evict_expired(Database *db, const char *key) {
    lru_remove_key(db, key);
    remove_entry(db, key);
}

/* ──────────────────────────────────────────────────────────
 *  Eviction
 * ────────────────────────────────────────────────────────── */
static void enforce_max_keys(Database *db) {
    while (db->count > db->max_keys && db->lru_tail) {
        const char *victim = db->lru_tail->key;
        printf("[LRU] Evicting key: %s\n", victim);
        /* Need to copy key before removing lru node */
        char *victim_copy = strdup(victim);
        lru_remove_node(db, db->lru_tail);
        remove_entry(db, victim_copy);
        free(victim_copy);
    }
}

/* ──────────────────────────────────────────────────────────
 *  Lifecycle
 * ────────────────────────────────────────────────────────── */
void db_init(Database *db, size_t max_keys) {
    memset(db->buckets, 0, sizeof(db->buckets));
    db->lru_head = NULL;
    db->lru_tail = NULL;
    db->count    = 0;
    db->max_keys = max_keys;
    pthread_rwlock_init(&db->lock, NULL);
}

void db_destroy(Database *db) {
    pthread_rwlock_wrlock(&db->lock);
    /* Free all hash entries */
    for (int i = 0; i < DB_HASH_SIZE; i++) {
        HashEntry *e = db->buckets[i];
        while (e) {
            HashEntry *next = e->next;
            free(e->key);
            free(e->value);
            free(e);
            e = next;
        }
        db->buckets[i] = NULL;
    }
    /* Free all LRU nodes */
    LruNode *n = db->lru_head;
    while (n) {
        LruNode *next = n->next;
        free(n->key);
        free(n);
        n = next;
    }
    db->lru_head = NULL;
    db->lru_tail = NULL;
    db->count = 0;
    pthread_rwlock_unlock(&db->lock);
    pthread_rwlock_destroy(&db->lock);
}

/* ──────────────────────────────────────────────────────────
 *  Core commands
 * ────────────────────────────────────────────────────────── */
void db_set(Database *db, const char *key, const char *value) {
    pthread_rwlock_wrlock(&db->lock);
    insert_entry(db, key, value, 0);
    lru_touch(db, key);
    enforce_max_keys(db);
    pthread_rwlock_unlock(&db->lock);
}

void db_set_with_ttl(Database *db, const char *key, const char *value,
                     int seconds) {
    pthread_rwlock_wrlock(&db->lock);
    time_t exp = time(NULL) + seconds;
    insert_entry(db, key, value, exp);
    lru_touch(db, key);
    enforce_max_keys(db);
    pthread_rwlock_unlock(&db->lock);
}

bool db_get(Database *db, const char *key, char *out_value, size_t out_size) {
    pthread_rwlock_wrlock(&db->lock);   /* need write — may evict */
    HashEntry *e = find_entry(db, key);
    if (e && is_expired(e)) {
        evict_expired(db, key);
        pthread_rwlock_unlock(&db->lock);
        return false;
    }
    if (!e) {
        pthread_rwlock_unlock(&db->lock);
        return false;
    }
    lru_touch(db, key);
    snprintf(out_value, out_size, "%s", e->value);
    pthread_rwlock_unlock(&db->lock);
    return true;
}

bool db_del(Database *db, const char *key) {
    pthread_rwlock_wrlock(&db->lock);
    HashEntry *e = find_entry(db, key);
    if (!e) {
        pthread_rwlock_unlock(&db->lock);
        return false;
    }
    if (is_expired(e)) {
        evict_expired(db, key);
        pthread_rwlock_unlock(&db->lock);
        return false;
    }
    lru_remove_key(db, key);
    remove_entry(db, key);
    pthread_rwlock_unlock(&db->lock);
    return true;
}

bool db_exists(Database *db, const char *key) {
    pthread_rwlock_wrlock(&db->lock);   /* may evict */
    HashEntry *e = find_entry(db, key);
    if (e && is_expired(e)) {
        evict_expired(db, key);
        pthread_rwlock_unlock(&db->lock);
        return false;
    }
    bool found = (e != NULL);
    pthread_rwlock_unlock(&db->lock);
    return found;
}

int db_keys(Database *db, char **out_keys, int max_count) {
    pthread_rwlock_wrlock(&db->lock);
    int written = 0;

    for (int i = 0; i < DB_HASH_SIZE && written < max_count; i++) {
        HashEntry *e = db->buckets[i];
        while (e && written < max_count) {
            HashEntry *next = e->next;  /* save — may evict */
            if (is_expired(e)) {
                char *key_copy = strdup(e->key);
                evict_expired(db, key_copy);
                free(key_copy);
            } else {
                out_keys[written] = strdup(e->key);
                written++;
            }
            e = next;
        }
    }

    pthread_rwlock_unlock(&db->lock);
    return written;
}

/* ──────────────────────────────────────────────────────────
 *  Persistence
 * ────────────────────────────────────────────────────────── */
bool db_save(Database *db, const char *filename) {
    pthread_rwlock_rdlock(&db->lock);
    FILE *fp = fopen(filename, "w");
    if (!fp) {
        pthread_rwlock_unlock(&db->lock);
        return false;
    }

    for (int i = 0; i < DB_HASH_SIZE; i++) {
        HashEntry *e = db->buckets[i];
        while (e) {
            if (!is_expired(e)) {
                fprintf(fp, "%zu %s %zu %s\n",
                        strlen(e->key), e->key,
                        strlen(e->value), e->value);
            }
            e = e->next;
        }
    }

    fclose(fp);
    pthread_rwlock_unlock(&db->lock);
    return true;
}

bool db_load(Database *db, const char *filename) {
    pthread_rwlock_wrlock(&db->lock);
    FILE *fp = fopen(filename, "r");
    if (!fp) {
        pthread_rwlock_unlock(&db->lock);
        return false;
    }

    /* Clear existing data (without lock — we already hold it) */
    for (int i = 0; i < DB_HASH_SIZE; i++) {
        HashEntry *e = db->buckets[i];
        while (e) {
            HashEntry *next = e->next;
            free(e->key);
            free(e->value);
            free(e);
            e = next;
        }
        db->buckets[i] = NULL;
    }
    LruNode *n = db->lru_head;
    while (n) {
        LruNode *next = n->next;
        free(n->key);
        free(n);
        n = next;
    }
    db->lru_head = NULL;
    db->lru_tail = NULL;
    db->count    = 0;

    size_t klen, vlen;
    while (fscanf(fp, "%zu ", &klen) == 1) {
        char *key = malloc(klen + 1);
        if (fread(key, 1, klen, fp) != klen) { free(key); break; }
        key[klen] = '\0';

        if (fscanf(fp, " %zu ", &vlen) != 1) { free(key); break; }
        char *value = malloc(vlen + 1);
        if (fread(value, 1, vlen, fp) != vlen) { free(key); free(value); break; }
        value[vlen] = '\0';

        insert_entry(db, key, value, 0);
        lru_touch(db, key);

        free(key);
        free(value);

        /* skip trailing newline */
        int c = fgetc(fp);
        if (c != '\n' && c != EOF) ungetc(c, fp);
    }

    fclose(fp);
    pthread_rwlock_unlock(&db->lock);
    return true;
}
