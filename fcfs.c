#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <errno.h>
#include <ctype.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

#define NAME_SIZE 50
#define LINE_SIZE 200
#define TOKEN_SIZE 64
#define MAX_TOKENS 8

#define MAX_PROCESSES 100
#define MAX_KILL_EVENTS 100
#define MAX_PID 999999
#define MAX_BURST 10000
#define MAX_IO_VALUE 10000
#define MAX_KILL_TIME 100000

#define LINE_OK 1
#define LINE_EOF 0
#define LINE_TOO_LONG -1

#define TOKEN_TOO_LONG -1
#define TOKEN_TOO_MANY -2

#ifndef TICK_MS
#define TICK_MS 1000
#endif

typedef enum
{
    READY = 0,
    RUNNING = 1,
    WAITING = 2,
    TERMINATED = 3
} State;

typedef struct PCB
{
    char name[NAME_SIZE];
    int pid;
    int burst;
    int io_start;
    int io_duration;
    State state;
    int executed;
    int io_used;
    int io_done;
    int io_end_time;
    int io_begin_time;
    int turnaround;
    int completion;
    int waiting;
    int killed;
} PCB;

typedef struct HashMap
{
    int capacity;
    PCB **table;
} HashMap;

typedef struct QueueNode
{
    PCB *process;
    struct QueueNode *next;
} QueueNode;

typedef struct Queue
{
    QueueNode *front;
    QueueNode *rear;
} Queue;

typedef struct KillEvent
{
    int pid;
    int time;
    int processed;
} KillEvent;

PCB *processes;
KillEvent *events;
HashMap map;
Queue ready, waiting, terminated;

int n = 0, k = 0;

int isBlank(char c)
{
    return c == ' ' || c == '\t';
}

int equalsIgnoreCase(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0')
    {
        if (toupper((unsigned char)*a) != toupper((unsigned char)*b))
            return 0;

        a++;
        b++;
    }

    return *a == '\0' && *b == '\0';
}

int validateInteger(const char input[])
{
    int i = 0;

    if (input[0] == '\0')
        return 0;

    if (input[i] == '-' || input[i] == '+')
        i++;

    if (input[i] == '\0')
        return 0;

    while (input[i] != '\0')
    {
        if (input[i] < '0' || input[i] > '9')
            return 0;

        i++;
    }

    return 1;
}

int stringToInteger(const char input[], int *value)
{
    char *end;
    long number;

    if (!validateInteger(input))
        return 0;

    errno = 0;
    number = strtol(input, &end, 10);

    if (errno == ERANGE)
        return 0;

    if (end == input || *end != '\0')
        return 0;

    if (number < INT_MIN || number > INT_MAX)
        return 0;

    *value = (int)number;

    return 1;
}

int readLine(char buf[], int size)
{
    size_t len;

    if (fgets(buf, size, stdin) == NULL)
        return LINE_EOF;

    len = strlen(buf);

    if (len > 0 && buf[len - 1] == '\n')
    {
        buf[len - 1] = '\0';
        len--;
    }
    else if (!feof(stdin))
    {

        int ch = getchar();

        if (ch != '\n' && ch != EOF)
        {
            while (ch != '\n' && ch != EOF)
                ch = getchar();

            return LINE_TOO_LONG;
        }
    }

    if (len > 0 && buf[len - 1] == '\r')
        buf[len - 1] = '\0';

    return LINE_OK;
}

int getLine(char line[])
{
    int status = readLine(line, LINE_SIZE);

    if (status == LINE_EOF)
    {
        printf("\nInput ended unexpectedly (EOF). Exiting.\n");
        exit(1);
    }

    if (status == LINE_TOO_LONG)
    {
        printf("Error: line is too long (max %d characters). "
               "Please try again.\n", LINE_SIZE - 1);
        return 0;
    }

    return 1;
}

int tokenizeLine(const char *line, char tokens[][TOKEN_SIZE], int maxTokens)
{
    int count = 0;
    int i = 0;

    while (line[i] != '\0')
    {
        int len = 0;

        while (isBlank(line[i]))
            i++;

        if (line[i] == '\0')
            break;

        if (count >= maxTokens)
            return TOKEN_TOO_MANY;

        while (line[i] != '\0' && !isBlank(line[i]))
        {
            if (len >= TOKEN_SIZE - 1)
                return TOKEN_TOO_LONG;

            tokens[count][len++] = line[i++];
        }

        tokens[count][len] = '\0';
        count++;
    }

    return count;
}

int reportTokenProblem(int count)
{
    if (count == TOKEN_TOO_LONG)
    {
        printf("Error: a field is too long (max %d characters per field).\n",
               TOKEN_SIZE - 1);
        return 1;
    }

    if (count == TOKEN_TOO_MANY)
    {
        printf("Error: too many fields on this line.\n");
        return 1;
    }

    if (count == 0)
    {
        printf("Error: input cannot be empty.\n");
        return 1;
    }

    return 0;
}

