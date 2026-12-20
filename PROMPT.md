# sac-cumhis prompt log

This file keeps the prompt of the assignment plus the interactions that
shaped the implementation. The idea: with this file, an empty repository
and an AI coding agent, more or less the same implementation comes out.

## Guides

- Never commit, I'll commit when the code has been checked.

## Interaction 0 

Before touching the repository with a coding agent, I used a Gemini Carbon chat session to:

- Convert the original assignment PDF (`U12_PA_Histogram_TBB.pdf`) into Markdown so it could live inside `README.md`.
- Clarify the cumulative histogram definition and verify the assignment example (`[0, 1, 1, 4, 5, 9]` with `B = 4` -> bin counts `[3, 1, 1, 1]` -> cumulative `[3, 4, 5, 6]`).
- Explore random data distributions (`uniform`, `skewed-90`, and extra skewed/clustered distributions) to test cache locality and thread contention.
- Validate my 3-phase sequential pipeline (1. find `min`/`max`, 2. count bins in one pass clamping `x == max` to `B - 1`, 3. prefix sum over bins) and confirm how that same 3-phase flow maps to Intel oneTBB (`parallel_reduce` for `min`/`max`, `parallel_for` + `enumerable_thread_specific` private histograms vs. atomics for counting, and sequential loop / `parallel_scan` for the cumulative pass depending on `B`).
- Refine the prompt for Interaction 1 (fixing `.cpp` naming, lowering default generator size from `1_000_000_000` to `1_000_000` for practical text I/O, matching comma-separated `stdin`/`stdout` piping, and keeping file loading out of the benchmark timer).

- Generate this summary of my 0 interaction.

## Interaction 1 - Parameteres and problem

This is an assigment for the subject "Sitemes Actuals de Computació"
of the University of the Balearic Islands.

You can find the assigment within the README.md.

You can find relevat theory and execercies at:

- ../SAC_slides # Less relevant just base knowledge
- ../sac-paralell-programming-theory # Pdfs with theory
- ../AA_Parallel_Programming_Lab # Examples and exercicis realted 

You can also find another assignments at

- ../sac-sock-calc
- ../sac-restad
- ../sac-strike
- ../sac-ionize

Those assignments are relevat for you to see how I like the READMEs
to be written rather than code style as this assigment is in C++ 
instead of python.

The first thing is that I want is simple C++ implementation of the execice
as the assignment says:

> Develop a sequential implementation as a reference and use it to evaluate the correctness and performance of your parallel implementation.

This will be implemented in cumhis-simple.cpp

My guess is to:

- The script takes as an input a file containing a comma separated list of number with --file or stdin if no files and the paramter --bins defaulted to 4 
- Given the input array find the min and the max
- Min and max defines the range
- This range is separated into the number of bins
- With one pass on the calculate how many number fits on each bin by incrementing the number of number on each bin
- Then do a pass on the bins array and do de cumulative giving the final array.

Give a docker to compile this C++ in my machine.

I want to have the time it takes for the script ignoring the load of the array of numbers.

I want the numbers to be intergers

I want a simple script to generate sequences of random numbers giving as a parameter: min, max, amount, distribution, bins

I want to have as distribution options:

- uniform
- skewed-90

The skewed-90 is defined as the assignment

> Skewed distribution in which 90% of the values fall
into one bin and the remaining 10% are distributed uniformly among the other
bins.

bins is optional for most of the distributions, not for skewed-90

assume min default to 0, max default to 100_000, amount default to 1_000_000

Keep in mind that I would want to compile this with intel oneTBB later.

You can find instructions of how to compile it at ../AA_Parallel_Programming_Lab

So the outcome of this interaction must be:

- your opinon of the simple algorihtm
- cumhis-gen script to random generate the input numbers
- cumhis-simple code with the implementation of the algorithm
- docker to compile the cumhis-simple
- The README.md with the usage and example of how to do the simple test.
- The proper log of the consecuences of this inteartion in this file.

## Interaction 1 - outcome

Decisions taken while implementing the above:

- **My opinion on the simple algorithm**: it is the right reference.
  Two passes over the data (min/max, then counts) plus a trivial O(B)
  cumulative pass: O(n) time, O(B) memory, no floating point, and the
  three steps decompose exactly into the oneTBB patterns the parallel
  version will need (parallel_reduce for min/max, parallel_for for the
  counts, parallel_scan for the cumulative).
- **Bin convention**: integer arithmetic, idx = (v - min) * B /
  (max - min + 1). The example bin width of 2.5 is exactly the integer
  range 0..10 (max - min + 1) split into 4; max always falls in the
  last bin and there are no floating point boundary bugs to hunt when
  comparing sequential against parallel. Discussed and chosen over the
  literal w = (max - min) / B reading, which would give 2.25 in the
  example.
- **cumhis-simple**: reads comma separated integers from --file or
  stdin, --bins defaults to 4. Cumulative histogram CSV on stdout, one
  timing line on stderr (stdout stays pipe-clean); the clock runs
  around the computation only, so loading and parsing the array are
  ignored as requested. Values are int64.
- **cumhis-gen**: python3 standard library script. --min (0), --max
  (100000), --amount (1000000), --distribution uniform|skewed-90,
  --bins required for skewed-90, --target-bin (default 0) chooses which
  bin receives the 90%, --seed for reproducible sequences. It pins two
  values to min and max so the bins derived from the data match the
  generator bins even with small amounts.
