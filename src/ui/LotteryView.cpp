#include "ui/LotteryView.hpp"

#include "data/AppPaths.hpp"

#include <gdkmm/clipboard.h>
#include <gdkmm/display.h>
#include <giomm/file.h>
#include <gtkmm/adjustment.h>
#include <gtkmm/error.h>
#include <gtkmm/filedialog.h>
#include <gtkmm/filefilter.h>
#include <gtkmm/picture.h>
#include <gtkmm/window.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace loterias {

namespace {

constexpr const char* kPixKey = "4622b3ac-deeb-400b-9d6d-da90b2ff7c2d";

void copyTextToClipboard(const Glib::ustring& text) {
    if (auto display = Gdk::Display::get_default()) {
        if (auto clipboard = display->get_clipboard()) {
            clipboard->set_text(text);
        }
    }
}

std::string joinNumbers(const std::vector<int>& numbers, const std::string& sep) {
    std::ostringstream out;
    for (std::size_t i = 0; i < numbers.size(); ++i) {
        if (i > 0) out << sep;
        out << formatNumber(numbers[i]);
    }
    return out.str();
}

} // namespace

LotteryView::LotteryView(
    LotteryConfig config,
    std::unique_ptr<LotteryGameModel> game,
    BackCallback onBack)
    : Gtk::Box(Gtk::Orientation::VERTICAL),
      config_(config),
      game_(std::move(game)),
      history_(config),
      savedGames_(config) {
    set_expand(true);
    add_css_class("app-root");

    syncDispatcher_.connect(sigc::mem_fun(*this, &LotteryView::onSyncFinished));

    buildUi(onBack);
    loadLocalData();
}

LotteryView::~LotteryView() {
    if (syncThread_.joinable()) {
        syncThread_.join();
    }
}

void LotteryView::onActivated() {
    if (!apiSyncStartedOnce_) {
        apiSyncStartedOnce_ = true;
        startApiSync();
    }
}

