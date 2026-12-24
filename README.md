# cumhis

Compute the cumulative histogram of a vector of integers, sequentially
and in parallel with Intel oneTBB. The practice of the subject
"Sistemes Actuals de Computació" (SAC) at the Universitat de les Illes
Balears.

The short story: we first tested a natural idea, that the best
performance comes when the number of bins, the number of threads and
the number of cores all match. The measurements proved it wrong. The
counting splits the data between threads into private bins, so workers
beyond the bin count still help, and the real limit is the memory
system. The paper below tells the full story with the data.

**Read the paper: [`the-sweet-spot.pdf`](the-sweet-spot.pdf)**

## Setup

Everything compiles inside the lab container image (g++ and oneTBB
included). Only docker is needed on the host:

    ./cumhis-build

The binaries run natively. For servers without docker use
`./cumhis-build --apptainer`; for clusters use the Intel compiler with
`./cumhis-build --intel` (see the comments in `cumhis-build`).

## Usage

The example of the assignment:

    echo "0,1,1,4,5,9" | ./cumhis-simple --bins 4
    # 3,4,5,6
    echo "0,1,1,4,5,9" | ./cumhis-parallel --bins 4
    # 3,4,5,6

Generate inputs and measure:

    ./cumhis-gen | ./cumhis-parallel
    ./cumhis-sweep --label laptop > results.csv

The tools: `cumhis-gen` creates the inputs (uniform or skewed-90),
`cumhis-simple` is the sequential reference, `cumhis-parallel` is the
oneTBB version, and `cumhis-sweep` runs the measurement matrix and
writes a CSV.

Two runtime rules work by themselves in `cumhis-parallel`: sequential
below 200000 numbers (the measured crossover), and
`min(cores, max(4, ceil(n/CHUNK)))` workers above. `--threads` always
overrides.

## The paper

[`the-sweet-spot.pdf`](the-sweet-spot.pdf) has the algorithms, the
hypothesis it started from, the four measurement axes (distribution,
granularity, input size, cores) and the proved result: the sweet spot
follows the memory system, not the bin count. The sources and the data
are in `paper/`. Rebuild it with:

    docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp \
        -v "$PWD":/repo -w /repo/paper texlive/texlive:latest \
        latexmk -pdf -interaction=nonstopmode paper.tex
    cp paper/paper.pdf the-sweet-spot.pdf

## AI usage

The prompts used can be found in `PROMPT.md`.

AI never commits on this repo, just produces or modifies code. I check
the code, curate and commit.

### Models & tools

- Gemini-Carbon (web): Transform assignment pdf into markdown
- GLM-5.3-Flash (opencode): Interactions 1 to 14: the sequential
  reference, the generator, the parallel version, the measurement
  tools, the cluster builds, the runtime rules and the paper
