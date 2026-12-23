# Operating Systems Projects

[![build](https://github.com/RdvnUmt/os-projects/actions/workflows/build.yml/badge.svg)](https://github.com/RdvnUmt/os-projects/actions/workflows/build.yml)

Three Linux programs I wrote in C for an operating systems course (2025).

| Project | What does it do? | Topics |
|---|---|---|
| [database-service](database-service) | Searches a text file in parallel and sorts the matches by grade | `fork`, `pipe`, `mmap`, `dup2`, `execvp` |
| [process-scheduler](process-scheduler) | Simulates a priority-based CPU scheduler | threads, mutex, I/O queue, aging |
| [ferry-cross](ferry-cross) | Runs a five-car ferry and its cars concurrently | threads, semaphores, mutex |

Run `make` in each folder to build. You need Linux and gcc. Code comments are in Turkish.

## database-service

```bash
./database_service input.txt output.txt 4 Computer-Science
```

Arguments: input file, output file, number of search processes, keyword.

```
input (mmap) ─┬─ worker 1 ─┐
              ├─ worker 2 ─┼─ pipe ── sort -k5 -n ── output.txt ── wc -l
              └─ worker N ─┘
```

The file is mapped into memory and its lines are split evenly between the processes. Each one searches its own lines, ignoring case, and writes the matches to a shared pipe. `sort` orders the result by the fifth column (the grade), and `wc` prints the number of lines. The names in `input.txt` are sample data.

## process-scheduler

```bash
./process_scheduler processes.txt
```

Each input line is a process: `PID, arrival time, total CPU time, CPU burst, I/O time, priority`. A lower number means a higher priority.

- The process with the highest priority runs first. If there is a tie, the one with less time remaining goes first.
- When a process finishes its CPU burst, it waits for I/O. A separate thread tracks the waiting processes.
- For every 100 ms a process waits in the ready queue, its priority goes up by one (aging). This keeps low-priority processes from starving.

```
[Clock: 0] PID 1 arrived
[Clock: 0] PID 1 moved to READY queue
[Clock: 0] Scheduler dispatched PID 1 (Pr: 2, Rm: 100) for 25 ms burst
...
[Clock: 25] PID 1 blocked for I/O for 5 ms
[Clock: 25] Scheduler dispatched PID 2 (Pr: 1, Rm: 30) for 10 ms burst
```

## ferry-cross

```bash
./ferry_cross
```

Cars arrive at random intervals of 0 to 1 second, and each one is a separate thread. The ferry leaves once five cars are on board, reaches the other side three seconds later, and takes no new cars until everyone has left. Four semaphores keep boarding, filling, leaving and emptying in order. The program runs for about 60 seconds.

```
[Clock : 2.2798] Car 5 entered the ferry
[Clock : 2.2798] Ferry leaves the dock
[Clock : 5.2799] Ferry arrives to new dock
[Clock : 5.2800] Car 1 left the ferry
```