void LotteryView::buildUi(const BackCallback& onBack) {
    scroller_ = Gtk::make_managed<Gtk::ScrolledWindow>();
    scroller_->set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
    scroller_->set_expand(true);
    append(*scroller_);

    auto* shell = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 16);
    shell->set_halign(Gtk::Align::CENTER);
    shell->set_size_request(1080, -1);
    shell->set_margin_start(24);
    shell->set_margin_end(24);
    shell->set_margin_bottom(24);
    scroller_->set_child(*shell);

    // Topbar
    auto* topbar = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 10);
    topbar->add_css_class("sim-topbar");
    topbar->set_margin_top(10);

    auto* brandMark = Gtk::make_managed<Gtk::Label>(config_.badge);
    brandMark->add_css_class("brand-mark");
    brandMark->set_valign(Gtk::Align::CENTER);
    topbar->append(*brandMark);

    auto* brandBox = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 0);
    brandBox->set_hexpand(true);
    brandBox->set_valign(Gtk::Align::CENTER);
    if (!config_.brandPrefix.empty()) {
        auto* p = Gtk::make_managed<Gtk::Label>(config_.brandPrefix);
        p->add_css_class("brand-text");
        brandBox->append(*p);
    }
    auto* accent = Gtk::make_managed<Gtk::Label>(config_.brandAccent);
    accent->add_css_class("brand-text");
    accent->add_css_class("brand-accent");
    brandBox->append(*accent);
    topbar->append(*brandBox);

    auto* backBtn = Gtk::make_managed<Gtk::Button>("← Voltar à tela inicial");
    backBtn->add_css_class("topbar-home-btn");
    backBtn->set_cursor("pointer");
    backBtn->signal_clicked().connect(onBack);
    topbar->append(*backBtn);
    shell->append(*topbar);

    // Intro
    auto* intro = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 6);
    intro->set_halign(Gtk::Align::CENTER);
    intro->set_margin_top(20);
    intro->set_margin_bottom(14);

    auto* eyebrow = Gtk::make_managed<Gtk::Label>("SEU JOGO, DO SEU JEITO");
    eyebrow->add_css_class("eyebrow");
    intro->append(*eyebrow);

    auto* heroRow = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 10);
    heroRow->set_halign(Gtk::Align::CENTER);
    auto* lead = Gtk::make_managed<Gtk::Label>(config_.heroLead);
    lead->add_css_class("hero-title");
    heroRow->append(*lead);
    auto* heroAccent = Gtk::make_managed<Gtk::Label>(config_.heroAccent);
    heroAccent->add_css_class("hero-title-accent");
    heroRow->append(*heroAccent);
    intro->append(*heroRow);

    auto* heroCopy = Gtk::make_managed<Gtk::Label>(config_.heroCopy);
    heroCopy->add_css_class("hero-copy");
    heroCopy->set_wrap(true);
    heroCopy->set_justify(Gtk::Justification::CENTER);
    intro->append(*heroCopy);
    shell->append(*intro);

    // Workspace: Picker (left) + Summary (right)
    auto* workspace = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 20);
    workspace->set_valign(Gtk::Align::START);
    shell->append(*workspace);

    // Picker Card
    auto* pickerCard = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 18);
    pickerCard->add_css_class("card");
    pickerCard->set_hexpand(true);
    pickerCard->set_valign(Gtk::Align::START);
    workspace->append(*pickerCard);

    auto* pickerHeader = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 16);
    auto* pickerTitleCol = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);
    pickerTitleCol->set_hexpand(true);

    auto* pk = Gtk::make_managed<Gtk::Label>("01 / ESCOLHA SUAS DEZENAS");
    pk->add_css_class("section-kicker");
    pk->set_xalign(0.0f);
    pickerTitleCol->append(*pk);

    auto* pt = Gtk::make_managed<Gtk::Label>("Marque seu volante");
    pt->add_css_class("card-title");
    pt->set_xalign(0.0f);
    pickerTitleCol->append(*pt);

    auto* ps = Gtk::make_managed<Gtk::Label>(config_.pickerSubtitle);
    ps->add_css_class("muted");
    ps->set_xalign(0.0f);
    pickerTitleCol->append(*ps);
    pickerHeader->append(*pickerTitleCol);

    auto* countBox = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 2);
    countBox->add_css_class("selection-count-box");
    countBox->set_valign(Gtk::Align::CENTER);
    selectionCountLabel_ = Gtk::make_managed<Gtk::Label>("00");
    selectionCountLabel_->add_css_class("selection-count-val");
    countBox->append(*selectionCountLabel_);
    auto* totalLbl = Gtk::make_managed<Gtk::Label>(" / " + std::to_string(config_.gameSize));
    totalLbl->add_css_class("selection-count-total");
    countBox->append(*totalLbl);
    pickerHeader->append(*countBox);
    pickerCard->append(*pickerHeader);

    numberGrid_ = Gtk::make_managed<Gtk::Grid>();
    numberGrid_->set_column_spacing(config_.gridColumns > 5 ? 7 : 10);
    numberGrid_->set_row_spacing(config_.gridColumns > 5 ? 7 : 10);
    numberGrid_->set_column_homogeneous(true);
    numberGrid_->set_row_homogeneous(true);
    numberGrid_->set_halign(Gtk::Align::FILL);
    createNumberButtons();
    pickerCard->append(*numberGrid_);

    auto* pickerFooter = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 12);
    pickerFooter->set_margin_top(6);
    selectionHintLabel_ = Gtk::make_managed<Gtk::Label>("Nenhuma dezena selecionada");
    selectionHintLabel_->add_css_class("muted");
    selectionHintLabel_->set_hexpand(true);
    selectionHintLabel_->set_xalign(0.0f);
    pickerFooter->append(*selectionHintLabel_);

    auto* clearBtn = Gtk::make_managed<Gtk::Button>("Limpar seleção");
    clearBtn->add_css_class("text-btn");
    clearBtn->set_cursor("pointer");
    clearBtn->signal_clicked().connect(sigc::mem_fun(*this, &LotteryView::onClearSelection));
    pickerFooter->append(*clearBtn);
    pickerCard->append(*pickerFooter);

    // Summary Card
    auto* summaryCard = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 10);
    summaryCard->add_css_class("card");
    summaryCard->set_size_request(360, -1);
    summaryCard->set_valign(Gtk::Align::START);
    workspace->append(*summaryCard);

    auto* sumTop = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
    auto* sk = Gtk::make_managed<Gtk::Label>("02 / SUA COMBINAÇÃO");
    sk->add_css_class("section-kicker");
    sk->set_hexpand(true);
    sk->set_xalign(0.0f);
    sumTop->append(*sk);
    auto* spark = Gtk::make_managed<Gtk::Label>("✳");
    spark->add_css_class("summary-spark");
    sumTop->append(*spark);
    summaryCard->append(*sumTop);

    auto* st = Gtk::make_managed<Gtk::Label>("Seu jogo");
    st->add_css_class("card-title");
    st->set_xalign(0.0f);
    summaryCard->append(*st);

    resultMessageLabel_ = Gtk::make_managed<Gtk::Label>("Suas dezenas vão aparecer aqui.");
    resultMessageLabel_->add_css_class("result-message");
    resultMessageLabel_->set_wrap(true);
    resultMessageLabel_->set_xalign(0.0f);
    summaryCard->append(*resultMessageLabel_);

    resultNumbersBox_ = Gtk::make_managed<Gtk::FlowBox>();
    resultNumbersBox_->set_selection_mode(Gtk::SelectionMode::NONE);
    resultNumbersBox_->set_row_spacing(6);
    resultNumbersBox_->set_column_spacing(6);
    resultNumbersBox_->set_max_children_per_line(8);
    resultNumbersBox_->set_min_children_per_line(1);
    resultNumbersBox_->set_size_request(-1, 56);
    summaryCard->append(*resultNumbersBox_);

    auto* divider = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL);
    divider->add_css_class("stats-divider");
    divider->set_margin_top(6);
    divider->set_margin_bottom(4);
    summaryCard->append(*divider);

    auto* statsHeading = Gtk::make_managed<Gtk::Label>("ANÁLISE ESTATÍSTICA");
    statsHeading->add_css_class("stats-heading");
    statsHeading->set_xalign(0.0f);
    summaryCard->append(*statsHeading);

    statsGrid_ = Gtk::make_managed<Gtk::Grid>();
    statsGrid_->set_column_spacing(8);
    statsGrid_->set_row_spacing(8);
    statsGrid_->set_column_homogeneous(true);
    summaryCard->append(*statsGrid_);

    statsWarningLabel_ = Gtk::make_managed<Gtk::Label>(config_.statsPlaceholderHint);
    statsWarningLabel_->add_css_class("stats-warning");
    statsWarningLabel_->add_css_class("is-neutral");
    statsWarningLabel_->set_wrap(true);
    statsWarningLabel_->set_xalign(0.0f);
    summaryCard->append(*statsWarningLabel_);

    auto* actionsBox = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 8);
    actionsBox->set_margin_top(8);

    generateButton_ = Gtk::make_managed<Gtk::Button>("✳ Gerar combinação");
    generateButton_->add_css_class("btn-primary");
    generateButton_->set_cursor("pointer");
    generateButton_->set_sensitive(false);
    generateButton_->signal_clicked().connect(sigc::mem_fun(*this, &LotteryView::onGenerate));
    actionsBox->append(*generateButton_);

    if (config_.mirrorEnabled) {
        mirrorButton_ = Gtk::make_managed<Gtk::Button>("Jogo espelho");
        mirrorButton_->add_css_class("btn-secondary");
        mirrorButton_->set_cursor("pointer");
        mirrorButton_->set_sensitive(false);
        mirrorButton_->signal_clicked().connect(sigc::mem_fun(*this, &LotteryView::onMirror));
        actionsBox->append(*mirrorButton_);
    }

    saveButton_ = Gtk::make_managed<Gtk::Button>("Salvar jogo");
    saveButton_->add_css_class("btn-secondary");
    saveButton_->set_cursor("pointer");
    saveButton_->set_sensitive(false);
    saveButton_->signal_clicked().connect(sigc::mem_fun(*this, &LotteryView::onSaveCurrent));
    actionsBox->append(*saveButton_);

    copyButton_ = Gtk::make_managed<Gtk::Button>("Copiar dezenas");
    copyButton_->add_css_class("btn-secondary");
    copyButton_->set_cursor("pointer");
    copyButton_->set_sensitive(false);
    copyButton_->signal_clicked().connect(sigc::mem_fun(*this, &LotteryView::onCopyCombination));
    actionsBox->append(*copyButton_);

    summaryCard->append(*actionsBox);

    copyFeedbackLabel_ = Gtk::make_managed<Gtk::Label>("");
    copyFeedbackLabel_->add_css_class("copy-feedback");
    copyFeedbackLabel_->set_justify(Gtk::Justification::CENTER);
    copyFeedbackLabel_->set_wrap(true);
    summaryCard->append(*copyFeedbackLabel_);

    // Saved Games Panel
    auto* savedCard = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 12);
    savedCard->add_css_class("card");
    shell->append(*savedCard);

    auto* savedHeader = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 12);
    auto* savedTitleCol = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);
    savedTitleCol->set_hexpand(true);

    auto* svK = Gtk::make_managed<Gtk::Label>("SEUS JOGOS");
    svK->add_css_class("section-kicker");
    svK->set_xalign(0.0f);
    savedTitleCol->append(*svK);

    auto* svT = Gtk::make_managed<Gtk::Label>("Jogos salvos");
    svT->add_css_class("card-title");
    svT->set_xalign(0.0f);
    savedTitleCol->append(*svT);

    auto* svD = Gtk::make_managed<Gtk::Label>(
        "Salvos localmente neste computador. Os pontos são conferidos em todos os concursos do histórico.");
    svD->add_css_class("muted");
    svD->set_xalign(0.0f);
    savedTitleCol->append(*svD);
    savedHeader->append(*savedTitleCol);

    savedCountLabel_ = Gtk::make_managed<Gtk::Label>("0 jogos salvos");
    savedCountLabel_->add_css_class("saved-games-count");
    savedCountLabel_->set_valign(Gtk::Align::CENTER);
    savedHeader->append(*savedCountLabel_);
    savedCard->append(*savedHeader);

    savedStatusLabel_ = Gtk::make_managed<Gtk::Label>("Nenhum jogo salvo ainda.");
    savedStatusLabel_->add_css_class("saved-games-status");
    savedStatusLabel_->set_xalign(0.0f);
    savedCard->append(*savedStatusLabel_);

    savedListBox_ = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 12);
    savedCard->append(*savedListBox_);

    // History Panel
    auto* historyCard = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 18);
    historyCard->add_css_class("card");
    historyCard->set_valign(Gtk::Align::CENTER);
    shell->append(*historyCard);

    auto* historyInfoCol = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);
    historyInfoCol->set_hexpand(true);

    historyStatusLabel_ = Gtk::make_managed<Gtk::Label>("Carregando histórico de resultados...");
    historyStatusLabel_->add_css_class("history-status");
    historyStatusLabel_->set_wrap(true);
    historyStatusLabel_->set_xalign(0.0f);
    historyInfoCol->append(*historyStatusLabel_);

    auto* historyNote = Gtk::make_managed<Gtk::Label>(
        "Atualizações ficam salvas no cache local do usuário. Exporte o JSON para atualizar a base do projeto.");
    historyNote->add_css_class("history-note");
    historyNote->set_wrap(true);
    historyNote->set_xalign(0.0f);
    historyInfoCol->append(*historyNote);
    historyCard->append(*historyInfoCol);

    auto* historyActions = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 8);
    historyActions->set_size_request(210, -1);

    syncHistoryButton_ = Gtk::make_managed<Gtk::Button>("Atualizar histórico");
    syncHistoryButton_->add_css_class("btn-secondary");
    syncHistoryButton_->set_cursor("pointer");
    syncHistoryButton_->signal_clicked().connect(sigc::mem_fun(*this, &LotteryView::startApiSync));
    historyActions->append(*syncHistoryButton_);

    exportHistoryButton_ = Gtk::make_managed<Gtk::Button>("Exportar histórico JSON");
    exportHistoryButton_->add_css_class("btn-secondary");
    exportHistoryButton_->set_cursor("pointer");
    exportHistoryButton_->set_sensitive(false);
    exportHistoryButton_->signal_clicked().connect(sigc::mem_fun(*this, &LotteryView::onExportJson));
    historyActions->append(*exportHistoryButton_);
    historyCard->append(*historyActions);

    // Donation Card
    auto* donationCard = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 28);
    donationCard->add_css_class("card");
    shell->append(*donationCard);

    auto* donationCol = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 8);
    donationCol->set_hexpand(true);
    donationCol->set_valign(Gtk::Align::CENTER);

    auto* dk = Gtk::make_managed<Gtk::Label>("APOIE O PROJETO");
    dk->add_css_class("section-kicker");
    dk->set_xalign(0.0f);
    donationCol->append(*dk);

    auto* dt = Gtk::make_managed<Gtk::Label>("Gostou do simulador?");
    dt->add_css_class("card-title");
    dt->set_xalign(0.0f);
    donationCol->append(*dt);

    auto* dd = Gtk::make_managed<Gtk::Label>(
        "Se quiser ajudar a manter o projeto, você pode contribuir com qualquer valor via Pix.");
    dd->add_css_class("muted");
    dd->set_wrap(true);
    dd->set_xalign(0.0f);
    donationCol->append(*dd);

    auto* pixPanel = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 8);
    pixPanel->add_css_class("pix-panel");
    pixPanel->set_margin_top(6);

    auto* pixLbl = Gtk::make_managed<Gtk::Label>("Chave Pix aleatória");
    pixLbl->add_css_class("muted");
    pixLbl->set_xalign(0.0f);
    pixPanel->append(*pixLbl);

    auto* pixRow = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 12);
    auto* pixKeyLbl = Gtk::make_managed<Gtk::Label>(kPixKey);
    pixKeyLbl->add_css_class("pix-key-value");
    pixKeyLbl->set_selectable(true);
    pixKeyLbl->set_hexpand(true);
    pixKeyLbl->set_xalign(0.0f);
    pixRow->append(*pixKeyLbl);

    copyPixButton_ = Gtk::make_managed<Gtk::Button>("Copiar chave Pix");
    copyPixButton_->add_css_class("btn-primary");
    copyPixButton_->set_cursor("pointer");
    copyPixButton_->signal_clicked().connect(sigc::mem_fun(*this, &LotteryView::onCopyPixKey));
    pixRow->append(*copyPixButton_);
    pixPanel->append(*pixRow);

    pixCopyFeedbackLabel_ = Gtk::make_managed<Gtk::Label>("");
    pixCopyFeedbackLabel_->add_css_class("copy-feedback");
    pixCopyFeedbackLabel_->set_xalign(0.0f);
    pixPanel->append(*pixCopyFeedbackLabel_);
    donationCol->append(*pixPanel);
    donationCard->append(*donationCol);

    const auto qrPath = resolveResourceFile("assets/qrcode.png");
    std::error_code ec;
    if (std::filesystem::exists(qrPath, ec)) {
        auto* qrCol = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 6);
        qrCol->set_valign(Gtk::Align::CENTER);
        auto* qrBox = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL);
        qrBox->add_css_class("pix-qr-box");
        auto* pic = Gtk::make_managed<Gtk::Picture>(qrPath.string());
        pic->set_can_shrink(true);
        pic->set_size_request(168, 172);
        qrBox->append(*pic);
        qrCol->append(*qrBox);

        auto* qrCaption = Gtk::make_managed<Gtk::Label>("Ou escaneie com a câmera do banco.");
        qrCaption->add_css_class("muted");
        qrCaption->set_justify(Gtk::Justification::CENTER);
        qrCaption->set_wrap(true);
        qrCol->append(*qrCaption);
        donationCard->append(*qrCol);
    }

    // Footer
    auto* footer = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);
    footer->add_css_class("footer-bar");
    footer->set_margin_top(6);
    auto* f1 = Gtk::make_managed<Gtk::Label>("Feito para ajudar você a montar seu jogo.");
    f1->add_css_class("footer-text");
    footer->append(*f1);
    auto* f2 = Gtk::make_managed<Gtk::Label>(
        "Este simulador é independente e não possui vínculo com a Caixa Econômica Federal. "
        "Loterias são jogos de azar. Jogue com responsabilidade.");
    f2->add_css_class("footer-text");
    f2->set_wrap(true);
    footer->append(*f2);
    shell->append(*footer);
}

