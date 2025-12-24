#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define SIZE 20

struct PCB
{
    int pid;
    char name[20];
    int cpuBurst;
    int ioStart;
    int ioDuration;

    int executedTime;
    int ioRemaining;
    int finishTime;
    int killed;
    struct PCB *next;
};

void enqueue(struct PCB **front, struct PCB **rear, struct PCB *node);
struct PCB *dequeue(struct PCB **front, struct PCB **rear);
struct PCB *removeByPID(struct PCB **front, int pid);

void hashInsert(struct PCB *hashTable[], struct PCB *p)
{
    int index = p->pid % SIZE;

    while (hashTable[index] != NULL)
    {
        index = (index + 1) % SIZE;
    }
    hashTable[index] = p;
}

struct PCB *hashGet(struct PCB *hashTable[], int pid)
{
    int index = pid % SIZE;
    int start = index;

    while (hashTable[index] != NULL)
    {
        if (hashTable[index]->pid == pid)
        {
            return hashTable[index];
        }
        index = (index + 1) % SIZE;
        if (index == start)
            break;
    }
    return NULL;
}

void enqueue(struct PCB **front, struct PCB **rear, struct PCB *node)
{
    node->next = NULL;

    if (*rear == NULL)
    {
        *front = *rear = node;
    }
    else
    {
        (*rear)->next = node;
        *rear = node;
    }
}

struct PCB *dequeue(struct PCB **front, struct PCB **rear)
{
    if (*front == NULL)
    {
        return NULL;
    }

    struct PCB *temp = *front;

    (*front) = (*front)->next;
    if (*front == NULL)
    {
        *rear = NULL;
    }
    temp->next = NULL;
    return temp;
}

struct PCB *removeByPID(struct PCB **front, int pid)
{
    struct PCB *temp = *front;
    struct PCB *prev = NULL;

    while (temp != NULL)
    {
        if (temp->pid == pid)
        {
            if (prev == NULL)
            {
                *front = temp->next;
            }
            else
            {
                prev->next = temp->next;
            }
            temp->next = NULL;
            return temp;
        }
        prev = temp;
        temp = temp->next;
    }
    return NULL;
}

void applyKillEvents(
    int currentTime,
    int killCount,
    int killPid[],
    int killTime[],
    int killApplied[],
    struct PCB **running,
    struct PCB **readyFront, struct PCB **readyRear,
    struct PCB **waitFront, struct PCB **waitRear,
    struct PCB **termFront, struct PCB **termRear,
    struct PCB *hashTable[])
{
    for (int i = 0; i < killCount; i++)
    {

        if (killApplied[i] == 1 || killTime[i] != currentTime)
            continue;

        int pid = killPid[i];
        struct PCB *p = hashGet(hashTable, pid);

        if (p == NULL)
        {
            killApplied[i] = 1;
            continue;
        }
        if (p->executedTime >= p->cpuBurst || p->killed == 1)
        {
            killApplied[i] = 1;
            continue;
        }

        if (*running != NULL && (*running)->pid == pid)
        {
            struct PCB *toKill = *running;
            *running = NULL;

            toKill->killed = 1;
            toKill->finishTime = currentTime;
            toKill->next = NULL;
            removeByPID(readyFront, pid);
            removeByPID(waitFront, pid);

            enqueue(termFront, termRear, toKill);
            killApplied[i] = 1;

            continue;
        }
        struct PCB *found = removeByPID(readyFront, pid);
        if (found != NULL)
        {
            found->killed = 1;
            found->finishTime = currentTime;
            found->next = NULL;
            removeByPID(waitFront, pid);

            enqueue(termFront, termRear, found);
            killApplied[i] = 1;
            continue;
        }
        found = removeByPID(waitFront, pid);
        if (found != NULL)
        {
            found->killed = 1;
            found->finishTime = currentTime;
            found->next = NULL;

            enqueue(termFront, termRear, found);
            killApplied[i] = 1;
            continue;
        }
    }
}

void updateIOQueue(
    struct PCB **waitFront, struct PCB **waitRear,
    struct PCB **readyFront, struct PCB **readyRear,
    int currentTime)
{
    struct PCB *curr = *waitFront;
    struct PCB *prev = NULL;

    while (curr != NULL)
    {

        curr->ioRemaining--;
        if (curr->ioRemaining <= 0)
        {
            struct PCB *finishedIO = curr;

            if (prev == NULL)
            {
                *waitFront = curr->next;
                curr = *waitFront;
            }
            else
            {
                prev->next = curr->next;
                curr = prev->next;
            }

            finishedIO->next = NULL;
            enqueue(readyFront, readyRear, finishedIO);
        }
        else
        {
            prev = curr;
            curr = curr->next;
        }
    }

    *waitRear = NULL;
    struct PCB *t = *waitFront;
    while (t != NULL)
    {
        if (t->next == NULL)
            *waitRear = t;
        t = t->next;
    }
}

