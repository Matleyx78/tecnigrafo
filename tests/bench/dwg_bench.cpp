// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Tecnigrafo authors

#include "dwg/dwg_read.hpp"
#include "tg/io/result.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <ios>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>

// The time that readDwgFull takes on the drawing with 100,000 lines
// (docs/tappe/0.8.3/PT30-tempo-e-grezzi.md, point 1): a measure for
// docs/formati/dwg.md, not a check. Usage: tg_dwg_bench <folder of the sources>
namespace {

using tg::io::dwg::DwgTimes;

constexpr std::string_view kSource = "dwg-grande-2018";
constexpr std::size_t kRepetitions = 5;

struct Sample {
    DwgTimes times;
    std::size_t entities{0};
};

std::chrono::nanoseconds total(const DwgTimes& times) {
    return times.container + times.decoding + times.groups + times.assembly;
}

std::string readBytes(const std::filesystem::path& path) {
    const std::ifstream input{path, std::ios::binary};
    std::ostringstream bytes;
    bytes << input.rdbuf();
    if (!input || !bytes) {
        throw std::runtime_error("cannot read " + path.string());
    }
    return bytes.str();
}

Sample measure(std::string_view bytes) {
    const auto read = tg::io::dwg::readDwgFull(bytes);
    if (!read.ok()) {
        throw std::runtime_error(read.error().message);
    }
    return {read.value().times, read.value().result.document.entityCount()};
}

void printRow(std::string_view name, std::chrono::nanoseconds time) {
    std::cout << std::left << std::setw(12) << name << std::right << std::setw(12)
              << std::chrono::duration<double, std::milli>(time).count() << '\n';
}

int run(const std::filesystem::path& folder) {
    std::cout << "tg_dwg_bench | Build: " << TG_BENCH_BUILD_TYPE
              << " | Processors: " << std::thread::hardware_concurrency() << '\n';
    const std::filesystem::path path = folder / kSource;
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error)) {
        std::cout << "The source " << kSource << " is missing in " << folder.string()
                  << ": nothing to measure.\n";
        return 0;
    }
    const std::string bytes = readBytes(path);
    std::array<Sample, kRepetitions> samples;
    for (Sample& sample : samples) {
        sample = measure(bytes);
    }
    // The four times are those of one read, the median by its total: so they
    // add up to it.
    std::ranges::sort(samples, {}, [](const Sample& sample) { return total(sample.times); });
    const Sample& median = samples.at(kRepetitions / 2);

    std::cout << kSource << ": " << bytes.size() << " bytes, " << median.entities << " entities; "
              << kRepetitions << " reads, the median one in milliseconds\n"
              << std::fixed << std::setprecision(1);
    printRow("Container", median.times.container);
    printRow("Decoding", median.times.decoding);
    printRow("Groups", median.times.groups);
    printRow("Assembly", median.times.assembly);
    printRow("Total", total(median.times));
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 2) {
            std::cerr << "usage: tg_dwg_bench <folder of the sources>\n";
            return 2;
        }
        return run(argv[1]);
    } catch (const std::exception& error) {
        std::cerr << "Benchmark failed: " << error.what() << '\n';
        return 1;
    }
}