int parseBounded(const char *token, const char *label,
                 int min, int max, int *out)
{
    int value;

    if (!validateInteger(token))
    {
        printf("Error: %s '%s' is not a valid whole number.\n",
               label, token);
        return 0;
    }

    if (!stringToInteger(token, &value))
    {
        printf("Error: %s '%s' is too large or too small.\n",
               label, token);
        return 0;
    }

    if (value < min || value > max)
    {
        printf("Error: %s must be between %d and %d (got %d).\n",
               label, min, max, value);
        return 0;
    }

    *out = value;

    return 1;
}

int checkName(const char *name)
{
    int i = 0;
    size_t len = strlen(name);

    if (len == 0)
    {
        printf("Error: process name cannot be empty.\n");
        return 0;
    }

    if (len > NAME_SIZE - 1)
    {
        printf("Error: process name is too long (max %d characters).\n",
               NAME_SIZE - 1);
        return 0;
    }

    while (name[i] != '\0')
    {
        if (!((name[i] >= 'A' && name[i] <= 'Z') ||
              (name[i] >= 'a' && name[i] <= 'z')))
        {
            printf("Error: process name '%s' must contain only "
                   "letters (A-Z, a-z).\n", name);
            return 0;
        }

        i++;
    }

    return 1;
}

int readCount(const char *prompt, const char *label, int min, int max)
{
    char line[LINE_SIZE];
    char tokens[MAX_TOKENS][TOKEN_SIZE];
    int count;
    int value;

    while (1)
    {
        printf("%s", prompt);

        if (!getLine(line))
            continue;

        count = tokenizeLine(line, tokens, MAX_TOKENS);

        if (reportTokenProblem(count))
            continue;

        if (count != 1)
        {
            printf("Error: enter only one number.\n");
            continue;
        }

        if (!parseBounded(tokens[0], label, min, max, &value))
            continue;

        return value;
    }
}

int hashFunction(int pid, int capacity)
{
    return (pid % capacity + capacity) % capacity;
}

void initHashMap(HashMap *map, int capacity)
{
    map->capacity = capacity;
    map->table = calloc(capacity, sizeof(PCB *));

    if (!map->table)
    {
        printf("Memory allocation failed.\n");
        exit(1);
    }
}

void insert(HashMap *map, PCB *p)
{
    int index = hashFunction(p->pid, map->capacity);

    for (int i = 0; i < map->capacity; i++)
    {
        int pos = (index + i) % map->capacity;

        if (map->table[pos] == NULL)
        {
            map->table[pos] = p;
            return;
        }
    }

    printf("Hashmap is full.\n");
    exit(1);
}

PCB *search(HashMap *map, int pid)
{
    int index = hashFunction(pid, map->capacity);

    for (int i = 0; i < map->capacity; i++)
    {
        int pos = (index + i) % map->capacity;

        if (map->table[pos] == NULL)
            return NULL;

        if (map->table[pos]->pid == pid)
            return map->table[pos];
    }

    return NULL;
}

void initQueue(Queue *q)
{
    q->front = q->rear = NULL;
}

int isEmpty(Queue *q)
{
    return q->front == NULL;
}

void enqueue(Queue *q, PCB *p)
{
    QueueNode *newnode = malloc(sizeof(QueueNode));

    if (!newnode)
    {
        printf("Memory allocation failed.\n");
        exit(1);
    }

    newnode->process = p;
    newnode->next = NULL;

    if (isEmpty(q))
    {
        q->front = q->rear = newnode;
    }
    else
    {
        q->rear->next = newnode;
        q->rear = newnode;
    }
}

PCB *dequeue(Queue *q)
{
    if (isEmpty(q))
        return NULL;

    QueueNode *temp = q->front;
    PCB *p = temp->process;

    q->front = q->front->next;

    if (q->front == NULL)
        q->rear = NULL;

    free(temp);

    return p;
}

void removeProcess(Queue *q, int pid)
{
    QueueNode *current = q->front;
    QueueNode *prev = NULL;

    while (current)
    {
        if (current->process->pid == pid)
        {
            if (prev == NULL)
                q->front = current->next;
            else
                prev->next = current->next;

            if (current == q->rear)
                q->rear = prev;

            free(current);
            return;
        }

        prev = current;
        current = current->next;
    }
}

void clearQueue(Queue *q)
{
    while (!isEmpty(q))
        dequeue(q);
}