void LotteryView::createNumberButtons() {
    const int cols = config_.gridColumns;
    const bool compact = cols >= 10;
    for (int i = 0; i < config_.numberCount; ++i) {
        const int number = config_.minimumNumber + i;
        auto* btn = Gtk::make_managed<Gtk::Button>(formatNumber(number));
        btn->add_css_class("number-btn");
        if (compact) btn->add_css_class("number-btn-compact");
        btn->set_cursor("pointer");
        btn->set_tooltip_text("Dezena " + formatNumber(number));
        btn->signal_clicked().connect([this, number]() { onToggleNumber(number); });

        numberGrid_->attach(*btn, i % cols, i / cols, 1, 1);
        numberButtons_[number] = btn;
    }
}

void LotteryView::loadLocalData() {
    const auto savedRes = savedGames_.load();
    savedGamesStatus_ = savedRes.message;
    savedGamesHasError_ = savedRes.hasError;

    const auto localRes = history_.loadLocal();
    setHistoryStatus(localRes.message);
    exportHistoryButton_->set_sensitive(localRes.ready);

    renderGame();
    renderSavedGames();
}

void LotteryView::startApiSync() {
    if (syncing_.exchange(true)) return;
    if (syncThread_.joinable()) {
        syncThread_.join();
    }

    syncHistoryButton_->set_sensitive(false);
    setHistoryStatus(history_.describe() + " Consultando a API pública...");

    const LotteryConfig cfg = config_;
    syncThread_ = std::thread([this, cfg]() {
        HistoryRepository workerRepo(cfg);
        workerRepo.loadLocal();
        auto result = workerRepo.synchronizeFromApi();
        {
            std::lock_guard<std::mutex> lock(syncMutex_);
            pendingSyncResult_ = std::move(result);
            if (workerRepo.isReady()) {
                pendingSyncDraws_ = workerRepo.records();
                hasPendingSyncDraws_ = true;
            } else {
                hasPendingSyncDraws_ = false;
            }
        }
        syncDispatcher_.emit();
    });
}

