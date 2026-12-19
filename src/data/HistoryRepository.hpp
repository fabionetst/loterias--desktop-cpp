#pragma once

#include "data/LotteryConfigs.hpp"
#include "domain/Types.hpp"

#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace loterias {

struct HistoryInitialization {
    bool ready = false;
    std::string message;
};

class HistoryRepository {
public:
    explicit HistoryRepository(LotteryConfig config);

    const std::vector<DrawRecord>& records() const { return draws_; }
    bool isReady() const { return !draws_.empty(); }

    std::optional<int> findDrawnContest(const std::vector<int>& numbers) const;
    std::string describe() const;
    std::string exportJson() const;

    HistoryInitialization loadLocal();
    HistoryInitialization synchronizeFromApi();

private:
    std::vector<DrawRecord> loadSeedHistory() const;
    std::vector<DrawRecord> loadCachedHistory() const;
    std::string persistCache() const;
    std::string synchronize();
    static std::vector<DrawRecord> mergeRecords(
        const std::vector<DrawRecord>& current,
        const std::vector<DrawRecord>& incoming);
    void replaceRecords(std::vector<DrawRecord> records);
    static nlohmann::json fetchJson(const std::string& url);

    LotteryConfig config_;
    std::vector<DrawRecord> draws_;
    std::unordered_map<std::string, int> drawnCombinations_;
};

} // namespace loterias
