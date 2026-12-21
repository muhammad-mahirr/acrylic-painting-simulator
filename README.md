# Acrylic Painting Simulator

An Operating Systems project written in C for Linux. Four artists paint one acrylic artwork together, and the program uses real OS tools to keep them organised: **processes, threads, semaphores and a mutex**.

> Group project: CSE325 Operating System · East West University
> Language: C (POSIX threads) · Platform: Linux · Developed and tested on **Ubuntu running in Oracle VirtualBox**, compiled with GCC

**Demo video:** [Watch here](https://drive.google.com/file/d/1W92alAKCoDKxaFTgxc5V6ShbHHkdh0R9/view?usp=sharing)

## What the program does

A studio paints one large artwork in three stages. The stages must happen in order, and inside the painting stage the four artists must also take turns, because an artist may start only when the previous section is completely dry.

| Stage | What happens | Time |
|---|---|---|
| **1. Preparation** | Shows process IDs, prepares canvas, brushes and paints, divides the artwork into 4 sections | 9 s |
| **2. Painting** | Four artist threads paint Sections 1 to 4 one after another, with a live progress board | 48 s |
| **3. Finishing** | Inspects the artwork, checks every section, applies final touches | 14 s |

A normal run takes about 73 seconds, because the work is simulated with `sleep()`.

## How the studio maps to the operating system

| In the painting studio | In the operating system |
|---|---|
| The whole painting job | Parent process (`main`) |
| Preparation, Painting, Finishing | Three child processes created with `fork()` |
| An artist | A POSIX thread (`pthread_create`) |
| Waiting for your turn | A thread blocked in `sem_wait()` |
| Handing over to the next artist | `sem_post()` on the next artist's semaphore |
| The progress board | Shared data in a critical section, guarded by a mutex |
| A stage reports done or failed | Exit status, read by the parent with `waitpid()` |
| Waiting for paint to dry | A timed wait with `sleep()` |

## Architecture

```mermaid
flowchart TD
    M["Main process<br/>main()"] -->|"fork() + waitpid()"| P1["Preparation<br/>child process"]
    M -->|"fork() + waitpid()"| P2["Painting<br/>child process"]
    M -->|"fork() + waitpid()"| P3["Finishing<br/>child process"]
    P2 --> A1["Artist 1<br/>thread"]
    P2 --> A2["Artist 2<br/>thread"]
    P2 --> A3["Artist 3<br/>thread"]
    P2 --> A4["Artist 4<br/>thread"]
    A1 -. "sem_post" .-> A2 -. "sem_post" .-> A3 -. "sem_post" .-> A4
```


The parent starts each stage only after the previous child has exited with a success status. If any stage fails, the program stops and later stages do not run.

## OS concepts demonstrated

In short: **processes** split the job into stages, **threads** are the artists, **semaphores** control the order, and a **mutex** protects the shared data.

### 1. Process creation and control
`run_stage()` forks once per stage. The child runs the stage function and leaves with `_exit()`. The parent waits with `waitpid()` and checks `WIFEXITED` and `WEXITSTATUS`. Because the parent always waits, no zombie processes are left behind. `fflush(NULL)` is called before `fork()` so that buffered output is not copied into the child and printed twice.

A single function handles all three stages by taking the stage as a function pointer, `int (*stage_function)(void)`, which avoids writing the `fork()`/`waitpid()` code three times.

### 2. Multi-threading
`painting_stage()` creates four threads. Each gets its **own** `Artist` struct (`artist_id`, `section_id`), so no argument is shared. The structs live on the stack of `painting_stage()`, which returns only after `pthread_join()` has collected every thread, so the pointers never dangle.

### 3. Semaphores for ordering
The threads are created almost at the same moment, so the scheduler could run them in any order. A chain of semaphores forces the order:

```c
sem_t artist_turn[NUM_ARTISTS];   // artist_turn[0] starts at 1, the others at 0
```

Each artist begins with `sem_wait()` on its own semaphore and, after its section is dry, calls `sem_post()` on the next artist's. The semaphores are used for **signalling**, not for counting resources. Waiting threads sleep and use no CPU.

### 4. Mutex for the shared progress board
`section_status` and `completed_sections` are shared by all artist threads. Every update, and the printing of the board, happens inside `progress_mutex`:

```c
pthread_mutex_lock(&progress_mutex);
strcpy(section_status[section], "Completed");
completed_sections++;
display_progress();
pthread_mutex_unlock(&progress_mutex);
```

This prevents race conditions, lost updates on `completed_sections++` (which is read, add, write and not one step) and half-updated output. `sleep()` is always called **outside** the lock.

> Semaphores answer *whose turn is it?* The mutex answers *who may touch the shared data right now?* They solve two different problems.

### 5. Deadlock avoidance
A deadlock needs four conditions together. The design breaks them like this:

| Condition | How it is avoided |
|---|---|
| Mutual exclusion | Needed for the board, but the lock is held for only a few instructions |
| Hold and wait | Only one mutex, and no thread holds it while sleeping or waiting on a semaphore |
| No preemption | The lock is released after a very short, non-blocking section |
| Circular wait | Artist *n* waits only for Artist *n-1*, a straight chain with no cycle |

### 6. Interrupted system calls and cleanup
`sem_wait()` and `waitpid()` can return early with `EINTR` when a signal arrives. Both are wrapped in loops that retry on `EINTR` and report any other error. `pthread_create()` and `pthread_join()` return an error number instead of setting `errno`, so their errors are printed with `strerror()`. If `sem_init()` fails, the semaphores already created are destroyed first. If thread creation stops halfway, the threads that exist are still joined.

### 7. Processes versus threads
After `fork()` the child has its **own copy** of memory, so the parent only learns the result through the exit status. Threads inside the Painting process **share** global variables, which is why the board needs a mutex.

## Linux environment

I built and tested the whole project on **Ubuntu inside an Oracle VirtualBox virtual machine**, working from the terminal: writing the code, compiling with GCC and running it.

The program relies on several Linux and POSIX features:

- **Process and thread system calls:** `fork()`, `waitpid()`, `getpid()`, `getppid()` and `_exit()`, plus POSIX threads and semaphores from `<pthread.h>` and `<semaphore.h>`
- **Linking with `-pthread`** to use the threading library
- **ANSI escape codes** for colours, and `system("clear")` to reset the terminal
- **Exit statuses** (`EXIT_SUCCESS` / `EXIT_FAILURE`) as the only channel from child to parent

### Watch the processes and threads from another terminal

While the program is running, open a second terminal and look at it the way Linux does. During the Painting stage:

```bash
ps -eLf | grep [a]crylic_painting     # -L lists threads: one row per thread (LWP column)
ls /proc/<painting-pid>/task          # one entry per thread of that process
pstree -p                              # parent/child tree (install psmisc if missing)
```

I checked this on Linux: the Painting process shows **5 threads**, which are its main thread plus the four artist threads, and its parent is the main process. On Linux every thread gets its own ID from the same number space as process IDs, which is why the process ID jumps between the Painting and Finishing stages in the sample run.

## Build and run

The program needs **Linux (or another POSIX system), GCC and the POSIX threads library**. Run it in a terminal that supports ANSI colours and UTF-8.

### Option 1: Clone the repository (recommended)

```bash
git clone <your-repo-url>
cd <your-repo-folder>
make run
```

Or compile by hand:

```bash
gcc src/acrylic_painting.c -o acrylic_painting -pthread
./acrylic_painting
```

### Option 2: Copy and paste the code on any Linux terminal

You don't need to clone anything. Open `src/acrylic_painting.c` on GitHub, copy the whole code and create the file yourself:

```bash
nano acrylic_painting.c        # paste the code, then Ctrl+O, Enter, Ctrl+X
gcc acrylic_painting.c -o acrylic_painting -pthread
./acrylic_painting
```

This works on a real Linux machine, a virtual machine such as VirtualBox, or WSL on Windows.

### Option 3: An online C compiler (may work)

Many online compilers run Linux with GCC, so the code can compile there. It is not guaranteed, because:

- some limit run time, and this program runs for about 73 seconds
- some block `fork()` or threads
- some do not display colours or the logo correctly
- you need to be able to pass the `-pthread` flag

A Linux terminal is the reliable choice.

### Why it does not run natively on Windows (VS Code)

VS Code is only a text editor, so it is not the cause. The program uses Linux/POSIX features that normal Windows compilers (MinGW, MSVC) do not provide:

- `fork()` and `waitpid()`, with the headers `<sys/wait.h>` and `<sys/types.h>`
- `system("clear")`, which is a Linux command (Windows uses `cls`)
- POSIX semaphores (`<semaphore.h>`) and parts of `<unistd.h>`

On Windows you can still run it through **WSL** (and VS Code's *WSL* extension), a Linux virtual machine, or Docker.

The file also defines the logo functions inside `main()`. This is a **GCC extension** (nested functions), so compile with GCC and not Clang.

## Sample run

Screenshots from my Ubuntu virtual machine (the prompt shows the VirtualBox guest):

| Start and Preparation | Painting begins |
|:---:|:---:|
| <img src="screenshots/01-start-and-preparation.png" width="380"> | <img src="screenshots/02-painting-begins.png" width="375"> |

| Artists take turns | Finish |
|:---:|:---:|
| <img src="screenshots/03-artists-take-turns.png" width="380"> | <img src="screenshots/04-finish.png" width="370"> |

What to notice in the output:

- Every stage prints a **different process ID**, and Preparation prints its parent's ID, which equals the main process.
- Artists always paint in the order 1, 2, 3, 4, and "Paint is dry" for one section appears before the next artist starts.
- The progress board counts 1/4, 2/4, 3/4, 4/4 and always matches the real state.

## Project structure

```
.
├── src/
│   └── acrylic_painting.c     # the whole program
├── docs/
│   └── screenshots/           # output from a real run
├── Makefile
└── README.md
```

## Limitations and possible improvements

- **One artist at a time.** The turn is passed after the drying time. Posting the next semaphore right after painting would let Artist *n+1* paint while Section *n* dries, and then the mutex would be doing real work.
- **"In Progress" is never printed.** The board is displayed only after a section completes.
- **Fixed values.** The number of artists and the times are constants and could come from the command line.
- **Only success or failure** travels from child to parent. Pipes or shared memory could carry more detail.
- **Nested functions** in `main()` need GCC. Moving them above `main()` would make the code standard C.

## What I learned

- How to develop, build and debug a C program on Linux from the terminal, inside a VirtualBox VM
- How `fork()` and `waitpid()` run and check separate stages
- How threads share memory, and why that makes synchronization necessary
- How a chain of semaphores gives a fixed order whatever the scheduler does
- How to keep critical sections short and never sleep while holding a lock
- How to design waits that cannot form a cycle, and how to handle errors and clean up resources

## Author and team

Group project for **CSE325 Operating System**, Department of Computer Science and Engineering, East West University.

**Developed by [Md Mahir Hasan Shuvo](https://github.com/ADD_YOUR_USERNAME):** implementation, Linux setup (Ubuntu on VirtualBox), building and testing.

**Team members:** Ankita Saha, Md Jumratul Islam Rafi