void LotteryView::onSyncFinished() {
    HistoryInitialization res;
    std::vector<DrawRecord> updatedDraws;
    bool gotDraws = false;
    {
        std::lock_guard<std::mutex> lock(syncMutex_);
        res = std::move(pendingSyncResult_);
        if (hasPendingSyncDraws_) {
            updatedDraws = std::move(pendingSyncDraws_);
            gotDraws = true;
            hasPendingSyncDraws_ = false;
        }
    }

    syncing_.store(false);
    syncHistoryButton_->set_sensitive(true);

    if (gotDraws && !updatedDraws.empty()) {
        history_.loadLocal();
    }
    setHistoryStatus(res.message);
    exportHistoryButton_->set_sensitive(history_.isReady());

    renderGame();
    renderSavedGames();
}

void LotteryView::onToggleNumber(int number) {
    if (!game_->toggle(number)) {
        selectionHintLabel_->set_text(
            "Você já marcou o limite de " + std::to_string(config_.gameSize) + " dezenas.");
        return;
    }
    copyFeedbackLabel_->set_text("");
    renderGame();
}

void LotteryView::onClearSelection() {
    game_->clear();
    copyFeedbackLabel_->set_text("");
    renderGame();
}

void LotteryView::onGenerate() {
    const auto result = game_->generate(history_.records());
    if (!result.success) {
        resultMessageLabel_->set_text(result.message);
        return;
    }
    copyFeedbackLabel_->set_text("");
    renderGame();
}

