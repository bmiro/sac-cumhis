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


