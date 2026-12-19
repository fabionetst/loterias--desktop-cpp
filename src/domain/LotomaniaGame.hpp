#pragma once

#include "domain/Types.hpp"

#include <set>
#include <string>
#include <unordered_set>

namespace loterias {

class LotomaniaGame final : public LotteryGameModel {
public:
    static constexpr int kGameSize = 50;
    static constexpr int kMinNumber = 0;
    static constexpr int kMaxNumber = 99;

    std::vector<int> numbers() const override;
    bool toggle(int number) override;
    void clear() override;
    void select(const std::vector<int>& numbers) override;
    bool mirror() override;
    bool wasGenerated(const std::vector<int>& numbers) const override;
    std::optional<std::vector<Statistic>> analyze(
        const std::vector<int>& numbers,
        const std::vector<DrawRecord>& history) const override;
    GenerationResult generate(const std::vector<DrawRecord>& history) override;

private:
    std::set<int> selected_;
    std::unordered_set<std::string> generatedCombinations_;
};

} // namespace loterias
