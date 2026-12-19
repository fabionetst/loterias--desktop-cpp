#include "domain/MegaSenaGame.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <random>
#include <unordered_set>

namespace loterias {

namespace {

constexpr double kLowerPercentile = 0.05;
constexpr double kUpperPercentile = 0.95;

const std::unordered_set<int> kPrimeNumbers = {
    2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59
};
const std::unordered_set<int> kFibonacciNumbers = {
    1, 2, 3, 5, 8, 13, 21, 34, 55
};

const std::array<std::string, 8> kLabels = {
    "Soma",
    "Ímpares",
    "Pares",
    "Repetidas do último",
    "Primos",
    "Fibonacci",
    "Múltiplos de 3",
    "Dezenas de 01–30",
};

std::array<int, 8> computeValues(
    const std::vector<int>& numbers,
    const std::unordered_set<int>* previousNumbers) {
    int sum = 0;
    int odd = 0;
    int even = 0;
    int repeated = 0;
    int prime = 0;
    int fibonacci = 0;
    int mult3 = 0;
    int lowerHalf = 0;

    for (int n : numbers) {
        sum += n;
        if (n % 2 != 0) ++odd; else ++even;
        if (previousNumbers && previousNumbers->count(n) > 0) ++repeated;
        if (kPrimeNumbers.count(n) > 0) ++prime;
        if (kFibonacciNumbers.count(n) > 0) ++fibonacci;
        if (n % 3 == 0) ++mult3;
        if (n <= 30) ++lowerHalf;
    }

    return {sum, odd, even, repeated, prime, fibonacci, mult3, lowerHalf};
}

} // namespace

std::vector<int> MegaSenaGame::numbers() const {
    return std::vector<int>(selected_.begin(), selected_.end());
}

bool MegaSenaGame::toggle(int number) {
    if (number < 1 || number > kMaxNumber) return false;
    if (selected_.count(number) > 0) {
        selected_.erase(number);
        return true;
    }
    if (static_cast<int>(selected_.size()) >= kGameSize) return false;
    selected_.insert(number);
    return true;
}

void MegaSenaGame::clear() {
    selected_.clear();
}

void MegaSenaGame::select(const std::vector<int>& numbers) {
    selected_.clear();
    for (int number : numbers) {
        if (number >= 1 && number <= kMaxNumber && static_cast<int>(selected_.size()) < kGameSize) {
            selected_.insert(number);
        }
    }
}

bool MegaSenaGame::wasGenerated(const std::vector<int>& numbers) const {
    return generatedCombinations_.count(combinationKey(numbers)) > 0;
}

const std::array<MegaSenaGame::Band, 8>& MegaSenaGame::getHistoricalBands(
    const std::vector<DrawRecord>& history) const {
    const int lastContest = history.empty() ? -1 : history.back().concurso;
    if (cachedHistorySize_ == history.size() && cachedLastContest_ == lastContest) {
        return cachedBands_;
    }

    std::array<std::vector<int>, 8> samples;
    for (auto& s : samples) s.reserve(history.size());

    for (std::size_t i = 0; i < history.size(); ++i) {
        std::unordered_set<int> prevSet;
        const std::unordered_set<int>* prevPtr = nullptr;
        if (i > 0) {
            prevSet.insert(history[i - 1].dezenas.begin(), history[i - 1].dezenas.end());
            prevPtr = &prevSet;
        }
        const auto vals = computeValues(history[i].dezenas, prevPtr);
        for (std::size_t k = 0; k < 8; ++k) {
            if (k == 3 && i == 0) continue;
            samples[k].push_back(vals[k]);
        }
    }

    for (std::size_t k = 0; k < 8; ++k) {
        auto& values = samples[k];
        if (values.empty()) {
            cachedBands_[k] = {0, kGameSize};
            continue;
        }
        std::sort(values.begin(), values.end());
        const double lastIndex = static_cast<double>(values.size() - 1);
        const auto lo = static_cast<std::size_t>(std::floor(lastIndex * kLowerPercentile));
        const auto hi = static_cast<std::size_t>(std::ceil(lastIndex * kUpperPercentile));
        cachedBands_[k] = {values[lo], values[hi]};
    }

    cachedHistorySize_ = history.size();
    cachedLastContest_ = lastContest;
    return cachedBands_;
}

std::optional<std::vector<Statistic>> MegaSenaGame::analyze(
    const std::vector<int>& numbers,
    const std::vector<DrawRecord>& history) const {
    if (history.empty() || static_cast<int>(numbers.size()) != kGameSize) {
        return std::nullopt;
    }

    const auto& latest = history.back().dezenas;
    const std::unordered_set<int> latestSet(latest.begin(), latest.end());
    const auto vals = computeValues(numbers, &latestSet);
    const auto& bands = getHistoricalBands(history);

    std::vector<Statistic> stats;
    stats.reserve(8);
    for (std::size_t k = 0; k < 8; ++k) {
        stats.push_back({kLabels[k], vals[k], bands[k].minimum, bands[k].maximum});
    }
    return stats;
}

GenerationResult MegaSenaGame::generate(const std::vector<DrawRecord>& history) {
    if (history.empty()) {
        return {false, {}, "Aguarde o carregamento do histórico antes de gerar sugestões."};
    }

    std::unordered_set<std::string> drawnCombinations;
    drawnCombinations.reserve(history.size());
    for (const auto& draw : history) {
        drawnCombinations.insert(combinationKey(draw.dezenas));
    }

    const auto& latest = history.back().dezenas;
    const std::unordered_set<int> latestSet(latest.begin(), latest.end());
    const auto& bands = getHistoricalBands(history);

    std::vector<int> pool(kMaxNumber);
    std::iota(pool.begin(), pool.end(), 1);
    std::mt19937 rng{std::random_device{}()};

    for (int attempt = 0; attempt < 10000; ++attempt) {
        std::shuffle(pool.begin(), pool.end(), rng);
        std::vector<int> candidate(pool.begin(), pool.begin() + kGameSize);
        std::sort(candidate.begin(), candidate.end());

        const auto vals = computeValues(candidate, &latestSet);
        bool ok = true;
        for (std::size_t k = 0; k < 8; ++k) {
            if (vals[k] < bands[k].minimum || vals[k] > bands[k].maximum) {
                ok = false;
                break;
            }
        }
        if (!ok) continue;

        const auto key = combinationKey(candidate);
        if (drawnCombinations.count(key) > 0 || generatedCombinations_.count(key) > 0) {
            continue;
        }

        generatedCombinations_.insert(key);
        select(candidate);
        return {true, candidate, {}};
    }

    return {
        false,
        {},
        "Não foi possível encontrar uma combinação inédita dentro das faixas históricas. Tente novamente."
    };
}

} // namespace loterias
