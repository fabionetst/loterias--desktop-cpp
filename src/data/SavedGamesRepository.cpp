#include "data/SavedGamesRepository.hpp"

#include "data/AppPaths.hpp"

#include <algorithm>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <unordered_set>

namespace loterias {

namespace {

std::string nowIsoTimestamp() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_r(&now, &local);
    std::ostringstream out;
    out << std::put_time(&local, "%d/%m/%Y %H:%M:%S");
    return out.str();
}

} // namespace

SavedGamesRepository::SavedGamesRepository(LotteryConfig config)
    : config_(std::move(config)) {}

SavedGamesLoadResult SavedGamesRepository::load() {
    try {
        const auto path = userCacheFile(config_.savedGamesStorageKey);
        std::error_code ec;
        if (!std::filesystem::exists(path, ec)) {
            games_.clear();
            loadError_.clear();
            return {"Nenhum jogo salvo ainda.", false};
        }

        std::ifstream in(path);
        if (!in.is_open()) {
            throw std::runtime_error("Falha ao abrir " + path.string());
        }
        nlohmann::json raw;
        in >> raw;
        games_ = parse(raw);
        loadError_.clear();
        return {
            games_.empty() ? "Nenhum jogo salvo ainda." : "Seus jogos ficam salvos neste computador.",
            false
        };
    } catch (const std::exception& e) {
        games_.clear();
        loadError_ = e.what();
        return {"Não foi possível carregar os jogos salvos: " + loadError_, true};
    }
}

SaveGameResult SavedGamesRepository::save(const std::vector<int>& numbers) {
    if (!loadError_.empty()) {
        return {
            SaveGameStatus::Error,
            "Não é possível salvar sem antes corrigir o arquivo local de jogos salvos."
        };
    }

    std::vector<int> dezenas = numbers;
    std::sort(dezenas.begin(), dezenas.end());
    if (static_cast<int>(dezenas.size()) != config_.gameSize) {
        return {
            SaveGameStatus::Error,
            "Selecione " + std::to_string(config_.gameSize) + " dezenas antes de salvar o jogo."
        };
    }

    const auto key = combinationKey(dezenas);
    for (const auto& game : games_) {
        if (combinationKey(game.dezenas) == key) {
            return {SaveGameStatus::Duplicate, {}};
        }
    }

    auto nextGames = games_;
    nextGames.insert(nextGames.begin(), SavedGame{std::move(dezenas), nowIsoTimestamp()});

    try {
        persist(nextGames);
    } catch (const std::exception& e) {
        return {SaveGameStatus::Error, std::string("Não foi possível salvar este jogo: ") + e.what()};
    }

    games_ = std::move(nextGames);
    return {SaveGameStatus::Saved, {}};
}

std::map<int, int> SavedGamesRepository::countPrizeTiers(
    const std::vector<int>& numbers,
    const std::vector<DrawRecord>& history) const {
    std::map<int, int> counts;
    for (int tier : config_.prizeTiers) {
        counts[tier] = 0;
    }

    const std::unordered_set<int> selected(numbers.begin(), numbers.end());
    for (const auto& draw : history) {
        int hits = 0;
        for (int n : draw.dezenas) {
            if (selected.count(n) > 0) ++hits;
        }
        auto it = counts.find(hits);
        if (it != counts.end()) ++it->second;
    }
    return counts;
}

std::vector<SavedGame> SavedGamesRepository::parse(const nlohmann::json& raw) const {
    if (!raw.is_array()) {
        throw std::runtime_error("A lista de jogos salvos está em um formato inválido.");
    }

    std::vector<SavedGame> result;
    std::set<std::string> seen;

    for (std::size_t i = 0; i < raw.size(); ++i) {
        const auto& entry = raw[i];
        if (!entry.is_object() || !entry.contains("dezenas") || !entry.at("dezenas").is_array() ||
            !entry.contains("salvoEm") || !entry.at("salvoEm").is_string()) {
            throw std::runtime_error("O jogo salvo " + std::to_string(i + 1) + " está incompleto.");
        }

        const auto& arr = entry.at("dezenas");
        if (static_cast<int>(arr.size()) != config_.gameSize) {
            throw std::runtime_error(
                "O jogo salvo " + std::to_string(i + 1) + " não contém " +
                std::to_string(config_.gameSize) + " dezenas válidas.");
        }

        std::vector<int> dezenas;
        std::set<int> unique;
        for (const auto& n : arr) {
            if (!n.is_number_integer()) {
                throw std::runtime_error("O jogo salvo " + std::to_string(i + 1) + " contém dezena inválida.");
            }
            const int v = n.get<int>();
            if (v < config_.minimumNumber || v > config_.maximumNumber || !unique.insert(v).second) {
                throw std::runtime_error("O jogo salvo " + std::to_string(i + 1) + " contém dezena inválida.");
            }
            dezenas.push_back(v);
        }

        std::sort(dezenas.begin(), dezenas.end());
        const auto key = combinationKey(dezenas);
        if (seen.insert(key).second) {
            result.push_back({std::move(dezenas), entry.at("salvoEm").get<std::string>()});
        }
    }

    return result;
}

void SavedGamesRepository::persist(const std::vector<SavedGame>& games) const {
    const auto path = userCacheFile(config_.savedGamesStorageKey);
    nlohmann::json array = nlohmann::json::array();
    for (const auto& game : games) {
        array.push_back({
            {"dezenas", game.dezenas},
            {"salvoEm", game.salvoEm},
        });
    }
    std::ofstream out(path, std::ios::trunc);
    if (!out.is_open()) {
        throw std::runtime_error("Falha ao abrir " + path.string());
    }
    out << array.dump(2);
    if (!out.good()) {
        throw std::runtime_error("Falha ao gravar " + path.string());
    }
}

} // namespace loterias
