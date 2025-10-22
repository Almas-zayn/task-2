
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>

#define WAL_FILE "wal.log"

typedef struct
{
    char *keys[200];
    int count;
} KeyList;

int key_exists(KeyList *kl, const char *key)
{
    for (int i = 0; i < kl->count; i++)
    {
        if (strcmp(kl->keys[i], key) == 0)
            return 1;
    }
    return 0;
}

void add_key(KeyList *kl, const char *key)
{
    if (!key_exists(kl, key) && kl->count < 200)
    {
        kl->keys[kl->count++] = strdup(key);
    }
}

int main()
{
    int fd = open(WAL_FILE, O_RDONLY);
    if (fd < 0)
    {
        perror("open wal.log");
        return 1;
    }

    // Read the entire WAL into memory
    char *buf = malloc(8192);
    ssize_t n = read(fd, buf, 8192);
    if (n < 0)
    {
        perror("read wal");
        close(fd);
        free(buf);
        return 1;
    }
    close(fd);
    buf[n] = '\0';

    int insert_count = 0, update_count = 0, delete_count = 0;
    KeyList seen_inserts = {.count = 0}; // Track keys already inserted
    KeyList affected = {.count = 0};     // Track all affected keys

    // Tokenize by newline
    char *line = strtok(buf, "\n");
    while (line)
    {
        char op[16], key[128], value[128] = {0};
        int parts = sscanf(line, "%15s %127s %127s", op, key, value);

        if (parts >= 2)
        {
            if (strcmp(op, "INSERT") == 0)
            {
                if (key_exists(&seen_inserts, key))
                {
                    // Treat as UPDATE if same key inserted again
                    update_count++;
                }
                else
                {
                    insert_count++;
                    add_key(&seen_inserts, key);
                }
                add_key(&affected, key);
            }
            else if (strcmp(op, "UPDATE") == 0)
            {
                update_count++;
                add_key(&affected, key);
                add_key(&seen_inserts, key); // Mark it as existing
            }
            else if (strcmp(op, "DELETE") == 0)
            {
                delete_count++;
                add_key(&affected, key);
            }
        }

        line = strtok(NULL, "\n");
    }

    // Print summary
    printf("\n===== WAL Summary Report =====\n");
    printf("Inserts : %d\n", insert_count);
    printf("Updates : %d\n", update_count);
    printf("Deletes : %d\n", delete_count);
    printf("Total unique keys affected : %d\n", affected.count);
    printf("------------------------------\n");
    for (int i = 0; i < affected.count; i++)
    {
        printf("%d. %s\n", i + 1, affected.keys[i]);
        free(affected.keys[i]);
    }

    // Cleanup
    for (int i = 0; i < seen_inserts.count; i++)
        free(seen_inserts.keys[i]);
    free(buf);

    return 0;
}
