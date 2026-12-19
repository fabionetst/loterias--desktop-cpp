#pragma once

#include <string>
#include <vector>

namespace loterias {

struct LotteryConfig {
    std::string id;
    std::string badge;
    std::string name;
    std::string brandPrefix;
    std::string brandAccent;
    std::string cardDescription;
    std::string heroLead;
    std::string heroAccent;
    std::string heroCopy;
    std::string pickerSubtitle;
    std::string statsPlaceholderHint;
    std::string rangeLabel;
    std::string dataPath;
    std::string apiSlug;
    std::string historyStorageKey;
    std::string savedGamesStorageKey;
    int minimumNumber = 1;
    int numberCount = 25;
    int maximumNumber = 25;
    int gameSize = 15;
    int drawSize = 15;
    int gridColumns = 5;
    int tierColumns = 5;
    std::vector<int> prizeTiers;
    bool mirrorEnabled = false;
};

std::vector<LotteryConfig> createLotteryConfigs();

} // namespace loterias