void LotteryView::onMirror() {
    if (!game_->mirror()) {
        resultMessageLabel_->set_text(
            "Selecione " + std::to_string(config_.gameSize) + " dezenas para gerar o espelho.");
        return;
    }
    copyFeedbackLabel_->set_text("");
    renderGame();
    selectionHintLabel_->set_text("Jogo espelho carregado no volante.");
}

void LotteryView::onSaveCurrent() {
    const auto res = savedGames_.save(game_->numbers());
    if (res.status == SaveGameStatus::Duplicate) {
        setSavedGamesStatus("Esse jogo já está salvo na lista.", false);
        return;
    }
    if (res.status == SaveGameStatus::Error) {
        setSavedGamesStatus(res.message, true);
        return;
    }

    savedGamesStatus_ = "Jogo salvo neste computador.";
    savedGamesHasError_ = false;
    renderSavedGames();
}

void LotteryView::onLoadSaved(const SavedGame& game) {
    game_->select(game.dezenas);
    copyFeedbackLabel_->set_text("");
    renderGame();
    selectionHintLabel_->set_text("Jogo salvo carregado no volante.");
    if (auto vadj = scroller_->get_vadjustment()) {
        vadj->set_value(0.0);
    }
}

void LotteryView::onCopyCombination() {
    const auto current = game_->numbers();
    if (static_cast<int>(current.size()) != config_.gameSize) return;
    copyTextToClipboard(joinNumbers(current, " - "));
    copyFeedbackLabel_->remove_css_class("is-error");
    copyFeedbackLabel_->set_text("Dezenas copiadas!");
}

