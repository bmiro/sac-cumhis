# cumhis



## Abstract

Some play with parallel commputing and intel oneTBB.

When doing cummulative histograms sweetspot performace
comes when number distribtuion is uniform and number of bins
matches the number of threads (cores) no mater if the
device has 8 or 192 cores



compute the cumulative histogram of a vector of
integers. The sequential reference (`cumhis-simple`) and the input 
generator (`cumhis-gen`) came first; `cumhis-parallel` is the oneTBB
version, checked against the reference for correctness and measured
against it for performance.



## Assignment

A. Parallel patterns: "Parallel histograms" with Intel oneTBB library

Design and implement an algorithm that computes the cumulative histogram of a numerical vector.

### Example

**Input:**

* vector: `[0, 1, 1, 4, 5, 9]`
* B = `4` (number of bins)

---

So:

* **bins** = `[0, 2.5), [2.5, 5), [5, 7.5), [7.5, 10]`
* **Bins counts** = `[3, 1, 1, 1]`
* **Cumulative histogram** = `[3, 4, 5, 6]`

### Secondary goals:

* Develop a sequential implementation as a reference and use it to evaluate the correctness and performance of your parallel implementation.
* How does the distribution of the input data affect performance? Compare a uniform distribution with a skewed distribution in which 90% of the values fall into one bin and the remaining 10% are distributed uniformly among the other bins. Keep the input size, number of bins, and thread limit fixed for each comparison.
* How does the number of bins affect parallelism? Keep the input size fixed and vary the histogram granularity by changing the number of bins.
* Can the application decide when to run in parallel? Vary the input size to identify configurations in which parallel execution pays off. Use your measurements to design and implement a rule that selects the sequential or parallel version at runtime.

### Deliverable:

Include this project in a public repository (i.e. GitHub, Bitbucket, etc.). The Readme file should have technical information about the communication process.

Include the repository url in the "Task/Auladigital".


## Setup

Tested on Debian 13 with Docker 29. The compilation happens inside the
lab image `mfisherman/onetbb` (173MB: g++ and oneTBB included), so only
docker is needed on the host:

    ./cumhis-build

The binaries are left in the repository and run natively, carrying
their own oneTBB runtime: the build copies libtbb.so.12 next to them
and links cumhis-parallel with rpath $ORIGIN, so no host TBB and no
module are needed at run time.

Two more build ways for the other machines:

    ./cumhis-build --apptainer   # hosts without docker (same image)

    module load intel/2024.0.0 tbb/2022.0   # HPC clusters: Intel's compiler
    ./cumhis-build --intel                  # against the cluster's own libc

The cluster way exists because of the glibc rule: build with a libc no
newer than the oldest machine that must run the binary. The container
image's toolchain targets glibc 2.39 while OpenHPC clusters ship an
older libc (our binary asked for GLIBC_2.38 symbols the cluster does
not have), so there the build runs on the cluster itself: --intel uses
the module's icpx and bundles a libtbb.so.12 with matching headers.
Both are located by searching the module roots and their ancestors
(the oneAPI versioned trees, newest first, preferring a tree that has
both and ignoring the pstl_offload shims), so any module layout works
— even a runtime-only tbb module next to a full oneAPI install. The
container-built runtime (this laptop, any docker host) and the
cluster-built one share the libtbb.so.12 ABI but are not the same
build — keep that in mind when comparing absolute times across
machines.


## Usage

`cumhis-gen` generates the input numbers and `cumhis-simple` computes
the cumulative histogram. Both speak the same format: comma separated
integers, through stdin, a file or stdout.

The example of the assignment:

    echo "0,1,1,4,5,9" | ./cumhis-simple --bins 4
    # 3,4,5,6
    # cumhis-simple: 6 numbers, 4 bins, 0.000238 ms

From a file instead of stdin:

    ./cumhis-gen > numbers.csv
    ./cumhis-simple --file numbers.csv --bins 4
    # 250301,499560,749695,1000000
    # cumhis-simple: 1000000 numbers, 4 bins, 3.40358 ms

The time goes to stderr so stdout stays pipe-clean, and it measures
just the computation (min/max, counting and cumulation), ignoring the
load and parse of the input.

The skewed distribution of the assignment: 90% of the values in one
bin, the rest uniform among the other bins. It needs `--bins`, and the
bin receiving the 90% is chosen with `--target-bin` (bin 0 by
default):

    ./cumhis-gen --distribution skewed-90 --bins 4 --seed 7 | ./cumhis-simple --bins 4
    # 899861,933012,966644,1000000   (bin 0 has the 90% of the values)
    # cumhis-simple: 1000000 numbers, 4 bins, 3.84064 ms

Interesting defaults: min 0, max 100000, amount 1000000, 4 bins,
uniform distribution, and `--seed` for reproducible sequences.


### The parallel version

`cumhis-parallel` is the oneTBB implementation. Same input, same
output, same timed window as `cumhis-simple`, so both can be compared
directly: diff the stdout, race the stderr timings.

    echo "0,1,1,4,5,9" | ./cumhis-parallel --bins 4
    # 3,4,5,6

