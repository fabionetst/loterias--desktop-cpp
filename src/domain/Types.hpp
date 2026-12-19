#pragma once

#include <nlohmann/json.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace loterias {

struct DrawRecord {
    int concurso = 0;
    std::string data;
    std::vector<int> dezenas;
};

struct Statistic {
    std::string label;
    int value = 0;
    int minimum = 0;
    int maximum = 0;

    bool withinRange() const { return value >= minimum && value <= maximum; }
};

struct GenerationResult {
    bool success = false;
    std::vector<int> numbers;
    std::string message;
};

struct SavedGame {
    std::vector<int> dezenas;
    std::string salvoEm;
};

class LotteryGameModel {
public:
    virtual ~LotteryGameModel() = default;

    virtual std::vector<int> numbers() const = 0;
    virtual bool toggle(int number) = 0;
    virtual void clear() = 0;
    virtual void select(const std::vector<int>& numbers) = 0;
    virtual bool mirror() { return false; }
    virtual bool wasGenerated(const std::vector<int>& numbers) const = 0;
    virtual std::optional<std::vector<Statistic>> analyze(
        const std::vector<int>& numbers,
        const std::vector<DrawRecord>& history) const = 0;
    virtual GenerationResult generate(const std::vector<DrawRecord>& history) = 0;
};

std::string formatNumber(int number);
std::string combinationKey(const std::vector<int>& numbers);
std::optional<DrawRecord> normalizeDraw(
    const nlohmann::json& raw,
    int expectedNumberCount,
    int maximumNumber,
    int minimumNumber = 1);
std::vector<DrawRecord> parseHistory(
    const nlohmann::json& raw,
    const std::string& source,
    int expectedNumberCount,
    int maximumNumber,
    int minimumNumber = 1);

} // namespace loterias
