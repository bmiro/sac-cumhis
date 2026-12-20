// cumhis-parallel: parallel cumulative histogram with oneTBB.
//
// Same input, output and timed window as cumhis-simple so the two can be
// compared directly (diff the stdout, race the stderr timings). The
// three passes of the sequential reference become three oneTBB patterns:
//
//     1. min and max   -> parallel_reduce, both extremes in one pass
//     2. counts        -> parallel_for, every thread counts its chunk
//                         separately into its own bins array
//                         (enumerable_thread_specific); the thread-local
//                         arrays are combined once at the end: no shared
//                         counter, no false sharing, so the input
//                         distribution does not matter.
//     3. cumulative    -> parallel_scan over the bins
//
// Usage:
//
//     ./cumhis-parallel [--file input.csv] [--bins 4] [--threads N]
//
// --threads N caps the workers (oneapi::tbb::global_control); --threads
// 0 (the default) is auto: the runtime rules decide sequential versus
// parallel by input size and, when parallel, use
// min(cores, max(4, ceil(n/CHUNK))) workers. --threads 1 forces the
// plain sequential path, the same algorithm as cumhis-simple, as the
// in-binary baseline. The stderr line says what ran and how many
// workers were allowed: "8 threads (auto)" marks the auto choice.

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <oneapi/tbb/blocked_range.h>
#include <oneapi/tbb/enumerable_thread_specific.h>
#include <oneapi/tbb/global_control.h>
#include <oneapi/tbb/info.h>
#include <oneapi/tbb/parallel_for.h>
#include <oneapi/tbb/parallel_reduce.h>
#include <oneapi/tbb/parallel_scan.h>

using Clock = std::chrono::steady_clock;
using Numbers = std::vector<long long>;

// Same parse as cumhis-simple: split on commas and whitespace and parse
// every token as an integer. Both programs must read the input exactly
// the same way to be comparable.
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
    long long threads = 0; // 0 = auto (runtime rule), 1 = sequential path
};

// Parallel pays from this many numbers on: the measured crossover
// between the sequential and the parallel path on both test machines
// (~1.5e5 laptop, ~4e5 EPYC, four workers each; see the comment at the
// decision site below).
constexpr long long PARALLEL_FROM = 200000;

// The worker rule's constants (the proved hypothesis, paper section 9):
// the sweet spot is set by the memory system, so each worker owns a
// chunk of about CHUNK numbers (~2 MiB of int64, the per-core cache
// scale measured on the EPYC server), with a floor of MIN_WORKERS (the
// measured optimum from the crossover up to a million numbers on both
// machines) and a cap at the cores. The bin count does not limit
// parallelism: the bins are private state, workers beyond them are
// free.
constexpr long long CHUNK = 262144;
constexpr long long MIN_WORKERS = 4;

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
        auto integer = [&](const std::string &text) -> long long {
            try {
                return std::stoll(text);
            } catch (const std::exception &) {
                throw std::runtime_error(arg + " must be an integer, got '"
                                         + text + "'");
            }
        };

        if (arg == "--file") {
            options.file = value();
        } else if (arg == "--bins") {
            options.bins = integer(value());
        } else if (arg == "--threads") {
            options.threads = integer(value());
        } else {
            throw std::runtime_error("unknown argument '" + arg + "'");
        }
    }

    if (options.bins < 1)
        throw std::runtime_error("--bins must be at least 1");
    if (options.threads < 0)
        throw std::runtime_error("--threads must be at least 0");

    return options;
}