Correctness is a diff of both outputs over the same inputs:

    ./cumhis-gen --amount 10000000 --seed 5 > ten-million.csv
    diff <(./cumhis-parallel --file ten-million.csv) \
         <(./cumhis-simple --file ten-million.csv) && echo same
    # same

    ./cumhis-parallel --file ten-million.csv --bins 4
    # 2499507,5000594,7500484,10000000
    # cumhis-parallel: 10000000 numbers, 4 bins, parallel, 4 threads (auto), 10.2 ms

`--threads N` caps the workers; `--threads 0` (the default) is auto:
min(bins, cores) workers, the hypothesis under test that more workers
than bins do not pay — the timing line marks the auto choice, and the
sweep below measures it against every explicit limit. `--threads 1`
runs the sequential path, the same algorithm as cumhis-simple, as an
in-binary baseline.

Scaling of the parallel counting, 10M numbers, 4 bins, times in ms
(sequential reference: 34.0 uniform, 33.4 skewed):

|          | 1 thread | 2    | 4    | 8    |
|----------|----------|------|------|------|
| uniform  | 33.4     | 17.9 | 10.2 | 9.5  |
| skewed-90 | 33.4    | 17.5 | 10.3 | 9.8  |

Every thread counts separately into its own bins array and the copies
are combined once at the end: there is no shared counter, so the
skewed distribution costs the same as the uniform one (the answer to
"how does the distribution of the input data affect performance") and
parallelism pays up to the memory bandwidth, ~3.5x over the sequential
reference.


## Experiments

Two experiments answer the assignment questions. Every documented
command fits in ~10-15 minutes, and both machines share the same bins
list, 4,8,16,64,192,1024, so their charts line up. `cumhis-sweep` runs
the matrix and prints a CSV ready for plotting:

    label,size,distribution,bins,threads,effective,tag,ms

- `threads`: what was requested (a number, or `auto`)
- `effective`: the thread limit the binary reports on stderr — the
  auto choice, min(bins, cores), shows here
- `tag`: `sequential` or `parallel`; `ms`: the minimum computation
  time of `--repeats` runs (default 3)

Run the sweeps on an idle machine: the minimum of a few repeats absorbs
short noise, not a sustained background load. Each (size, distribution)
input is generated once with a fixed seed and reused by the whole
matrix; the skewed-90 input is generated with the largest bins of the
sweep so its 90% lands in the first bin of every bins value the program
runs with.

### Experiment 1 - the distribution, on the laptop

Uniform vs skewed-90 at the same size, bins and thread limits:

    ./cumhis-sweep --label laptop --sizes 10000000 \
        --bins 4,8,16,64,192,1024 --threads 1,2,4,8,auto \
        > laptop-distribution.csv          # ~6 min

Measured on this laptop, 10M numbers, 4 bins, times in ms (the bins=4
slice of the matrix; the same holds for every bins value of the sweep —
sequential, both inputs, lands in 34-36 ms from 4 to 1024 bins):

| thread limit    | uniform | skewed-90 |
|-----------------|---------|-----------|
| 1 (sequential)  | 33.4    | 33.4      |
| 2               | 17.9    | 17.5      |
| 4               | 10.2    | 10.3      |
| 8               | 9.5     | 9.8       |

Conclusion: **the distribution does not affect performance.** At every
thread limit and every bins value the skewed input costs the same as
the uniform one, within a few percent. Every thread counts into its
own bins array, so there is no shared counter to contend on: the
skewed-90 question is answered by construction, not by luck.

(This table comes from idle-machine runs. The laptop is a shared
machine: sweeps taken while the browser was busy inflated every number
by 30% or more, uniformly, which is exactly why the idle note is
there. The relative conclusion is robust either way.)

### Experiment 2 - laptop vs server, uniform

Uniform is the case that shows the parallel gain: experiment 1 already
proved the distribution does not matter. Same bins on both machines;
the laptop with its 8 threads, the server up to its 192.

    # laptop (~3 min)
    ./cumhis-sweep --label laptop --sizes 10000000 --distributions uniform \
        --bins 4,8,16,64,192,1024 --threads 1,2,4,8,auto \
        > laptop-uniform.csv

    # server: 2x AMD EPYC 9655, 192 cores with SMT disabled, 768GB RAM.
    # Build on the cluster with the Intel compiler (the container
    # toolchain targets a newer glibc than the cluster has):
    module load intel/2024.0.0 tbb/2022.0
    ./cumhis-build --intel

    python3 cumhis-sweep --label epyc --sizes 10000000 --distributions uniform \
        --bins 4,8,16,64,192,1024 --threads 1,2,4,8,16,32,64,96,192,auto \
        > epyc-10M.csv                                        # ~6 min

    python3 cumhis-sweep --label epyc --sizes 100000000 --distributions uniform \
        --bins 4,64,192 --threads 1,4,16,64,192 --repeats 1 \
        > epyc-100M.csv                                       # ~5 min

    python3 cumhis-sweep --label epyc --sizes 1000000000 --distributions uniform \
        --bins 4,192 --threads 1,32,192 --repeats 1 \
        > epyc-1G.csv                                         # ~15 min

    python3 cumhis-sweep --label epyc --bins 192 --threads 192,auto \
        --sizes 10000000 --distributions uniform \
        > epyc-perfect.csv            # the perfect match: bins == threads == 192