void printTerminated(struct PCB *termFront)
{
    printf("\n\n========================= FINAL RESULTS =========================\n");
    printf("PID\tName\tCPU\tI/O\tTurnaround\tWaiting\tStatus\n");
    printf("----------------------------------------------------------------\n");

    struct PCB *p = termFront;

    while (p != NULL)
    {
        if (p->killed == 1)
        {
            printf("%d\t%s\t%d\t%d\tKILLED at %d\t-\tKILLED\n",
                   p->pid, p->name, p->cpuBurst, p->ioDuration, p->finishTime);
        }
        else
        {
            int turnaround = p->finishTime + 1;
            int waiting = turnaround - p->cpuBurst - p->ioDuration;

            if (waiting < 0)
                waiting = 0;

            printf("%d\t%s\t%d\t%d\t%d\t\t%d\tOK\n",
                   p->pid, p->name, p->cpuBurst, p->ioDuration,
                   turnaround, waiting);
        }

        p = p->next;
    }
    printf("================================================================\n");
}

void freeMemory(struct PCB *hashTable[], struct PCB *termFront)
{
    struct PCB *p = termFront;
    while (p != NULL)
    {
        struct PCB *temp = p;
        p = p->next;
        free(temp);
    }

    for (int i = 0; i < SIZE; i++)
    {
        hashTable[i] = NULL;
    }
}

int main()
{
    struct PCB *hashTable[SIZE];
    for (int i = 0; i < SIZE; i++)
    {
        hashTable[i] = NULL;
    }
    struct PCB *readyFront = NULL, *readyRear = NULL;
    struct PCB *waitFront = NULL, *waitRear = NULL;
    struct PCB *termFront = NULL, *termRear = NULL;

    char line[100];

    int killCount = 0;
    int killPid[50];
    int killTime[50];

    printf("Enter processes (format: <name> <pid> <cpu_burst> <io_start> <io_duration>)\n");
    printf("Enter KILL events (format: KILL <pid> <time>)\n");
    printf("End input with Ctrl+Z \n\n");

    while (fgets(line, sizeof(line), stdin))
    {

        line[strcspn(line, "\n")] = 0;

        if (line[0] == '\0')
            continue;

        if (strncmp(line, "KILL", 4) == 0)
        {
            int pid, time;
            sscanf(line, "KILL %d %d", &pid, &time);

            killPid[killCount] = pid;
            killTime[killCount] = time;
            killCount++;

            printf("KILL EVENT: terminate PID %d at time %d\n", pid, time);
            continue;
        }

        char name[20];
        int pid;
        int cpuBurst;
        char ioStartStr[10], ioDurationStr[10];

        if (sscanf(line, "%s %d %d %s %s", name, &pid, &cpuBurst, ioStartStr, ioDurationStr) != 5)
        {
            printf("Error parsing line: %s\n", line);
            continue;
        }

        int ioStart, ioDuration;
        if (strcmp(ioStartStr, "-") == 0)
            ioStart = -1;
        else
            ioStart = atoi(ioStartStr);

        if (strcmp(ioDurationStr, "-") == 0)
            ioDuration = 0;
        else
            ioDuration = atoi(ioDurationStr);

        struct PCB *newNode = (struct PCB *)malloc(sizeof(struct PCB));
        if (newNode == NULL)
        {
            printf("Memory allocation failed!\n");
            exit(1);
        }

        newNode->pid = pid;
        strcpy(newNode->name, name);
        newNode->cpuBurst = cpuBurst;
        newNode->ioStart = ioStart;
        newNode->ioDuration = ioDuration;

        newNode->executedTime = 0;
        newNode->ioRemaining = 0;
        newNode->finishTime = 0;
        newNode->killed = 0;
        newNode->next = NULL;

        hashInsert(hashTable, newNode);
        enqueue(&readyFront, &readyRear, newNode);

        printf("PROCESS ADDED: %s (PID:%d) CPU:%d IO_start:%d IO_duration:%d\n",
               name, pid, cpuBurst, ioStart, ioDuration);
    }

    int time = 0;
    struct PCB *running = NULL;
    int killApplied[50] = {0};

    while (readyFront != NULL || waitFront != NULL || running != NULL)
    {
        applyKillEvents(
            time,
            killCount,
            killPid,
            killTime,
            killApplied,
            &running,
            &readyFront, &readyRear,
            &waitFront, &waitRear,
            &termFront, &termRear,
            hashTable);

        updateIOQueue(&waitFront, &waitRear, &readyFront, &readyRear, time);

        if (running == NULL && readyFront != NULL)
        {
            running = dequeue(&readyFront, &readyRear);
            if (running != NULL)
            {
            }
        }

        if (running != NULL)
        {

            running->executedTime++;

            if (running->executedTime == running->cpuBurst)
            {

                running->finishTime = time;
                enqueue(&termFront, &termRear, running);
                running = NULL;
            }
            else if (running->ioStart >= 0 &&
                     running->executedTime == running->ioStart)
            {

                running->ioRemaining = running->ioDuration;
                enqueue(&waitFront, &waitRear, running);
                running = NULL;
            }
        }
        else
        {
            printf("CPU: IDLE\n");
        }

        if (running != NULL)

            time++;
    }

    printTerminated(termFront);

    freeMemory(hashTable, termFront);

    return 0;
}