- **Output format** (asked, both recommended options accepted):
  cumulative histogram on stdout, timing on stderr; no bin counts (they
  are derivable from the cumulative).
- **Docker** (asked, mfisherman/onetbb chosen): compilation runs inside
  the 173MB lab image (g++ 14 plus oneTBB at /opt/onetbb, which will
  also serve the parallel version) through the cumhis-build script;
  the compiler runs as the host user so the binary is not owned by
  root, and it runs natively on the host.
- **Files**: cumhis-simple.cpp, cumhis-gen, cumhis-build, README.md and
  this log. Nothing committed, as agreed.
- **Checked before delivery**: the assignment example gives 3,4,5,6;
  1M numbers take ~3.4ms of compute (34ms for 10M, linear); skewed-90
  lands 90% on the target bin (90% -> 899861/1000000) and follows
  --target-bin; same seed reproduces byte-identical sequences; every
  error path errors properly (empty input, bad token, bins < 1,
  unknown argument, missing file, skewed-90 without --bins,
  --target-bin out of range, bins exceeding the range).

## Interaction 2 - the parallel version

> "Now I would like a performant oneTBB version that I can paralelize."
>
> "Name the file cumhis-parallel"

Decisions:

- The file is cumhis-parallel.cpp (binary cumhis-parallel). Same CLI,
  output format and timed window as cumhis-simple so both are directly
  comparable: diff the stdout, race the stderr timings.
- The three passes of the reference become three oneTBB patterns:
  parallel_reduce (min and max in one pass), parallel_for accumulating
  into one bins array per thread via enumerable_thread_specific and
  combined once at the end (no shared counter, no atomics, no false
  sharing), and parallel_scan for the cumulative over the bins.
- --threads: 0 (default) all cores, N caps the workers with
  tbb::global_control, 1 runs the sequential path, the exact algorithm
  of cumhis-simple, as the in-binary baseline. --threads 1 with
  --atomics runs the atomic counters on one worker. The stderr line
  tags what ran: sequential, parallel or atomic.
- --atomics: global atomic counters, the naive parallelization, kept as
  an optional variant (off by default) to measure what the input
  distribution costs when every increment hits the same bin.
- The automatic sequential/parallel selection (assignment goal) is
  postponed to the next interaction, with its own measurement sweep.
  Today's numbers already frame it: parallel costs ~0.2-0.3ms of oneTBB
  pool setup on tiny inputs, still loses at 100k (0.44 vs 0.31ms) and
  wins 2.5x at 1M (1.45 vs 3.66ms).
- cumhis-build now compiles both binaries in one container run. The
  parallel one links the image oneTBB and runs natively thanks to the
  host libtbb12 (Debian 13 ships the same libtbb.so.12 ABI). Gotcha
  documented: -ltbb must come after the source file, Debian links with
  --as-needed and drops the library otherwise.
- Measured (10M numbers, 4 bins, 8 cores, ms): thread-local bins,
  uniform 33.3/17.5/10.2/9.6 (1/2/4/8 threads), skewed-90 identical
  (35.1/18.8/10.3/9.8): the distribution does not matter for the
  performant implementation because there is no shared counter. With
  atomics the same inputs do 61.9/131.2/151.3/138.1 uniform and
  61.6/155.2/170.7/178.7 skewed: more threads make it slower and the
  skew makes it worse. 1000 bins spreads the atomic contention (42ms
  at 8 threads) while the thread-local version stays at ~10ms.
- Checked before delivery: the outputs of the parallel, atomic and
  threads=1 paths match cumhis-simple exactly on the assignment
  example, uniform and skewed 1M, negatives, 1 bin, 1000 bins and
  single-value inputs; every error path errors properly (empty input,
  bad token, bins < 1, threads < 0, unknown argument, missing file).

## Interaction 3 - drop --atomics

> "Drop all the --atomic it makes no sense, the point of doing paralel
> is that each bin is counted saparetedly and at the end whe do the
> cumulative"

Decisions:

- --atomics is gone: the flag, the global-atomic-counters branch, the
  <atomic> include and the atomic tag. The stderr line tags just
  sequential or parallel, and --atomics now errors as an unknown
  argument.
- The parallel story stays as the interaction puts it: every thread
  counts separately into its own bins array, the thread-local arrays
  are combined once at the end and then the cumulative runs. No shared
  counter anywhere.
- The distribution question is answered with the remaining
  measurements alone: uniform and skewed-90 cost the same
  (33.4/17.9/10.2/9.5 vs 33.4/17.5/10.3/9.8 ms at 1/2/4/8 threads, 10M
  numbers, 4 bins) because there is nothing to contend on.
- The README keeps no atomics anywhere: the scaling table has just the
  two remaining rows plus the sequential reference. The measured
  behaviour of the naive shared-counter variant (more threads make it
  slower, the skew makes it worse) stays recorded in the interaction 2
  log, as the rejected alternative it now is.
- Rechecked before delivery: both binaries rebuilt, outputs of the
  default and --threads 1 paths still identical to cumhis-simple on
  the whole battery (example, uniform and skewed 1M, negatives, 1 bin,
  1000 bins, single value), error paths intact, scaling table
  re-measured fresh.