Notes for the server run:

- The 1G input is an 8GB file and parsing peaks around 3x the file
  size in RAM (~25GB); with 768GB that is comfortable, on the 16GB
  laptop stick to 10M.
- The server is 2 sockets (NUMA): the workers spread across both and
  the crossovers shift accordingly. 192 is the physical core count,
  384 the SMT logical count; auto would reach 384 only with bins >= 384,
  which is why the perfect match is run explicitly at 192.

What to plot from the CSVs:

- x = threads, one series per bins: the sweet spot per bins, laptop
  next to server.
- x = bins at a fixed thread limit: how the granularity behaves.
- the `auto` rows (effective = min(bins, cores)) against the best
  explicit cell of the same bins: the verdict on the auto hypothesis.

What to look for: whether the sweet spot sits at min(bins, cores) as
the auto rule assumes or keeps climbing with the thread limit until
each machine's memory bandwidth saturates (on the laptop it already
does, ~9.5ms for 10M numbers); and how much of the gain survives from
10M to 1G, where the parse and the memory footprint grow but the
compute stays bandwidth-bound.


## Design decisions

Documented within the code. The short version:

- The sequential reference is deliberately simple: one pass for min and
  max, one pass to count, one pass over the bins to cumulate. O(n)
  time, O(bins) memory. The three passes map directly onto the oneTBB
  primitives the parallel version will use (parallel_reduce,
  parallel_for and parallel_scan).
- The bins are placed with integer arithmetic:
  `(v - min) * bins / (max - min + 1)`. The range [min, max] holds
  max - min + 1 integers, this splits it evenly, always lands max on
  the last bin and avoids floating point boundary bugs. It is also why
  the assignment example shows a bin width of 2.5: the range 0..10
  divided into 4.
- cumhis-gen pins two values to min and max so the bins the program
  derives from the data are exactly the bins the generator used,
  whatever the amount.
- The three sequential passes map to oneTBB patterns: parallel_reduce
  (min and max, one pass for both), parallel_for (the counting) and
  parallel_scan (the cumulative over the bins).
- The parallel counting gives every thread its own bins array
  (enumerable_thread_specific): each thread counts separately into its
  own copy, the copies are combined once at the end and then the
  cumulative runs. No shared counter means no contention and no false
  sharing, so a skewed input costs the same as a uniform one.
- The default worker rule is auto and follows the memory system
  (the proved hypothesis): min(cores, max(4, ceil(n/CHUNK))) workers,
  with CHUNK = 262144 numbers (~2 MiB of int64, the per-core cache
  scale). The first hypothesis — matching bins, threads and physical
  cores — was refuted by the measurements: workers beyond the bins
  help (up to 3.3x on a coarse histogram, they are free: the counting
  is data-parallel over private state) and matching all physical cores
  overshoots (192 workers are 5-10% slower than 32-64 on the EPYC).
  The timing line marks the choice (`8 threads (auto)`) and --threads
  N stays the manual ground truth.
- A second runtime rule decides sequential versus parallel by input
  size: below 200000 numbers (the crossover measured on both test
  machines) the auto mode runs the sequential path, above it the
  parallel one with the worker rule above.
- `--threads 1` still runs the sequential path as the in-binary
  baseline.
- The practice is written up in `paper/` (two-column LaTeX, data and
  tables): the refuted hypothesis, the proved one — the sweet spot
  follows the memory system, not the bin count — and the four
  measurement axes with their charts.
- Compilation in docker (`mfisherman/onetbb`) instead of installing the
  toolchain on the host: the image builds both binaries (oneTBB lives
  at /opt/onetbb inside it) and the host only needs libtbb12 at
  runtime.


## AI usage

The prompts used can be found in `PROMPT.md`.

AI never commits on this repo, just produces or modifices code. I check the code, curate and commit.

### Models & tools

- Gemini-Heli (web): Transform assignment pdf into markdown
- GLM-5.3-Flash (opencode): Interaction 1: the sequential reference cumhis-simple.cpp, the generator cumhis-gen, the docker build cumhis-build and the README usage
- GLM-5.3-Flash (opencode): Interaction 2: the oneTBB parallel version cumhis-parallel.cpp (reduce, for with thread-local bins, scan), the build update and the scaling table
- GLM-5.3-Flash (opencode): Interaction 3: drop the --atomics variant and re-measure the scaling table without it
- GLM-5.3-Flash (opencode): Interaction 4: threads auto (min(bins, cores) as the hypothesis under test), streaming cumhis-gen, cumhis-build --apptainer, the cumhis-sweep matrix runner and the two-experiment protocol
