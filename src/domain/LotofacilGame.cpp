#include "domain/LotofacilGame.hpp"

#include <algorithm>
#include <numeric>
#include <random>
#include <unordered_set>

namespace loterias {

namespace {

const std::unordered_set<int> kFrameNumbers = {
    1, 2, 3, 4, 5, 6, 10, 11, 15, 16, 20, 21, 22, 23, 24, 25
};
const std::unordered_set<int> kPrimeNumbers = {
    2, 3, 5, 7, 11, 13, 17, 19, 23
};
const std::unordered_set<int> kFibonacciNumbers = {
    1, 2, 3, 5, 8, 13, 21
};
const std::unordered_set<int> kMultiplesOfThree = {
    3, 6, 9, 12, 15, 18, 21, 24
};

int countInSet(const std::vector<int>& numbers, const std::unordered_set<int>& set) {
    return static_cast<int>(std::count_if(
        numbers.begin(), numbers.end(),
        [&](int n) { return set.count(n) > 0; }));
}

} // namespace

std::vector<int> LotofacilGame::numbers() const {
    return std::vector<int>(selected_.begin(), selected_.end());
}

bool LotofacilGame::toggle(int number) {
    if (number < 1 || number > kMaxNumber) return false;
    if (selected_.count(number) > 0) {
        selected_.erase(number);
        return true;
    }
    if (static_cast<int>(selected_.size()) >= kGameSize) return false;
    selected_.insert(number);
    return true;
}

void LotofacilGame::clear() {
    selected_.clear();
}

void LotofacilGame::select(const std::vector<int>& numbers) {
    selected_.clear();
    for (int number : numbers) {
        if (number >= 1 && number <= kMaxNumber && static_cast<int>(selected_.size()) < kGameSize) {
            selected_.insert(number);
        }
    }
}

bool LotofacilGame::wasGenerated(const std::vector<int>& numbers) const {
    return generatedCombinations_.count(combinationKey(numbers)) > 0;
}

std::optional<std::vector<Statistic>> LotofacilGame::analyze(
    const std::vector<int>& numbers,
    const std::vector<DrawRecord>& history) const {
    if (history.empty() || static_cast<int>(numbers.size()) != kGameSize) {
        return std::nullopt;
    }

    const auto& latest = history.back().dezenas;
    const std::unordered_set<int> latestNumbers(latest.begin(), latest.end());

    const int oddCount = static_cast<int>(std::count_if(
        numbers.begin(), numbers.end(), [](int n) { return n % 2 != 0; }));
    const int evenCount = static_cast<int>(numbers.size()) - oddCount;
    const int sum = std::accumulate(numbers.begin(), numbers.end(), 0);

    return std::vector<Statistic>{
        {"Soma", sum, 170, 220},
        {"Ímpares", oddCount, 7, 9},
        {"Pares", evenCount, 6, 8},
        {"Repetidas do último", countInSet(numbers, latestNumbers), 8, 10},
        {"Moldura", countInSet(numbers, kFrameNumbers), 9, 11},
        {"Primos", countInSet(numbers, kPrimeNumbers), 4, 7},
        {"Fibonacci", countInSet(numbers, kFibonacciNumbers), 3, 5},
        {"Múltiplos de 3", countInSet(numbers, kMultiplesOfThree), 4, 6},
    };
}

GenerationResult LotofacilGame::generate(const std::vector<DrawRecord>& history) {
    if (history.empty()) {
        return {false, {}, "Aguarde o carregamento do histórico antes de gerar sugestões."};
    }

    std::unordered_set<std::string> drawnCombinations;
    drawnCombinations.reserve(history.size());
    for (const auto& draw : history) {
        drawnCombinations.insert(combinationKey(draw.dezenas));
    }

    std::vector<int> pool(kMaxNumber);
    std::iota(pool.begin(), pool.end(), 1);
    std::mt19937 rng{std::random_device{}()};

    for (int attempt = 0; attempt < 10000; ++attempt) {
        std::shuffle(pool.begin(), pool.end(), rng);
        std::vector<int> candidate(pool.begin(), pool.begin() + kGameSize);
        std::sort(candidate.begin(), candidate.end());

        const auto key = combinationKey(candidate);
        if (drawnCombinations.count(key) > 0 || generatedCombinations_.count(key) > 0) {
            continue;
        }

        const auto stats = analyze(candidate, history);
        if (!stats) continue;
        const bool ok = std::all_of(
            stats->begin(), stats->end(),
            [](const Statistic& s) { return s.withinRange(); });
        if (!ok) continue;

        generatedCombinations_.insert(key);
        select(candidate);
        return {true, candidate, {}};
    }

    return {
        false,
        {},
        "Não foi possível encontrar uma combinação inédita dentro das faixas estatísticas. Tente novamente."
    };
}

} // namespace loterias
