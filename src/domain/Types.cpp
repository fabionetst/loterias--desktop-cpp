#include "domain/Types.hpp"

#include <algorithm>
#include <iomanip>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

namespace loterias {

namespace {

std::optional<int> parseStrictInt(const nlohmann::json& value) {
    if (value.is_number_integer()) {
        return value.get<int>();
    }
    if (value.is_number_unsigned()) {
        return static_cast<int>(value.get<unsigned int>());
    }
    if (value.is_string()) {
        const auto s = value.get<std::string>();
        if (s.empty()) return std::nullopt;
        try {
            std::size_t pos = 0;
            int parsed = std::stoi(s, &pos);
            if (pos != s.size()) return std::nullopt;
            return parsed;
        } catch (...) {
            return std::nullopt;
        }
    }
    return std::nullopt;
}

} // namespace

std::string formatNumber(int number) {
    std::ostringstream out;
    out << std::setw(2) << std::setfill('0') << number;
    return out.str();
}

std::string combinationKey(const std::vector<int>& numbers) {
    std::vector<int> sorted = numbers;
    std::sort(sorted.begin(), sorted.end());
    std::ostringstream out;
    for (std::size_t i = 0; i < sorted.size(); ++i) {
        if (i > 0) out << ',';
        out << sorted[i];
    }
    return out.str();
}

std::optional<DrawRecord> normalizeDraw(
    const nlohmann::json& raw,
    int expectedNumberCount,
    int maximumNumber,
    int minimumNumber) {
    if (!raw.is_object()) return std::nullopt;

    std::optional<int> concurso;
    if (raw.contains("concurso")) {
        concurso = parseStrictInt(raw.at("concurso"));
    } else if (raw.contains("numero")) {
        concurso = parseStrictInt(raw.at("numero"));
    }
    if (!concurso || *concurso < 1) return std::nullopt;

    std::string dateValue;
    if (raw.contains("data") && raw.at("data").is_string()) {
        dateValue = raw.at("data").get<std::string>();
    } else if (raw.contains("dataApuracao") && raw.at("dataApuracao").is_string()) {
        dateValue = raw.at("dataApuracao").get<std::string>();
    } else {
        return std::nullopt;
    }

    const nlohmann::json* numbersJson = nullptr;
    if (raw.contains("dezenas") && raw.at("dezenas").is_array()) {
        numbersJson = &raw.at("dezenas");
    } else if (raw.contains("listaDezenas") && raw.at("listaDezenas").is_array()) {
        numbersJson = &raw.at("listaDezenas");
    }
    if (!numbersJson || static_cast<int>(numbersJson->size()) != expectedNumberCount) {
        return std::nullopt;
    }

    std::vector<int> dezenas;
    dezenas.reserve(expectedNumberCount);
    std::set<int> unique;
    for (const auto& entry : *numbersJson) {
        auto parsed = parseStrictInt(entry);
        if (!parsed || *parsed < minimumNumber || *parsed > maximumNumber) {
            return std::nullopt;
        }
        if (!unique.insert(*parsed).second) {
            return std::nullopt;
        }
        dezenas.push_back(*parsed);
    }

    std::sort(dezenas.begin(), dezenas.end());
    return DrawRecord{*concurso, std::move(dateValue), std::move(dezenas)};
}

std::vector<DrawRecord> parseHistory(
    const nlohmann::json& raw,
    const std::string& source,
    int expectedNumberCount,
    int maximumNumber,
    int minimumNumber) {
    if (!raw.is_array()) {
        throw std::runtime_error(source + " não contém uma lista de concursos válida.");
    }

    std::map<int, DrawRecord> uniqueRecords;
    for (std::size_t index = 0; index < raw.size(); ++index) {
        auto draw = normalizeDraw(raw[index], expectedNumberCount, maximumNumber, minimumNumber);
        if (!draw) {
            throw std::runtime_error(
                source + " contém um resultado inválido na posição " + std::to_string(index + 1) + ".");
        }
        uniqueRecords[draw->concurso] = std::move(*draw);
    }

    std::vector<DrawRecord> sortedRecords;
    sortedRecords.reserve(uniqueRecords.size());
    for (auto& [_, draw] : uniqueRecords) {
        sortedRecords.push_back(std::move(draw));
    }

    for (std::size_t index = 0; index < sortedRecords.size(); ++index) {
        if (sortedRecords[index].concurso != static_cast<int>(index + 1)) {
            throw std::runtime_error(
                source + " está incompleto: falta o concurso " + std::to_string(index + 1) + ".");
        }
    }

    return sortedRecords;
}

} // namespace loterias
