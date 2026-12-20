# cumhis



## Abstract

Some play with oneTBB: compute the cumulative histogram of a vector of
integers. This repository starts with the sequential reference
(`cumhis-simple`) and the input generator (`cumhis-gen`); the parallel
oneTBB version will be checked against them for correctness and
performance.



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

The binary is left in the repository and runs natively.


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
- Compilation in docker (`mfisherman/onetbb`) instead of installing the
  toolchain on the host: the same image will build the parallel oneTBB
  version later (oneTBB lives at /opt/onetbb inside it).


## AI usage

The prompts used can be found in `PROMPT.md`.

AI never commits on this repo, just produces or modifices code. I check the code, curate and commit.

### Models & tools

- Gemini-Heli (web): Transform assignment pdf into markdown
- GLM-5.3-Flash (opencode): Interaction 1: the sequential reference cumhis-simple.cpp, the generator cumhis-gen, the docker build cumhis-build and the README usage
