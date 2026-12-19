#pragma once

#include "data/LotteryConfigs.hpp"
#include "domain/Types.hpp"

#include <map>
#include <string>
#include <vector>

namespace loterias {

struct SavedGamesLoadResult {
    std::string message;
    bool hasError = false;
};

enum class SaveGameStatus {
    Saved,
    Duplicate,
    Error,
};

struct SaveGameResult {
    SaveGameStatus status = SaveGameStatus::Saved;
    std::string message;
};

class SavedGamesRepository {
public:
    explicit SavedGamesRepository(LotteryConfig config);

    const std::vector<SavedGame>& all() const { return games_; }

    SavedGamesLoadResult load();
    SaveGameResult save(const std::vector<int>& numbers);
    std::map<int, int> countPrizeTiers(
        const std::vector<int>& numbers,
        const std::vector<DrawRecord>& history) const;

private:
    std::vector<SavedGame> parse(const nlohmann::json& raw) const;
    void persist(const std::vector<SavedGame>& games) const;

    LotteryConfig config_;
    std::vector<SavedGame> games_;
    std::string loadError_;
};

} // namespace loterias