void terminateProcess(PCB *p, Queue *terminated,
                      int time, int killed)
{
    if (p->state == TERMINATED)
        return;

    if (p->state == WAITING && !p->io_done)
    {
        p->io_used = time - p->io_begin_time;

        if (p->io_used > p->io_duration)
            p->io_used = p->io_duration;

        if (p->io_used < 0)
            p->io_used = 0;
    }

    p->state = TERMINATED;
    p->killed = killed;
    p->completion = time;
    p->turnaround = time;
    p->waiting = p->turnaround - p->executed;

    enqueue(terminated, p);

    printf("[TIME %d] PID %d (%s) %s\n",
           time, p->pid, p->name,
           killed ? "KILLED" : "COMPLETED");
}

void completeIO(Queue *waiting, Queue *ready, int time)
{
    QueueNode *current = waiting->front;
    QueueNode *prev = NULL;

    while (current)
    {
        PCB *p = current->process;
        QueueNode *next = current->next;

        if (p->io_end_time <= time)
        {
            if (prev == NULL)
                waiting->front = next;
            else
                prev->next = next;

            if (current == waiting->rear)
                waiting->rear = prev;

            free(current);

            p->io_done = 1;
            p->io_used = p->io_duration;
            p->state = READY;

            enqueue(ready, p);

            printf("[TIME %d] PID %d (%s) I/O COMPLETED\n",
                   time, p->pid, p->name);
        }
        else
        {
            prev = current;
        }

        current = next;
    }
}

void readOneProcess(PCB *p)
{
    char line[LINE_SIZE];
    char tokens[MAX_TOKENS][TOKEN_SIZE];
    int count;
    int pid, burst, ioStart, ioDuration;
    int startIsDash, durationIsDash;

    while (1)
    {
        if (!getLine(line))
            continue;

        count = tokenizeLine(line, tokens, MAX_TOKENS);

        if (reportTokenProblem(count))
            continue;

        if (count != 5)
        {
            printf("Error: expected exactly 5 fields "
                   "(Name PID CPU_Burst IO_Start IO_Duration), got %d.\n",
                   count);
            continue;
        }

        if (!checkName(tokens[0]))
            continue;

        if (!parseBounded(tokens[1], "PID", 1, MAX_PID, &pid))
            continue;

        if (!parseBounded(tokens[2], "CPU burst", 1, MAX_BURST, &burst))
            continue;

        startIsDash = (strcmp(tokens[3], "-") == 0);
        durationIsDash = (strcmp(tokens[4], "-") == 0);

        if (startIsDash != durationIsDash)
        {
            printf("Error: IO_Start and IO_Duration must either both be "
                   "'-' (no I/O) or both be numbers.\n");
            continue;
        }

        if (startIsDash)
        {
            ioStart = 0;
            ioDuration = 0;
        }
        else
        {
            if (!parseBounded(tokens[3], "I/O start",
                              0, MAX_IO_VALUE, &ioStart))
                continue;

            if (!parseBounded(tokens[4], "I/O duration",
                              0, MAX_IO_VALUE, &ioDuration))
                continue;
        }

        if (ioDuration > 0 && ioStart >= burst)
        {
            printf("Error: I/O start (%d) must be less than the CPU "
                   "burst (%d).\n", ioStart, burst);
            continue;
        }

        if (ioDuration == 0 && ioStart != 0)
        {
            printf("Note: I/O duration is 0, so I/O start is ignored.\n");
            ioStart = 0;
        }

        if (search(&map, pid) != NULL)
        {
            printf("Error: PID %d is already used by another process.\n",
                   pid);
            continue;
        }

        strcpy(p->name, tokens[0]);
        p->pid = pid;
        p->burst = burst;
        p->io_start = ioStart;
        p->io_duration = ioDuration;

        return;
    }
}

void inputProcesses()
{
    n = readCount("Enter number of processes: ",
                  "Number of processes", 1, MAX_PROCESSES);

    processes = calloc(n, sizeof(PCB));

    if (!processes)
    {
        printf("Memory allocation failed.\n");
        exit(1);
    }

    initHashMap(&map, 2 * n + 1);

    printf("\nEnter process details:\n");
    printf("Name PID CPU_Burst IO_Start IO_Duration\n");
    printf("\n");

    for (int i = 0; i < n; i++)
    {
        PCB *p = &processes[i];

        readOneProcess(p);

        p->state = READY;
        p->executed = 0;
        p->io_used = 0;
        p->io_done = (p->io_duration == 0);
        p->io_begin_time = -1;
        p->io_end_time = -1;
        p->turnaround = 0;
        p->completion = 0;
        p->waiting = 0;
        p->killed = 0;

        insert(&map, p);

        if (p->io_start == 0 && p->io_duration > 0)
        {
            p->state = WAITING;
            p->io_begin_time = 0;
            p->io_end_time = p->io_duration;

            enqueue(&waiting, p);
        }
        else
        {
            enqueue(&ready, p);
        }
    }
}

