
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

#define MAX_THREADS 10
#define MAX_N 100000
#define MAX_CAPACITY 1000

int *buffer;
int *input;

int capacity;
int N, P, C;

int front = 0;
int rear = 0;
int count = 0;

int producedCount = 0;
int consumedCount = 0;
int finishedProducers = 0;

long long totalSum = 0;

pthread_mutex_t mutex;
pthread_cond_t notFull;
pthread_cond_t notEmpty;

typedef struct
{
    int start;
    int end;
} ThreadData;

int getInt(const char *message, int min, int max)
{
    int value;
    char extra;

    while (1)
    {
        printf("%s", message);

        if (scanf("%d", &value) != 1)
        {
            printf("Invalid input. Enter an integer.\n");

            int ch;
            while ((ch = getchar()) != '\n' && ch != EOF)
            {
            }

            continue;
        }

        if (value < min || value > max)
        {
            printf("Enter value between %d and %d\n", min, max);
            continue;
        }

        return value;
    }
}

void initializeBuffer(int size)
{
    capacity = size;

    buffer = malloc(capacity * sizeof(int));

    if (buffer == NULL)
    {
        printf("Memory allocation failed\n");
        exit(1);
    }

    front = 0;
    rear = 0;
    count = 0;

    pthread_mutex_init(&mutex, NULL);
    pthread_cond_init(&notFull, NULL);
    pthread_cond_init(&notEmpty, NULL);
}



void insert(int value)
{
    pthread_mutex_lock(&mutex);

    while (count == capacity)
    {
        pthread_cond_wait(&notFull, &mutex);
    }

    buffer[rear] = value;

    rear = (rear + 1) % capacity;

    count++;
    producedCount++;

    pthread_cond_signal(&notEmpty);

    pthread_mutex_unlock(&mutex);
}



int removeElement(int *value)
{
    pthread_mutex_lock(&mutex);

    while (count == 0 && finishedProducers < P)
    {
        pthread_cond_wait(&notEmpty, &mutex);
    }

    if (count == 0 && finishedProducers == P)
    {
        pthread_mutex_unlock(&mutex);
        return 0;
    }

    *value = buffer[front];

    front = (front + 1) % capacity;

    count--;

    consumedCount++;
    totalSum += *value;

    pthread_cond_signal(&notFull);

    pthread_mutex_unlock(&mutex);

    return 1;
}



void *produce(void *arg)
{
    ThreadData *data = (ThreadData *)arg;

    for (int i = data->start; i < data->end; i++)
    {
        insert(input[i]);
    }

    pthread_mutex_lock(&mutex);

    finishedProducers++;

    if (finishedProducers == P)
    {
        pthread_cond_broadcast(&notEmpty);
    }

    pthread_mutex_unlock(&mutex);

    return NULL;
}



void *consume(void *arg)
{
    int value;

    while (removeElement(&value))
    {
        
    }

    return NULL;
}



void destroyBuffer()
{
    free(buffer);

    pthread_mutex_destroy(&mutex);
    pthread_cond_destroy(&notFull);
    pthread_cond_destroy(&notEmpty);
}


int main()
{
    N = getInt("Enter total elements: ", 1, MAX_N);

    P = getInt("Enter number of producers: ", 1, MAX_THREADS);

    C = getInt("Enter number of consumers: ", 1, MAX_THREADS);

    capacity = getInt("Enter buffer capacity: ", 1, MAX_CAPACITY);

    input = malloc(N * sizeof(int));

    if (input == NULL)
    {
        printf("Memory allocation failed\n");
        return 1;
    }

    printf("Enter %d positive elements:\n", N);

    for (int i = 0; i < N; i++)
    {
        input[i] = getInt("Element: ", 1, 2147483647);
    }

    initializeBuffer(capacity);

    pthread_t producers[MAX_THREADS];
    pthread_t consumers[MAX_THREADS];

    ThreadData producerData[MAX_THREADS];

  

    for (int i = 0; i < C; i++)
    {
        if (pthread_create(&consumers[i], NULL, consume, NULL) != 0)
        {
            printf("Consumer thread creation failed\n");
            exit(1);
        }
    }



    for (int i = 0; i < P; i++)
    {
        producerData[i].start = (i * N) / P;
        producerData[i].end = ((i + 1) * N) / P;

        if (pthread_create(&producers[i], NULL, produce,
                           &producerData[i]) != 0)
        {
            printf("Producer thread creation failed\n");
            exit(1);
        }
    }

    for (int i = 0; i < P; i++)
    {
        pthread_join(producers[i], NULL);
    }

   

    for (int i = 0; i < C; i++)
    {
        pthread_join(consumers[i], NULL);
    }

    printf("\nTotal elements consumed: %d\n", consumedCount);
    printf("Sum of elements: %lld\n", totalSum);

    destroyBuffer();

    free(input);

    return 0;
}