void LotteryView::onCopyPixKey() {
    copyTextToClipboard(kPixKey);
    pixCopyFeedbackLabel_->remove_css_class("is-error");
    pixCopyFeedbackLabel_->set_text("Chave Pix copiada. Agora é só colar no app do seu banco.");
}

void LotteryView::onExportJson() {
    if (!history_.isReady()) return;

    auto dialog = Gtk::FileDialog::create();
    dialog->set_title("Exportar histórico JSON");
    const auto filename = std::filesystem::path(config_.dataPath).filename().string();
    dialog->set_initial_name(filename);

    auto filter = Gtk::FileFilter::create();
    filter->set_name("Arquivos JSON");
    filter->add_pattern("*.json");
    auto filters = Gio::ListStore<Gtk::FileFilter>::create();
    filters->append(filter);
    dialog->set_filters(filters);

    auto* win = dynamic_cast<Gtk::Window*>(get_root());
    dialog->save(*win, [this, dialog](const Glib::RefPtr<Gio::AsyncResult>& result) {
        try {
            auto file = dialog->save_finish(result);
            if (!file) return;
            const auto path = file->get_path();
            if (path.empty()) return;

            std::ofstream out(path, std::ios::trunc);
            if (!out.is_open()) {
                setHistoryStatus("Não foi possível salvar o arquivo em " + path + ".");
                return;
            }
            out << history_.exportJson();
            out.close();
            setHistoryStatus(
                history_.describe() + " JSON exportado para " + path + ".");
        } catch (const Gtk::DialogError&) {
            // Usuário cancelou o diálogo.
        } catch (const Glib::Error& e) {
            setHistoryStatus(std::string("Erro ao exportar JSON: ") + e.what());
        }
    });
}

void LotteryView::renderGame() {
    const auto current = game_->numbers();
    selectionCountLabel_->set_text(formatNumber(static_cast<int>(current.size())));

    if (current.empty()) {
        selectionHintLabel_->set_text("Nenhuma dezena selecionada");
    } else if (current.size() == 1) {
        selectionHintLabel_->set_text("1 dezena selecionada");
    } else {
        selectionHintLabel_->set_text(std::to_string(current.size()) + " dezenas selecionadas");
    }

    for (auto& [num, btn] : numberButtons_) {
        const bool selected = std::binary_search(current.begin(), current.end(), num);
        if (selected) {
            btn->add_css_class("is-selected");
        } else {
            btn->remove_css_class("is-selected");
        }
    }

    const bool isComplete = static_cast<int>(current.size()) == config_.gameSize;
    generateButton_->set_sensitive(history_.isReady());
    saveButton_->set_sensitive(isComplete);
    copyButton_->set_sensitive(isComplete);
    if (mirrorButton_) {
        mirrorButton_->set_sensitive(isComplete);
    }

    const auto stats = game_->analyze(current, history_.records());
    const auto prevContest = history_.findDrawnContest(current);
    const bool generated = game_->wasGenerated(current);
    renderSummary(current, stats, prevContest, generated);
}

