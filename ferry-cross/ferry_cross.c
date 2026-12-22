#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <semaphore.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#define FERRY_CAPACITY 5
#define TRAVEL_TIME 3
#ifndef PROGRAM_DURATION
#define PROGRAM_DURATION 60
#endif

sem_t sem_board;
sem_t sem_full;
sem_t sem_unboard;
sem_t sem_empty;

pthread_mutex_t mutex;

int cars_on_board = 0;
int car_counter = 0;
volatile bool program_running = true;
volatile bool generating_cars = true;

struct timeval start_time;

double get_clock(void) {
  struct timeval current_time;
  if (gettimeofday(&current_time, NULL) == -1) {
    perror("Error getting time");
    exit(1);
  }
  // saniyeler farkı + mikrosaniyeler farkı / 1000000
  return (double)(current_time.tv_sec - start_time.tv_sec) +
         (double)(current_time.tv_usec - start_time.tv_usec) / 1000000.0;
}

void *car_thread(void *arg) {
  int car_num = *((int *)arg);
  free(arg);

  if (sem_wait(&sem_board) == -1) {
    perror("Error waiting for sem_board");
    exit(1);
  }

  if (pthread_mutex_lock(&mutex) != 0) {
    perror("Error locking mutex");
    exit(1);
  }

  cars_on_board++;

  printf("[Clock : %.4f] Car %d entered the ferry\n", get_clock(), car_num);
  fflush(stdout);

  if (cars_on_board == FERRY_CAPACITY) {
    if (sem_post(&sem_full) == -1) {
      perror("Error posting to sem_full");
      exit(1);
    }
  }

  if (pthread_mutex_unlock(&mutex) != 0) {
    perror("Error unlocking mutex");
    exit(1);
  }

  if (sem_wait(&sem_unboard) == -1) {
    perror("Error waiting for sem_unboard");
    exit(1);
  }

  if (pthread_mutex_lock(&mutex) != 0) {
    perror("Error locking mutex");
    exit(1);
  }

  cars_on_board--;

  printf("[Clock : %.4f] Car %d left the ferry\n", get_clock(), car_num);
  fflush(stdout);

  if (cars_on_board == 0) {
    if (sem_post(&sem_empty) == -1) {
      perror("Error posting to sem_empty");
      exit(1);
    }
  }

  if (pthread_mutex_unlock(&mutex) != 0) {
    perror("Error unlocking mutex");
    exit(1);
  }

  return NULL;
}

void *ferry_thread(void *arg) {
  (void)arg;
  int i;

  printf("[Clock : %.4f] Ferry arrives to new dock\n", get_clock());
  fflush(stdout);

  while (program_running) {
    generating_cars = true;

    for (i = 0; i < FERRY_CAPACITY; i++) {
      if (sem_post(&sem_board) == -1) {
        perror("Error posting to sem_board");
        exit(1);
      }
    }

    if (sem_wait(&sem_full) == -1) {
      if (!program_running) {
        break;
      }
      perror("Error waiting for sem_full");
      exit(1);
    }

    // Süre, feribot dolmadan bittiyse beklemeden çık
    if (!program_running) {
      break;
    }

    generating_cars = false;

    printf("[Clock : %.4f] Ferry leaves the dock\n", get_clock());
    fflush(stdout);

    // Yeni dock'a giderken geçen süre
    sleep(TRAVEL_TIME);

    if (!program_running) {
      break;
    }

    printf("[Clock : %.4f] Ferry arrives to new dock\n", get_clock());
    fflush(stdout);

    for (i = 0; i < FERRY_CAPACITY; i++) {
      if (sem_post(&sem_unboard) == -1) {
        perror("Error posting to sem_unboard");
        exit(1);
      }
    }

    if (sem_wait(&sem_empty) == -1) {
      if (!program_running) {
        break;
      }
      perror("Error waiting for sem_empty");
      exit(1);
    }
  }

  return NULL;
}

// Araba threadlerini oluşturur
void *generator_thread(void *arg) {
  (void)arg;

  while (program_running) {
    if (generating_cars) {
      // 0 ile 1 saniye arasında rastgele bekleme (uniform distribution)
      int delay_us = rand() % 1000001;
      usleep(delay_us);

      if (generating_cars && program_running) {
        int *car_num = malloc(sizeof(int));
        if (car_num == NULL) {
          perror("Error allocating memory for car_num");
          exit(1);
        }
        *car_num = ++car_counter;

        pthread_t car;
        if (pthread_create(&car, NULL, car_thread, car_num) != 0) {
          perror("Error creating car thread");
          exit(1);
        }

        if (pthread_detach(car) != 0) {
          perror("Error detaching car thread");
          exit(1);
        }
      }
    } else {
      usleep(10000);
    }
  }

  return NULL;
}

int main(void) {
  pthread_t ferry, generator;

  srand((unsigned int)time(NULL));

  if (gettimeofday(&start_time, NULL) == -1) {
    perror("Error getting time");
    exit(1);
  }

  if (sem_init(&sem_board, 0, 0) == -1) {
    perror("Error initializing sem_board");
    exit(1);
  }

  if (sem_init(&sem_full, 0, 0) == -1) {
    perror("Error initializing sem_full");
    exit(1);
  }

  if (sem_init(&sem_unboard, 0, 0) == -1) {
    perror("Error initializing sem_unboard");
    exit(1);
  }

  if (sem_init(&sem_empty, 0, 0) == -1) {
    perror("Error initializing sem_empty");
    exit(1);
  }

  if (pthread_mutex_init(&mutex, NULL) != 0) {
    perror("Error initializing mutex");
    exit(1);
  }

  if (pthread_create(&ferry, NULL, ferry_thread, NULL) != 0) {
    perror("Error creating ferry thread");
    exit(1);
  }

  if (pthread_create(&generator, NULL, generator_thread, NULL) != 0) {
    perror("Error creating generator thread");
    exit(1);
  }

  sleep(PROGRAM_DURATION);

  program_running = false;

  // Feribot dolmayı ya da boşalmayı bekliyorsa uyandır, yoksa join hiç dönmez
  if (sem_post(&sem_full) == -1 || sem_post(&sem_empty) == -1) {
    perror("Error waking up ferry thread");
    exit(1);
  }

  if (pthread_join(ferry, NULL) != 0) {
    perror("Error joining ferry thread");
    exit(1);
  }

  if (pthread_join(generator, NULL) != 0) {
    perror("Error joining generator thread");
    exit(1);
  }

  if (sem_destroy(&sem_board) == -1) {
    perror("Error destroying sem_board");
  }

  if (sem_destroy(&sem_full) == -1) {
    perror("Error destroying sem_full");
  }

  if (sem_destroy(&sem_unboard) == -1) {
    perror("Error destroying sem_unboard");
  }

  if (sem_destroy(&sem_empty) == -1) {
    perror("Error destroying sem_empty");
  }

  if (pthread_mutex_destroy(&mutex) != 0) {
    perror("Error destroying mutex");
    exit(1);
  }

  return 0;
}
