// cumhis-simple: sequential reference implementation of the cumulative
// histogram assignment (sac-cumhis).
//
// It reads a comma separated list of integers (--file or stdin) and
// computes the cumulative histogram of --bins bins in three passes:
//
//     1. one pass to find min and max, which define the range
//     2. one pass counting how many values fall on each bin
//     3. one pass over the bins to cumulate
//
// Together they are O(n) time and O(bins) extra memory, and the three
// steps are the pattern the parallel version will decompose into oneTBB
// primitives (parallel_reduce, parallel_for, parallel_scan).
//
// Usage:
//
//     ./cumhis-simple [--file input.csv] [--bins 4]
//
// The cumulative histogram is printed comma separated on stdout and one
// timing line on stderr. The time measures just the computation above,
// ignoring the load and parse of the input array.

#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using Clock = std::chrono::steady_clock;
using Numbers = std::vector<long long>;

// Split the input on commas and whitespace and parse every token as an
// integer. Nothing else is assumed about the format: no headers, no
// quotes, one number per token.
static Numbers parse_numbers(const std::string &text)
{
    Numbers numbers;
    std::string token;
    token.reserve(24);

    auto flush = [&]() {
        if (token.empty())
            return;
        errno = 0;
        char *end = nullptr;
        long long value = std::strtoll(token.c_str(), &end, 10);
        if (errno != 0 || end == token.c_str() || *end != '\0')
            throw std::runtime_error("invalid integer '" + token + "'");
        numbers.push_back(value);
        token.clear();
    };

    for (char c : text) {
        if (c == ',' || std::isspace(static_cast<unsigned char>(c)))
            flush();
        else
            token.push_back(c);
    }
    flush();

    return numbers;
}

struct Options {
    std::string file; // empty means stdin
    long long bins = 4;
};

static Options parse_options(int argc, char **argv)
{
    Options options;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];

        auto value = [&]() -> std::string {
            if (i + 1 >= argc)
                throw std::runtime_error(arg + " needs a value");
            return argv[++i];
        };

        if (arg == "--file") {
            options.file = value();
        } else if (arg == "--bins") {
            std::string text = value();
            try {
                options.bins = std::stoll(text);
            } catch (const std::exception &) {
                throw std::runtime_error("--bins must be an integer, got '"
                                         + text + "'");
            }
        } else {
            throw std::runtime_error("unknown argument '" + arg + "'");
        }
    }

    if (options.bins < 1)
        throw std::runtime_error("--bins must be at least 1");

    return options;
}

int main(int argc, char **argv)
{
    try {
        Options options = parse_options(argc, argv);

        std::ostringstream buffer;
        if (options.file.empty()) {
            std::ios::sync_with_stdio(false);
            buffer << std::cin.rdbuf();
        } else {
            std::ifstream in(options.file);
            if (!in)
                throw std::runtime_error("cannot open file '" + options.file
                                         + "'");
            buffer << in.rdbuf();
        }

        Numbers numbers = parse_numbers(buffer.str());

        if (numbers.empty())
            throw std::runtime_error("no numbers in the input");

        auto start = Clock::now();

        // 1. min and max define the range
        long long min = numbers[0];
        long long max = numbers[0];
        for (long long value : numbers) {
            if (value < min)
                min = value;
            if (value > max)
                max = value;
        }

        // 2. one increment per value. The range [min, max] holds
        //    max - min + 1 integers, so bin k owns every value v with
        //
        //        (v - min) * bins / span == k
        //
        //    which splits it evenly, always lands max on the last bin
        //    and needs no floating point. (value - min) * bins only
        //    overflows with ranges near the int64 limits, far beyond
        //    the needs of the assignment.
        const long long span = max - min + 1;
        std::vector<long long> counts(options.bins, 0);
        for (long long value : numbers)
            ++counts[(value - min) * options.bins / span];

        // 3. running sum of the counts: the cumulative histogram
        std::vector<long long> cumulative(options.bins, 0);
        long long acc = 0;
        for (long long bin = 0; bin < options.bins; ++bin) {
            acc += counts[bin];
            cumulative[bin] = acc;
        }

        auto stop = Clock::now();

        // Result on stdout, diagnostics on stderr
        for (long long bin = 0; bin < options.bins; ++bin) {
            if (bin)
                std::cout << ',';
            std::cout << cumulative[bin];
        }
        std::cout << '\n';

        double ms =
            std::chrono::duration<double, std::milli>(stop - start).count();
        std::cerr << "cumhis-simple: " << numbers.size() << " numbers, "
                  << options.bins << " bins, " << ms << " ms\n";
    } catch (const std::exception &error) {
        std::cerr << "cumhis-simple: error: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
