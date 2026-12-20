# cumhis



## Abstract

Some play with oneTBB: compute the cumulative histogram of a vector of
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

The binaries are left in the repository and run natively. cumhis-simple
has no dependencies; cumhis-parallel needs libtbb12 on the host
(`apt install libtbb12` on Debian) or can be run inside the same image.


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
    # cumhis-parallel: 10000000 numbers, 4 bins, parallel, 8 threads, 9.83664 ms

`--threads` caps the workers (0, the default, uses all cores);
`--threads 1` runs the sequential path, the same algorithm as
cumhis-simple, as an in-binary baseline.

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
- `--threads 1` runs the sequential algorithm inside cumhis-parallel,
  so the crossover where parallel starts to pay can be measured on the
  same binary. Letting the program pick one of the two at runtime is
  the next step (it needs its own sweep of measurements).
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
