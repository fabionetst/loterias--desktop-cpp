#pragma once

#include "data/HistoryRepository.hpp"
#include "data/LotteryConfigs.hpp"
#include "data/SavedGamesRepository.hpp"
#include "domain/Types.hpp"

#include <glibmm/dispatcher.h>
#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/flowbox.h>
#include <gtkmm/grid.h>
#include <gtkmm/label.h>
#include <gtkmm/scrolledwindow.h>

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace loterias {

class LotteryView : public Gtk::Box {
public:
    using BackCallback = std::function<void()>;

    LotteryView(
        LotteryConfig config,
        std::unique_ptr<LotteryGameModel> game,
        BackCallback onBack);
    ~LotteryView() override;

    void onActivated();

private:
    void buildUi(const BackCallback& onBack);
    void createNumberButtons();
    void loadLocalData();
    void startApiSync();
    void onSyncFinished();

    void onToggleNumber(int number);
    void onClearSelection();
    void onGenerate();
    void onMirror();
    void onSaveCurrent();
    void onLoadSaved(const SavedGame& game);
    void onCopyCombination();
    void onCopyPixKey();
    void onExportJson();

    void renderGame();
    void renderSummary(
        const std::vector<int>& current,
        const std::optional<std::vector<Statistic>>& stats,
        std::optional<int> previousContest,
        bool wasGenerated);
    void renderStatistics(const std::optional<std::vector<Statistic>>& stats);
    void renderSavedGames();
    void setSavedGamesStatus(const std::string& message, bool isError);
    void setHistoryStatus(const std::string& message);
    void clearChildren(Gtk::Box& container);
    void clearChildren(Gtk::FlowBox& container);
    void clearChildren(Gtk::Grid& container);

    LotteryConfig config_;
    std::unique_ptr<LotteryGameModel> game_;
    HistoryRepository history_;
    SavedGamesRepository savedGames_;

    std::string savedGamesStatus_ = "Nenhum jogo salvo ainda.";
    bool savedGamesHasError_ = false;
    bool apiSyncStartedOnce_ = false;

    std::atomic<bool> syncing_{false};
    std::mutex syncMutex_;
    HistoryInitialization pendingSyncResult_;
    std::vector<DrawRecord> pendingSyncDraws_;
    bool hasPendingSyncDraws_ = false;
    Glib::Dispatcher syncDispatcher_;
    std::thread syncThread_;

    // Widgets
    Gtk::ScrolledWindow* scroller_ = nullptr;
    Gtk::Label* selectionCountLabel_ = nullptr;
    Gtk::Label* selectionHintLabel_ = nullptr;
    Gtk::Grid* numberGrid_ = nullptr;
    std::map<int, Gtk::Button*> numberButtons_;

    Gtk::Label* resultMessageLabel_ = nullptr;
    Gtk::FlowBox* resultNumbersBox_ = nullptr;
    Gtk::Grid* statsGrid_ = nullptr;
    Gtk::Label* statsWarningLabel_ = nullptr;
    Gtk::Button* generateButton_ = nullptr;
    Gtk::Button* mirrorButton_ = nullptr;
    Gtk::Button* saveButton_ = nullptr;
    Gtk::Button* copyButton_ = nullptr;
    Gtk::Label* copyFeedbackLabel_ = nullptr;

    Gtk::Label* savedCountLabel_ = nullptr;
    Gtk::Label* savedStatusLabel_ = nullptr;
    Gtk::Box* savedListBox_ = nullptr;

    Gtk::Label* historyStatusLabel_ = nullptr;
    Gtk::Button* syncHistoryButton_ = nullptr;
    Gtk::Button* exportHistoryButton_ = nullptr;

    Gtk::Button* copyPixButton_ = nullptr;
    Gtk::Label* pixCopyFeedbackLabel_ = nullptr;
};

} // namespace loterias