struct MinMax {
    long long min = std::numeric_limits<long long>::max();
    long long max = std::numeric_limits<long long>::min();
};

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

        const size_t n = numbers.size();
        const long long bins = options.bins;

        const bool sequential = options.threads == 1 ||
            (options.threads == 0 && n < PARALLEL_FROM);

        // The worker rule: an explicit --threads N wins; the default
        // (0) is auto, min(cores, max(MIN_WORKERS, ceil(n / CHUNK))) —
        // the proved hypothesis: the workers follow the memory system,
        // not the bin count.
        std::unique_ptr<oneapi::tbb::global_control> control;
        long long limit = 0;
        bool automatic = false;
        if (!sequential) {
            if (options.threads > 0) {
                limit = options.threads;
            } else {
                long long workers = (n + CHUNK - 1) / CHUNK;
                if (workers < MIN_WORKERS)
                    workers = MIN_WORKERS;
                limit = std::min(
                    static_cast<long long>(
                        oneapi::tbb::info::default_concurrency()),
                    workers);
                automatic = true;
            }
            control = std::make_unique<oneapi::tbb::global_control>(
                oneapi::tbb::global_control::max_allowed_parallelism, limit);
        }

        auto start = Clock::now();

        long long min = 0, max = 0, span = 0;
        const char *tag = "parallel";
        std::vector<long long> counts;

        if (sequential) {
            // The baseline: the exact same steps as cumhis-simple
            tag = "sequential";

            min = max = numbers[0];
            for (long long value : numbers) {
                if (value < min)
                    min = value;
                if (value > max)
                    max = value;
            }

            span = max - min + 1;
            counts.assign(bins, 0);
            for (long long value : numbers)
                ++counts[(value - min) * bins / span];
        } else {
            // 1. min and max define the range, one parallel_reduce
            MinMax minmax = oneapi::tbb::parallel_reduce(
                oneapi::tbb::blocked_range<size_t>(0, n), MinMax{},
                [&](const oneapi::tbb::blocked_range<size_t> &range, MinMax acc) {
                    for (size_t i = range.begin(); i < range.end(); ++i) {
                        const long long value = numbers[i];
                        if (value < acc.min)
                            acc.min = value;
                        if (value > acc.max)
                            acc.max = value;
                    }
                    return acc;
                },
                [](MinMax a, MinMax b) {
                    return MinMax{std::min(a.min, b.min),
                                  std::max(a.max, b.max)};
                });
            min = minmax.min;
            max = minmax.max;
            span = max - min + 1;

            // 2. every thread counts separately into its own bins
            //    array: no shared counter, no contention, so a skewed
            //    input costs the same as a uniform one. The thread-local
            //    arrays are combined once at the end.

            oneapi::tbb::enumerable_thread_specific<std::vector<long long>>
                locals([=] { return std::vector<long long>(bins, 0); });
            oneapi::tbb::parallel_for(
                oneapi::tbb::blocked_range<size_t>(0, n),
                [&](const oneapi::tbb::blocked_range<size_t> &range) {
                    std::vector<long long> &local = locals.local();
                    for (size_t i = range.begin(); i < range.end(); ++i)
                        ++local[(numbers[i] - min) * bins / span];
                });

            counts.assign(bins, 0);
            for (const std::vector<long long> &local : locals)
                for (long long bin = 0; bin < bins; ++bin)
                    counts[bin] += local[bin];
        }

        // 3. running sum of the counts: the cumulative histogram
        std::vector<long long> cumulative(bins, 0);
        if (sequential) {
            long long acc = 0;
            for (long long bin = 0; bin < bins; ++bin) {
                acc += counts[bin];
                cumulative[bin] = acc;
            }
        } else {
            oneapi::tbb::parallel_scan(
                oneapi::tbb::blocked_range<long long>(0, bins), 0LL,
                [&](const oneapi::tbb::blocked_range<long long> &range, long long sum,
                    bool is_final) -> long long {
                    for (long long bin = range.begin(); bin < range.end();
                         ++bin) {
                        sum += counts[bin];
                        if (is_final)
                            cumulative[bin] = sum;
                    }
                    return sum;
                },
                [](long long a, long long b) { return a + b; });
        }

        auto stop = Clock::now();

        // Result on stdout, diagnostics on stderr
        for (long long bin = 0; bin < bins; ++bin) {
            if (bin)
                std::cout << ',';
            std::cout << cumulative[bin];
        }
        std::cout << '\n';

        double ms =
            std::chrono::duration<double, std::milli>(stop - start).count();
        std::cerr << "cumhis-parallel: " << n << " numbers, " << bins
                  << " bins, " << tag;
        if (!sequential) {
            std::cerr << ", " << limit << " threads";
            if (automatic)
                std::cerr << " (auto)";
        }
        std::cerr << ", " << ms << " ms\n";
    } catch (const std::exception &error) {
        std::cerr << "cumhis-parallel: error: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
