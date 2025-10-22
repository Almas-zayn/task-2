
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>

#define WAL_FILE "wal.log"
#define STORE_FILE "store.db"

ssize_t write_all(int fd, const void *buf, size_t count)
{
    size_t written = 0;
    const char *p = buf;
    while (written < count)
    {
        ssize_t n = write(fd, p + written, count - written);
        if (n < 0)
        {
            if (errno == EINTR)
                continue;
            return -1;
        }
        written += n;
    }
    return written;
}

// append INSERT to WAL
int wal_append_insert(const char *key, const char *value)
{
    int fd = open(WAL_FILE, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0)
    {
        perror("open wal");
        return -1;
    }

    char buf[512];
    int len = snprintf(buf, sizeof(buf), "INSERT %s %s\n", key, value);
    if (write_all(fd, buf, len) != len)
    {
        perror("write wal");
        close(fd);
        return -1;
    }
    close(fd);
    return 0;
}

// append DELETE to WAL
int wal_append_delete(const char *key)
{
    int fd = open(WAL_FILE, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0)
    {
        perror("open wal");
        return -1;
    }

    char buf[256];
    int len = snprintf(buf, sizeof(buf), "DELETE %s\n", key);
    if (write_all(fd, buf, len) != len)
    {
        perror("write wal");
        close(fd);
        return -1;
    }
    close(fd);
    return 0;
}

// replay WAL and rebuild store.db
int wal_replay()
{
    int fd = open(WAL_FILE, O_RDONLY);
    if (fd < 0)
    {
        perror("open wal for read");
        return -1;
    }

    char *data = malloc(8192);
    ssize_t n = read(fd, data, 8192);
    if (n < 0)
    {
        perror("read wal");
        close(fd);
        free(data);
        return -1;
    }
    close(fd);
    data[n] = '\0';

    char *keys[200];
    char *vals[200];
    int count = 0;

    char *line = strtok(data, "\n");
    while (line)
    {
        if (strncmp(line, "INSERT", 6) == 0)
        {
            char key[128], val[128];
            if (sscanf(line, "INSERT %127s %127s", key, val) == 2)
            {
                int found = 0;
                for (int i = 0; i < count; i++)
                {
                    if (strcmp(keys[i], key) == 0)
                    {
                        strcpy(vals[i], val);
                        found = 1;
                        break;
                    }
                }
                if (!found && count < 200)
                {
                    keys[count] = strdup(key);
                    vals[count] = strdup(val);
                    count++;
                }
            }
        }
        else if (strncmp(line, "DELETE", 6) == 0)
        {
            char key[128];
            if (sscanf(line, "DELETE %127s", key) == 1)
            {
                for (int i = 0; i < count; i++)
                {
                    if (strcmp(keys[i], key) == 0)
                    {
                        free(keys[i]);
                        free(vals[i]);
                        for (int j = i; j < count - 1; j++)
                        {
                            keys[j] = keys[j + 1];
                            vals[j] = vals[j + 1];
                        }
                        count--;
                        break;
                    }
                }
            }
        }
        line = strtok(NULL, "\n");
    }

    int sfd = open(STORE_FILE, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (sfd < 0)
    {
        perror("open store");
        free(data);
        return -1;
    }

    for (int i = 0; i < count; i++)
    {
        char buf[256];
        int len = snprintf(buf, sizeof(buf), "%s = %s\n", keys[i], vals[i]);
        write_all(sfd, buf, len);
        free(keys[i]);
        free(vals[i]);
    }

    close(sfd);
    free(data);
    return 0;
}

// -------------------------
// Dynamic Main
// -------------------------
int main()
{
    char cmd[32];
    char key[128];
    char val[128];

    while (1)
    {
        printf("\n==== WAL Key-Value Store ====\n");
        printf("1. Insert/Update Key-Value\n");
        printf("2. Delete Key\n");
        printf("3. Replay WAL (build store.db)\n");
        printf("4. Exit\n");
        printf("Enter choice: ");
        fflush(stdout);

        if (!fgets(cmd, sizeof(cmd), stdin))
            break;
        int choice = atoi(cmd);

        switch (choice)
        {
        case 1:
            printf("Enter key: ");
            fflush(stdout);
            if (!fgets(key, sizeof(key), stdin))
                break;
            key[strcspn(key, "\n")] = 0;

            printf("Enter value: ");
            fflush(stdout);
            if (!fgets(val, sizeof(val), stdin))
                break;
            val[strcspn(val, "\n")] = 0;

            if (wal_append_insert(key, val) == 0)
                printf("Logged INSERT %s %s\n", key, val);
            break;

        case 2:
            printf("Enter key to delete: ");
            fflush(stdout);
            if (!fgets(key, sizeof(key), stdin))
                break;
            key[strcspn(key, "\n")] = 0;

            if (wal_append_delete(key) == 0)
                printf("Logged DELETE %s\n", key);
            break;

        case 3:
            printf("Replaying WAL -> %s\n", STORE_FILE);
            if (wal_replay() == 0)
                printf("Replay complete! Check %s\n", STORE_FILE);
            break;

        case 4:
            printf("Exiting...\n");
            return 0;

        default:
            printf("Invalid choice.\n");
            break;
        }
    }
    return 0;
}
