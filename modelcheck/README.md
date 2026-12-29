# Model checking

ThreadSanitizer checks the executions that happened to run. A model checker
explores **every** execution the C++ memory model allows, for a small program.
These programs include `include/mpsc/queue.hpp` directly, so the code that is
checked is the code that ships.

| Program | What must hold in every execution |
|---|---|
| `mc_delivery.cpp` | Every node arrives exactly once, each producer's nodes in order, no data race on the payload |
| `mc_batch.cpp` | A batch racing a single push arrives complete, in order and uninterrupted |
| `mc_reuse.cpp` | Reusing a node is safe under the documented rule, and unsafe one step earlier |
| `mc_hidden_push.cpp` | Expected to fail: finds the execution that shows the queue is not linearizable |

The script also weakens each memory ordering in turn and requires a failure.
That shows two things: the checks can detect mistakes, and every acquire and
release in `push`, `push_batch` and `pop` is necessary.

## Running it

```bash
sudo apt install -y git cmake g++ clang llvm llvm-dev libffi-dev zlib1g-dev libzstd-dev
git clone --branch v0.20.0 https://github.com/MPI-SWS/genmc.git ~/genmc
cmake -S ~/genmc -B ~/genmc/build -DCMAKE_BUILD_TYPE=Release
cmake --build ~/genmc/build -j4      # takes a while
scripts/run_model_check.sh ~/genmc/build/bin/genmc
```

GenMC 0.20.0 needs LLVM 19 to 22 and a C++20 compiler (g++ 14 or newer).

## Result (GenMC 0.20.0, LLVM 19.1.1)

```
== 1. The queue as written: must pass
ok    delivery, 2 producers x 2                      rc11  pass  96 executions
ok    delivery, 2 producers x 3                      rc11  pass  1280 executions
ok    delivery, 3 producers x 1                      rc11  pass  48 executions
ok    push_batch racing a push                       rc11  pass  17 executions
ok    node reuse, following the rule                 rc11  pass  37 executions
ok    delivery, 2 producers x 2                      imm   pass  96 executions
ok    delivery, 2 producers x 3                      imm   pass  1280 executions
ok    delivery, 3 producers x 1                      imm   pass  48 executions
ok    push_batch racing a push                       imm   pass  17 executions
ok    node reuse, following the rule                 imm   pass  37 executions
== 2. Things queue.hpp says are not allowed or not true: must fail
ok    node reused too early                          rc11  fail  Safety violation!
ok    reuse does happen in the passing run           rc11  fail  Safety violation!
ok    claim: a completed push is visible             rc11  fail  Safety violation!
== 3. Each memory ordering weakened in turn: must fail
ok    push exchange without acquire                  rc11  fail  Safety violation!
ok    push exchange without release                  rc11  fail  Safety violation!
ok    push link relaxed                              rc11  fail  Non-atomic race!
ok    pop load relaxed                               rc11  fail  Non-atomic race!
ok    batch exchange without acquire                 rc11  fail  Safety violation!
ok    batch exchange without release                 rc11  fail  Safety violation!
ok    batch link relaxed                             rc11  fail  Non-atomic race!

ALL AS EXPECTED
```

`rc11` is the repaired C++11 memory model and `imm` is a weaker one that covers
what compilers may do for hardware such as ARM and POWER.

## What this does not show

- **It is bounded:** at most 3 producers and 6 pushes. Bugs in lock-free queues
  usually appear with very few threads, but that is experience, not a proof.
- **It assumes the memory model.** It does not test a compiler or a CPU. The
  TSan tests and the x86-64 and AArch64 CI runs cover that side.
- **It says nothing about speed.**
