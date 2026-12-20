# cumhis



## Abstract

Some play with oneTBB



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


## Usage


## AI usage

The prompts used can be found in `PROMPT.md`.

AI never commits on this repo, just produces or modifices code. I check the code, curate and commit.

### Models & tools

- Gemini-Heli (web): Transform assignment pdf into markdown

