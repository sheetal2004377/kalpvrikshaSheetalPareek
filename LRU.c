#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_CAPACITY 1000
#define MAX_DATA_LEN 255
#define HASH_SIZE 2003

typedef struct Node {
    int key;
    char data[MAX_DATA_LEN + 1];
    struct Node *prev;
    struct Node *next;
} Node;

typedef struct Entry {
    int key;
    Node *node;
    struct Entry *next;
} Entry;

typedef struct LRUCache {
    int capacity;
    int size;
    Node *head;
    Node *tail;
    Entry *buckets[HASH_SIZE];
} LRUCache;

/* Function declarations */

int hashKey(int key);
Node *mapFind(LRUCache *cache, int key);
int mapInsert(LRUCache *cache, int key, Node *node);
void mapRemove(LRUCache *cache, int key);

Node *createNode(int key, const char *data);
void addFront(LRUCache *cache, Node *node);
void detachNode(LRUCache *cache, Node *node);
void moveToFront(LRUCache *cache, Node *node);
Node *removeRear(LRUCache *cache);

LRUCache *createCache(int capacity);
const char *get(LRUCache *cache, int key);
int put(LRUCache *cache, int key, const char *data);
void destroyCache(LRUCache *cache);


/* HashMap functions */

int hashKey(int key)
{
    long long value = key;

    if (value < 0) {
        value = -value;
    }

    return (int)(value % HASH_SIZE);
}

Node *mapFind(LRUCache *cache, int key)
{
    int index = hashKey(key);
    Entry *current = cache->buckets[index];

    while (current != NULL) {
        if (current->key == key) {
            return current->node;
        }

        current = current->next;
    }

    return NULL;
}

int mapInsert(LRUCache *cache, int key, Node *node)
{
    int index = hashKey(key);

    Entry *newEntry = malloc(sizeof(Entry));

    if (newEntry == NULL) {
        return 0;
    }

    newEntry->key = key;
    newEntry->node = node;
    newEntry->next = cache->buckets[index];

    cache->buckets[index] = newEntry;

    return 1;
}

void mapRemove(LRUCache *cache, int key)
{
    int index = hashKey(key);

    Entry *current = cache->buckets[index];
    Entry *previous = NULL;

    while (current != NULL) {

        if (current->key == key) {

            if (previous == NULL) {
                cache->buckets[index] = current->next;
            } else {
                previous->next = current->next;
            }

            free(current);
            return;
        }

        previous = current;
        current = current->next;
    }
}


/* Doubly Linked List functions */

Node *createNode(int key, const char *data)
{
    Node *newNode = malloc(sizeof(Node));

    if (newNode == NULL) {
        return NULL;
    }

    newNode->key = key;

    strncpy(newNode->data, data, MAX_DATA_LEN);
    newNode->data[MAX_DATA_LEN] = '\0';

    newNode->prev = NULL;
    newNode->next = NULL;

    return newNode;
}

void addFront(LRUCache *cache, Node *node)
{
    node->prev = NULL;
    node->next = cache->head;

    if (cache->head != NULL) {
        cache->head->prev = node;
    }

    cache->head = node;

    if (cache->tail == NULL) {
        cache->tail = node;
    }
}

void detachNode(LRUCache *cache, Node *node)
{
    if (node->prev != NULL) {
        node->prev->next = node->next;
    } else {
        cache->head = node->next;
    }

    if (node->next != NULL) {
        node->next->prev = node->prev;
    } else {
        cache->tail = node->prev;
    }

    node->prev = NULL;
    node->next = NULL;
}

void moveToFront(LRUCache *cache, Node *node)
{
    if (cache->head == node) {
        return;
    }

    detachNode(cache, node);
    addFront(cache, node);
}

Node *removeRear(LRUCache *cache)
{
    Node *node = cache->tail;

    if (node != NULL) {
        detachNode(cache, node);
    }

    return node;
}


/* LRU Cache functions */

LRUCache *createCache(int capacity)
{
    if (capacity < 1 || capacity > MAX_CAPACITY) {
        return NULL;
    }

    LRUCache *cache = malloc(sizeof(LRUCache));

    if (cache == NULL) {
        return NULL;
    }

    cache->capacity = capacity;
    cache->size = 0;
    cache->head = NULL;
    cache->tail = NULL;

    for (int i = 0; i < HASH_SIZE; i++) {
        cache->buckets[i] = NULL;
    }

    return cache;
}

const char *get(LRUCache *cache, int key)
{
    if (cache == NULL) {
        return NULL;
    }

    Node *node = mapFind(cache, key);

    if (node == NULL) {
        return NULL;
    }

    moveToFront(cache, node);

    return node->data;
}

int put(LRUCache *cache, int key, const char *data)
{
    if (cache == NULL || data == NULL) {
        return 0;
    }

    Node *node = mapFind(cache, key);

    /* Update existing key */

    if (node != NULL) {

        strncpy(node->data, data, MAX_DATA_LEN);
        node->data[MAX_DATA_LEN] = '\0';

        moveToFront(cache, node);

        return 1;
    }

    /* Insert new key */

    node = createNode(key, data);

    if (node == NULL) {
        return 0;
    }

    if (!mapInsert(cache, key, node)) {
        free(node);
        return 0;
    }

    addFront(cache, node);
    cache->size++;

    /* Evict least recently used node */

    if (cache->size > cache->capacity) {

        Node *removedNode = removeRear(cache);

        mapRemove(cache, removedNode->key);

        free(removedNode);
        cache->size--;
    }

    return 1;
}


/* Free allocated memory */

void destroyCache(LRUCache *cache)
{
    if (cache == NULL) {
        return;
    }

    Node *current = cache->head;

    while (current != NULL) {
        Node *nextNode = current->next;
        free(current);
        current = nextNode;
    }

    for (int i = 0; i < HASH_SIZE; i++) {

        Entry *currentEntry = cache->buckets[i];

        while (currentEntry != NULL) {
            Entry *nextEntry = currentEntry->next;
            free(currentEntry);
            currentEntry = nextEntry;
        }
    }

    free(cache);
}


/* Main function */

int main()
{
    LRUCache *cache = NULL;
    char command[32];

    while (scanf("%31s", command) == 1) {

        if (strcmp(command, "createCache") == 0) {

            int capacity;

            if (scanf("%d", &capacity) != 1) {
                break;
            }

            destroyCache(cache);
            cache = createCache(capacity);

        } else if (strcmp(command, "put") == 0) {

            int key;
            char data[MAX_DATA_LEN + 1];

            if (scanf("%d %255s", &key, data) != 2) {
                break;
            }

            if (cache != NULL) {
                put(cache, key, data);
            }

        } else if (strcmp(command, "get") == 0) {

            int key;

            if (scanf("%d", &key) != 1) {
                break;
            }

            if (cache != NULL) {

                const char *result = get(cache, key);

                if (result != NULL) {
                    printf("%s\n", result);
                } else {
                    printf("NULL\n");
                }
            }

        } else if (strcmp(command, "exit") == 0) {
            break;
        }
    }

    destroyCache(cache);

    return 0;
}
