#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HASH_TABLE_SIZE 2003
#define MAX_DATA_LENGTH 100
#define MAX_COMMAND_LENGTH 20
#define MAX_INPUT_LENGTH 99

typedef struct Node {
    int key;
    char data[MAX_DATA_LENGTH];
    struct Node *previous;
    struct Node *next;
} Node;

typedef struct HashEntry {
    int key;
    Node *node;
    struct HashEntry *next;
} HashEntry;

typedef struct LRUCache {
    int capacity;
    int currentSize;
    Node *head;
    Node *tail;
    HashEntry *hashTable[HASH_TABLE_SIZE];
} LRUCache;

unsigned int calculateHash(int key) {
    return (unsigned int)key % HASH_TABLE_SIZE;
}

HashEntry *findHashEntry(LRUCache *cache, int key) {
    unsigned int index = calculateHash(key);
    HashEntry *currentEntry = cache->hashTable[index];

    while (currentEntry != NULL) {
        if (currentEntry->key == key) {
            return currentEntry;
        }

        currentEntry = currentEntry->next;
    }

    return NULL;
}

int insertHashEntry(LRUCache *cache, int key, Node *node) {
    unsigned int index = calculateHash(key);

    HashEntry *newEntry = malloc(sizeof(HashEntry));

    if (newEntry == NULL) {
        return 0;
    }

    newEntry->key = key;
    newEntry->node = node;
    newEntry->next = cache->hashTable[index];

    cache->hashTable[index] = newEntry;

    return 1;
}

void deleteHashEntry(LRUCache *cache, int key) {
    unsigned int index = calculateHash(key);

    HashEntry *currentEntry = cache->hashTable[index];
    HashEntry *previousEntry = NULL;

    while (currentEntry != NULL) {
        if (currentEntry->key == key) {
            if (previousEntry == NULL) {
                cache->hashTable[index] = currentEntry->next;
            } else {
                previousEntry->next = currentEntry->next;
            }

            free(currentEntry);
            return;
        }

        previousEntry = currentEntry;
        currentEntry = currentEntry->next;
    }
}

void insertAtHead(LRUCache *cache, Node *newNode) {
    newNode->previous = NULL;
    newNode->next = cache->head;

    if (cache->head != NULL) {
        cache->head->previous = newNode;
    }

    cache->head = newNode;

    if (cache->tail == NULL) {
        cache->tail = newNode;
    }
}

void removeNode(LRUCache *cache, Node *targetNode) {
    if (targetNode->previous != NULL) {
        targetNode->previous->next = targetNode->next;
    } else {
        cache->head = targetNode->next;
    }

    if (targetNode->next != NULL) {
        targetNode->next->previous = targetNode->previous;
    } else {
        cache->tail = targetNode->previous;
    }

    targetNode->previous = NULL;
    targetNode->next = NULL;
}

void moveToHead(LRUCache *cache, Node *targetNode) {
    if (cache->head == targetNode) {
        return;
    }

    removeNode(cache, targetNode);
    insertAtHead(cache, targetNode);
}

LRUCache *createCache(int capacity) {
    if (capacity <= 0) {
        return NULL;
    }

    LRUCache *cache = calloc(1, sizeof(LRUCache));

    if (cache == NULL) {
        return NULL;
    }

    cache->capacity = capacity;

    return cache;
}

char *get(LRUCache *cache, int key) {
    if (cache == NULL) {
        return NULL;
    }

    HashEntry *foundEntry = findHashEntry(cache, key);

    if (foundEntry == NULL) {
        return NULL;
    }

    Node *foundNode = foundEntry->node;

    moveToHead(cache, foundNode);

    return foundNode->data;
}

void put(LRUCache *cache, int key, const char *data) {
    if (cache == NULL || data == NULL ||
        strlen(data) >= MAX_DATA_LENGTH) {
        return;
    }

    HashEntry *existingEntry = findHashEntry(cache, key);

    if (existingEntry != NULL) {
        Node *existingNode = existingEntry->node;

        strcpy(existingNode->data, data);

        moveToHead(cache, existingNode);

        return;
    }

    Node *newNode = malloc(sizeof(Node));

    if (newNode == NULL) {
        return;
    }

    newNode->key = key;
    strcpy(newNode->data, data);
    newNode->previous = NULL;
    newNode->next = NULL;

    if (!insertHashEntry(cache, key, newNode)) {
        free(newNode);
        return;
    }

    insertAtHead(cache, newNode);
    cache->currentSize++;

    if (cache->currentSize > cache->capacity) {
        Node *leastRecentlyUsedNode = cache->tail;

        removeNode(cache, leastRecentlyUsedNode);
        deleteHashEntry(cache, leastRecentlyUsedNode->key);

        free(leastRecentlyUsedNode);

        cache->currentSize--;
    }
}

void destroyCache(LRUCache *cache) {
    if (cache == NULL) {
        return;
    }

    Node *currentNode = cache->head;

    while (currentNode != NULL) {
        Node *nextNode = currentNode->next;

        free(currentNode);

        currentNode = nextNode;
    }

    for (int index = 0; index < HASH_TABLE_SIZE; index++) {
        HashEntry *currentEntry = cache->hashTable[index];

        while (currentEntry != NULL) {
            HashEntry *nextEntry = currentEntry->next;

            free(currentEntry);

            currentEntry = nextEntry;
        }
    }

    free(cache);
}

void processCommands() {
    LRUCache *cache = NULL;

    char command[MAX_COMMAND_LENGTH];
    char data[MAX_DATA_LENGTH];

    int key;
    int capacity;

    while (scanf("%19s", command) == 1) {
        if (strcmp(command, "createCache") == 0) {
            if (scanf("%d", &capacity) != 1) {
                break;
            }

            destroyCache(cache);
            cache = createCache(capacity);
        }

        else if (strcmp(command, "put") == 0) {
            if (scanf("%d %99s", &key, data) != 2) {
                break;
            }

            put(cache, key, data);
        }

        else if (strcmp(command, "get") == 0) {
            if (scanf("%d", &key) != 1) {
                break;
            }

            char *result = get(cache, key);

            printf("%s\n", result != NULL ? result : "NULL");
        }

        else if (strcmp(command, "exit") == 0) {
            break;
        }
    }

    destroyCache(cache);
}

int main() {
    processCommands();

    return EXIT_SUCCESS;
}
