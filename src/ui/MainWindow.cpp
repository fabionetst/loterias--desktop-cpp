#include "ui/MainWindow.hpp"

#include "data/LotteryConfigs.hpp"
#include "domain/LotofacilGame.hpp"
#include "domain/LotomaniaGame.hpp"
#include "domain/MegaSenaGame.hpp"
#include "domain/QuinaGame.hpp"
#include "ui/HomeView.hpp"

#include <memory>

namespace loterias {

namespace {

std::unique_ptr<LotteryGameModel> createGameModel(const std::string& id) {
    if (id == "lotofacil") return std::make_unique<LotofacilGame>();
    if (id == "megasena") return std::make_unique<MegaSenaGame>();
    if (id == "quina") return std::make_unique<QuinaGame>();
    if (id == "lotomania") return std::make_unique<LotomaniaGame>();
    return std::make_unique<LotofacilGame>();
}

} // namespace

MainWindow::MainWindow() {
    set_title("Loterias — Simuladores");
    set_default_size(1160, 820);

    stack_.set_transition_type(Gtk::StackTransitionType::CROSSFADE);
    stack_.set_transition_duration(180);
    set_child(stack_);

    const auto configs = createLotteryConfigs();

    auto* home = Gtk::make_managed<HomeView>(
        configs,
        [this](const std::string& id) { showLottery(id); });
    stack_.add(*home, "home");

    for (const auto& cfg : configs) {
        auto* view = Gtk::make_managed<LotteryView>(
            cfg,
            createGameModel(cfg.id),
            [this]() { showHome(); });
        stack_.add(*view, cfg.id);
        lotteryViews_[cfg.id] = view;
    }

    stack_.set_visible_child("home");
}

void MainWindow::showHome() {
    set_title("Loterias — Simuladores");
    stack_.set_visible_child("home");
}

void MainWindow::showLottery(const std::string& id) {
    const auto it = lotteryViews_.find(id);
    if (it == lotteryViews_.end()) return;

    if (id == "lotofacil") set_title("Lotofácil — Monte seu jogo");
    else if (id == "megasena") set_title("Mega-Sena — Monte seu jogo");
    else if (id == "quina") set_title("Quina — Monte seu jogo");
    else if (id == "lotomania") set_title("Lotomania — Monte seu jogo");

    stack_.set_visible_child(id);
    it->second->onActivated();
}

} // namespace loterias