void LotteryView::renderSummary(
    const std::vector<int>& current,
    const std::optional<std::vector<Statistic>>& stats,
    std::optional<int> previousContest,
    bool wasGenerated) {
    clearChildren(*resultNumbersBox_);
    renderStatistics(stats);

    if (current.empty()) {
        auto* placeholder = Gtk::make_managed<Gtk::Label>("Escolha números no volante");
        placeholder->add_css_class("result-placeholder");
        resultNumbersBox_->append(*placeholder);
        resultMessageLabel_->set_text("Suas dezenas vão aparecer aqui.");
        return;
    }

    for (int number : current) {
        auto* ball = Gtk::make_managed<Gtk::Label>(formatNumber(number));
        ball->add_css_class("result-ball");
        ball->set_halign(Gtk::Align::CENTER);
        ball->set_valign(Gtk::Align::CENTER);
        resultNumbersBox_->append(*ball);
    }

    if (static_cast<int>(current.size()) < config_.gameSize) {
        const int missing = config_.gameSize - static_cast<int>(current.size());
        resultMessageLabel_->set_text(
            "Faltam " + std::to_string(missing) + (missing == 1 ? " dezena" : " dezenas") +
            " para completar.");
        return;
    }

    bool allWithinRange = true;
    if (stats) {
        for (const auto& s : *stats) {
            if (!s.withinRange()) {
                allWithinRange = false;
                break;
            }
        }
    }

    if (previousContest) {
        resultMessageLabel_->set_text(
            "Essa combinação já saiu no concurso " + std::to_string(*previousContest) + ".");
    } else if (wasGenerated) {
        resultMessageLabel_->set_text("Sugestão inédita dentro das faixas estatísticas.");
    } else if (allWithinRange) {
        resultMessageLabel_->set_text("Combinação inédita dentro das faixas estatísticas.");
    } else {
        resultMessageLabel_->set_text("Combinação fora de uma ou mais faixas estatísticas.");
    }
}

void LotteryView::renderStatistics(const std::optional<std::vector<Statistic>>& stats) {
    clearChildren(*statsGrid_);

    if (!stats) {
        auto* placeholder = Gtk::make_managed<Gtk::Label>(
            !history_.isReady()
                ? "Carregando o histórico para analisar as dezenas."
                : "Marque " + std::to_string(config_.gameSize) + " dezenas para conferir as estatísticas.");
        placeholder->add_css_class("muted");
        placeholder->set_wrap(true);
        placeholder->set_xalign(0.0f);
        statsGrid_->attach(*placeholder, 0, 0, 2, 1);

        statsWarningLabel_->remove_css_class("is-within-range");
        statsWarningLabel_->remove_css_class("is-outside-range");
        statsWarningLabel_->add_css_class("is-neutral");
        statsWarningLabel_->set_text(
            "A análise considera jogos completos de " + std::to_string(config_.gameSize) + " dezenas.");
        return;
    }

    std::vector<Statistic> outside;
    for (std::size_t i = 0; i < stats->size(); ++i) {
        const auto& s = (*stats)[i];
        const bool ok = s.withinRange();
        if (!ok) outside.push_back(s);

        auto* tile = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
        tile->add_css_class("stat-item");
        tile->add_css_class(ok ? "is-within-range" : "is-outside-range");

        auto* topRow = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        auto* lbl = Gtk::make_managed<Gtk::Label>(s.label);
        lbl->add_css_class("stat-label");
        lbl->set_hexpand(true);
        lbl->set_xalign(0.0f);
        lbl->set_wrap(true);
        topRow->append(*lbl);

        auto* val = Gtk::make_managed<Gtk::Label>(std::to_string(s.value));
        val->add_css_class("stat-value");
        topRow->append(*val);
        tile->append(*topRow);

        auto* target = Gtk::make_managed<Gtk::Label>(
            config_.rangeLabel + " " + std::to_string(s.minimum) + "–" + std::to_string(s.maximum));
        target->add_css_class("stat-target");
        target->set_xalign(0.0f);
        tile->append(*target);

        statsGrid_->attach(*tile, static_cast<int>(i % 2), static_cast<int>(i / 2), 1, 1);
    }

    statsWarningLabel_->remove_css_class("is-neutral");
    statsWarningLabel_->remove_css_class("is-within-range");
    statsWarningLabel_->remove_css_class("is-outside-range");
    if (outside.empty()) {
        statsWarningLabel_->add_css_class("is-within-range");
        statsWarningLabel_->set_text("Todas as estatísticas estão dentro das faixas definidas.");
    } else {
        statsWarningLabel_->add_css_class("is-outside-range");
        std::ostringstream out;
        out << "Fora da faixa: ";
        for (std::size_t i = 0; i < outside.size(); ++i) {
            if (i > 0) out << ", ";
            out << outside[i].label << " (" << outside[i].value << "; "
                << config_.rangeLabel << " " << outside[i].minimum << "–" << outside[i].maximum << ")";
        }
        out << ".";
        statsWarningLabel_->set_text(out.str());
    }
}

