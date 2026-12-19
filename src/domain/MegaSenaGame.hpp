#pragma once

#include "domain/Types.hpp"

#include <array>
#include <set>
#include <string>
#include <unordered_set>

namespace loterias {

class MegaSenaGame final : public LotteryGameModel {
public:
    static constexpr int kGameSize = 6;
    static constexpr int kMaxNumber = 60;

    std::vector<int> numbers() const override;
    bool toggle(int number) override;
    void clear() override;
    void select(const std::vector<int>& numbers) override;
    bool wasGenerated(const std::vector<int>& numbers) const override;
    std::optional<std::vector<Statistic>> analyze(
        const std::vector<int>& numbers,
        const std::vector<DrawRecord>& history) const override;
    GenerationResult generate(const std::vector<DrawRecord>& history) override;

private:
    struct Band {
        int minimum = 0;
        int maximum = kGameSize;
    };

    const std::array<Band, 8>& getHistoricalBands(const std::vector<DrawRecord>& history) const;

    std::set<int> selected_;
    std::unordered_set<std::string> generatedCombinations_;
    mutable std::size_t cachedHistorySize_ = 0;
    mutable int cachedLastContest_ = -1;
    mutable std::array<Band, 8> cachedBands_{};
};

} // namespace loterias
