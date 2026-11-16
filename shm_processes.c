#define _GNU_SOURCE
#include  <stdio.h>
#include  <stdlib.h>
#include  <sys/types.h>
#include  <sys/ipc.h>
#include  <sys/shm.h>
#include <unistd.h>
#include <sys/wait.h>
#include <time.h>
#include <signal.h>
#include <sys/mman.h>
#include <semaphore.h>

typedef struct{
  int BankAccount;
  sem_t mutex;
} SharedData;
static volatile sig_atomic_t running = 1;
void stop_process(int signal_number){
  (void)signal_number;
  running = 0;
}
void DearOldDad(SharedData *shared){
  int localBalance = 0;
  srand((unsigned int)(time(NULL) ^ getpid()));
  while (running){
    sleep(rand() % 6);
    if (!running){
      break;
    }
    printf("Dear Old Dad: Attempting to Check Balance\n");
    if (rand() % 2 == 0){
      if (localBalance < 100){
        sem_wait(&shared-> mutex);
        localBalance = shared->BankAccount;
        int amount = rand() % 101;
        if (rand() % 2 == 0){
          localBalance += amount;
          printf("Dear old Dad: Deposits $%d / Balance = $%d\n", amount, localBalance);
          shared->BankAccount = localBalance;
        }else{
          printf("Dear old Dad: Doesn't have any money to give\n");
        }
        sem_post(&shared->mutex);
      }else{
        printf("Dear Old Dad: Last Checking Balance = $%d\n", localBalance);
      }
      fflush(stdout);
    }
  }
}
void PoorStudent(SharedData * shared){
  int localBalance = 0;
  srand((unsigned int)(time(NULL) ^ getpid()));
  while (running){
    sleep(rand() % 6);
    if (!running){
      break;
    }
    printf("Poor Student: Attempting to Check Balance\n");
    if (rand() % 2 == 0){
      sem_wait(&shared->mutex);
      localBalance = shared->BankAccount;
      int need = rand() % 51;
      printf("Poor Student needs $%d\n", need);
      if (need <= localBalance){
        localBalance -= need;
        printf("Poor Student: Withdraws $%d / Balance = $%d\n", need, localBalance);
      }
      else{
        printf("Poor Student: Not Enough Cash ($%d)\n", localBalance);
      }
      shared->BankAccount = localBalance;
      sem_post(&shared->mutex);
    }
    else{
      printf("Poor Student: Last Checking Balance = $%d\n", localBalance);
    }
    fflush(stdout);
  }
}
int main(void){
  setbuf(stdout, NULL);
  signal(SIGINT, stop_process);
  signal(SIGTERM, stop_process);
  SharedData *shared = mmap(NULL, sizeof(SharedData), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  if (shared == MAP_FAILED){
    perror("mmap");
    return 1;
  }
  shared->BankAccount = 0;
  if (sem_init(&shared->mutex, 1, 1) == -1){
    perror("sem_init");
    munmap(shared, sizeof(SharedData));
    return 1;
  }
  pid_t pid = fork();
  if (pid < 0){
    perror("fork");
    sem_destroy(&shared->mutex);
    munmap(shared, sizeof(SharedData));
    return 1;
  }
  if (pid == 0){
    PoorStudent(shared);
    munmap(shared, sizeof(SharedData));
    return 0;
  }
  DearOldDad(shared);
  kill(pid, SIGTERM);
  waitpid(pid, NULL, 0);
  sem_destroy(&shared->mutex);
  munmap(shared, sizeof(SharedData));
  return 0;
}