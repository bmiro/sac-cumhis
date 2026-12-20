# sac-cumhis prompt log

This file keeps the prompt of the assignment plus the interactions that
shaped the implementation. The idea: with this file, an empty repository
and an AI coding agent, more or less the same implementation comes out.

## Guides

- Never commit, I'll commit when the code has been checked.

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