void LotteryView::renderSavedGames() {
    const auto& games = savedGames_.all();
    savedCountLabel_->set_text(
        std::to_string(games.size()) + (games.size() == 1 ? " jogo salvo" : " jogos salvos"));
    setSavedGamesStatus(savedGamesStatus_, savedGamesHasError_);
    clearChildren(*savedListBox_);

    if (games.empty()) {
        auto* empty = Gtk::make_managed<Gtk::Label>("Seus jogos salvos aparecerão aqui.");
        empty->add_css_class("muted");
        empty->set_xalign(0.0f);
        savedListBox_->append(*empty);
        return;
    }

    const auto& records = history_.records();
    const bool hasHistory = !records.empty();

    for (const auto& game : games) {
        auto* card = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 10);
        card->add_css_class("saved-game-card");

        auto* dateLbl = Gtk::make_managed<Gtk::Label>("Salvo em " + game.salvoEm);
        dateLbl->add_css_class("saved-game-date");
        dateLbl->set_xalign(0.0f);
        card->append(*dateLbl);

        auto* loadBtn = Gtk::make_managed<Gtk::Button>();
        loadBtn->add_css_class("saved-game-load-btn");
        loadBtn->set_cursor("pointer");

        auto* loadRow = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 12);
        auto* numsFlow = Gtk::make_managed<Gtk::FlowBox>();
        numsFlow->set_selection_mode(Gtk::SelectionMode::NONE);
        numsFlow->set_row_spacing(4);
        numsFlow->set_column_spacing(4);
        numsFlow->set_max_children_per_line(15);
        numsFlow->set_hexpand(true);
        for (int number : game.dezenas) {
            auto* ball = Gtk::make_managed<Gtk::Label>(formatNumber(number));
            ball->add_css_class("result-ball");
            numsFlow->append(*ball);
        }
        loadRow->append(*numsFlow);

        auto* hint = Gtk::make_managed<Gtk::Label>("Carregar no volante");
        hint->add_css_class("saved-game-load-hint");
        hint->set_valign(Gtk::Align::CENTER);
        loadRow->append(*hint);
        loadBtn->set_child(*loadRow);

        const SavedGame gameCopy = game;
        loadBtn->signal_clicked().connect([this, gameCopy]() { onLoadSaved(gameCopy); });
        card->append(*loadBtn);

        auto* scoreTitle = Gtk::make_managed<Gtk::Label>(
            hasHistory
                ? "Acertos por faixa nos " + std::to_string(records.size()) + " concursos"
                : "Aguardando histórico para conferir os acertos");
        scoreTitle->add_css_class("saved-game-score-title");
        scoreTitle->set_xalign(0.0f);
        card->append(*scoreTitle);

        if (hasHistory) {
            const auto scores = savedGames_.countPrizeTiers(game.dezenas, records);
            auto* tiersGrid = Gtk::make_managed<Gtk::Grid>();
            tiersGrid->set_column_spacing(8);
            tiersGrid->set_row_spacing(8);
            tiersGrid->set_column_homogeneous(true);

            for (std::size_t i = 0; i < config_.prizeTiers.size(); ++i) {
                const int tier = config_.prizeTiers[i];
                const auto it = scores.find(tier);
                const int hits = it != scores.end() ? it->second : 0;

                auto* tierBox = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
                tierBox->add_css_class("saved-game-tier");

                auto* tLbl = Gtk::make_managed<Gtk::Label>(std::to_string(tier) + " acertos");
                tLbl->add_css_class("saved-game-tier-label");
                tLbl->set_xalign(0.0f);
                tierBox->append(*tLbl);

                auto* tVal = Gtk::make_managed<Gtk::Label>(std::to_string(hits));
                tVal->add_css_class("saved-game-tier-value");
                tVal->set_xalign(0.0f);
                tierBox->append(*tVal);

                tiersGrid->attach(
                    *tierBox,
                    static_cast<int>(i % config_.tierColumns),
                    static_cast<int>(i / config_.tierColumns),
                    1, 1);
            }
            card->append(*tiersGrid);
        }

        savedListBox_->append(*card);
    }
}

void LotteryView::setSavedGamesStatus(const std::string& message, bool isError) {
    if (isError) {
        savedStatusLabel_->add_css_class("is-error");
    } else {
        savedStatusLabel_->remove_css_class("is-error");
    }
    savedStatusLabel_->set_text(message);
}

void LotteryView::setHistoryStatus(const std::string& message) {
    historyStatusLabel_->set_text(message);
}

void LotteryView::clearChildren(Gtk::Box& container) {
    while (auto* child = container.get_first_child()) {
        container.remove(*child);
    }
}

void LotteryView::clearChildren(Gtk::FlowBox& container) {
    while (auto* child = container.get_first_child()) {
        container.remove(*child);
    }
}

void LotteryView::clearChildren(Gtk::Grid& container) {
    while (auto* child = container.get_first_child()) {
        container.remove(*child);
    }
}

} // namespace loterias