int isDuplicateKill(int pid, int time, int filled)
{
    for (int i = 0; i < filled; i++)
    {
        if (events[i].pid == pid && events[i].time == time)
            return 1;
    }

    return 0;
}

void readOneKillEvent(KillEvent *e, int filled)
{
    char line[LINE_SIZE];
    char tokens[MAX_TOKENS][TOKEN_SIZE];
    int count;
    int pid, time;

    while (1)
    {
        if (!getLine(line))
            continue;

        count = tokenizeLine(line, tokens, MAX_TOKENS);

        if (reportTokenProblem(count))
            continue;

        if (count != 3)
        {
            printf("Error: expected exactly 3 fields "
                   "(KILL PID TIME), got %d.\n", count);
            continue;
        }

        if (!equalsIgnoreCase(tokens[0], "KILL"))
        {
            printf("Error: command must be KILL (got '%s').\n", tokens[0]);
            continue;
        }

        if (!parseBounded(tokens[1], "PID", 1, MAX_PID, &pid))
            continue;

        if (search(&map, pid) == NULL)
        {
            printf("Error: no process with PID %d exists.\n", pid);
            continue;
        }

        if (!parseBounded(tokens[2], "Kill time", 0, MAX_KILL_TIME, &time))
            continue;

        if (isDuplicateKill(pid, time, filled))
        {
            printf("Error: kill event for PID %d at time %d "
                   "was already entered.\n", pid, time);
            continue;
        }

        e->pid = pid;
        e->time = time;
        e->processed = 0;

        return;
    }
}

void inputKillEvents()
{
    k = readCount("\nEnter number of kill events: ",
                  "Number of kill events", 0, MAX_KILL_EVENTS);

    events = calloc(k > 0 ? k : 1, sizeof(KillEvent));

    if (!events)
    {
        printf("Memory allocation failed.\n");
        exit(1);
    }

    printf("Enter kill events (KILL PID TIME):\n");

    for (int i = 0; i < k; i++)
        readOneKillEvent(&events[i], i);
}

void delayTick()
{
#ifdef _WIN32
    Sleep(TICK_MS);
#else
    usleep((useconds_t)TICK_MS * 1000);
#endif
}

void simulateFCFS()
{
    int time = 0;
    int active = n;
    PCB *running = NULL;

    printf("\n========== SIMULATION STARTED ==========\n");

    while (active > 0)
    {
        for (int i = 0; i < k; i++)
        {
            if (events[i].processed ||
                events[i].time != time)
                continue;

            events[i].processed = 1;

            PCB *p = search(&map, events[i].pid);

            if (p == NULL || p->state == TERMINATED)
                continue;

            if (running == p)
                running = NULL;

            removeProcess(&ready, p->pid);
            removeProcess(&waiting, p->pid);

            terminateProcess(p, &terminated, time, 1);
            active--;
        }

        completeIO(&waiting, &ready, time);

        if (running == NULL)
        {
            running = dequeue(&ready);

            if (running != NULL)
            {
                running->state = RUNNING;

                printf("[TIME %d] PID %d RUNNING\n",
                       time, running->pid);
            }
        }

        if (running != NULL)
        {
            PCB *p = running;

            p->executed++;

            printf("[TIME %d-%d] CPU: PID %d, %d/%d\n",
                   time, time + 1, p->pid,
                   p->executed, p->burst);

            if (p->executed >= p->burst)
            {
                running = NULL;

                terminateProcess(p, &terminated,
                                 time + 1, 0);

                active--;
            }
            else if (!p->io_done &&
                     p->io_duration > 0 &&
                     p->executed == p->io_start)
            {
                running = NULL;
                p->state = WAITING;

                p->io_begin_time = time + 1;
                p->io_end_time = p->io_begin_time +
                                 p->io_duration;

                enqueue(&waiting, p);
            }
        }

        delayTick();
        time++;
    }
}

void display()
{
    PCB *p;

    printf("\n%-8s %-15s %-8s %-8s %-15s %-12s %-10s\n",
           "PID", "NAME", "CPU", "IO",
           "STATUS", "TURNAROUND", "WAITING");

    while ((p = dequeue(&terminated)) != NULL)
    {
        char status[32];

        if (p->killed)
            sprintf(status, "KILLED at %d", p->completion);
        else
            strcpy(status, "OK");

        printf("%-8d %-15s %-8d %-8d %-15s %-12d %-10d\n",
               p->pid, p->name, p->burst, p->io_used,
               status, p->turnaround, p->waiting);
    }
}

int main()
{
    initQueue(&ready);
    initQueue(&waiting);
    initQueue(&terminated);

    inputProcesses();
    inputKillEvents();

    simulateFCFS();

    display();

    clearQueue(&ready);
    clearQueue(&waiting);
    clearQueue(&terminated);

    free(map.table);
    free(processes);
    free(events);

    return 0;
}
