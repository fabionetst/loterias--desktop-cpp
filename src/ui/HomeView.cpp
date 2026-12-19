#include "ui/HomeView.hpp"

#include <gtkmm/button.h>
#include <gtkmm/grid.h>
#include <gtkmm/label.h>
#include <gtkmm/scrolledwindow.h>

namespace loterias {

HomeView::HomeView(const std::vector<LotteryConfig>& configs, OpenCallback onOpen)
    : Gtk::Box(Gtk::Orientation::VERTICAL) {
    set_expand(true);
    add_css_class("app-root");

    auto* scroller = Gtk::make_managed<Gtk::ScrolledWindow>();
    scroller->set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
    scroller->set_expand(true);
    append(*scroller);

    auto* outer = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
    outer->set_halign(Gtk::Align::CENTER);
    outer->set_size_request(920, -1);
    outer->set_margin_start(28);
    outer->set_margin_end(28);
    scroller->set_child(*outer);

    // Header
    auto* header = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 12);
    header->add_css_class("home-topbar");
    header->set_margin_top(12);

    auto* brandMark = Gtk::make_managed<Gtk::Label>("L");
    brandMark->add_css_class("brand-mark");
    brandMark->set_halign(Gtk::Align::CENTER);
    brandMark->set_valign(Gtk::Align::CENTER);
    header->append(*brandMark);

    auto* brandText = Gtk::make_managed<Gtk::Label>("Loterias");
    brandText->add_css_class("brand-text");
    brandText->set_hexpand(true);
    brandText->set_halign(Gtk::Align::START);
    header->append(*brandText);

    auto* headerLabel = Gtk::make_managed<Gtk::Label>("Simuladores independentes");
    headerLabel->add_css_class("header-label");
    header->append(*headerLabel);
    outer->append(*header);

    // Intro
    auto* intro = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 10);
    intro->set_margin_top(52);
    intro->set_margin_bottom(34);
    intro->set_halign(Gtk::Align::START);

    auto* eyebrow = Gtk::make_managed<Gtk::Label>("ESCOLHA SEU JOGO");
    eyebrow->add_css_class("eyebrow");
    eyebrow->set_halign(Gtk::Align::START);
    intro->append(*eyebrow);

    auto* title = Gtk::make_managed<Gtk::Label>("Qual loteria você quer jogar?");
    title->add_css_class("home-title");
    title->set_wrap(true);
    title->set_xalign(0.0f);
    intro->append(*title);

    auto* desc = Gtk::make_managed<Gtk::Label>(
        "Acesse um simulador para montar combinações e conferir estatísticas.");
    desc->add_css_class("home-description");
    desc->set_wrap(true);
    desc->set_xalign(0.0f);
    intro->append(*desc);
    outer->append(*intro);

    // 2x2 Lottery cards grid
    auto* grid = Gtk::make_managed<Gtk::Grid>();
    grid->set_column_spacing(16);
    grid->set_row_spacing(16);
    grid->set_column_homogeneous(true);
    grid->set_margin_bottom(56);

    for (std::size_t i = 0; i < configs.size(); ++i) {
        const auto& cfg = configs[i];
        auto* cardBtn = Gtk::make_managed<Gtk::Button>();
        cardBtn->add_css_class("home-card-btn");
        cardBtn->set_hexpand(true);
        cardBtn->set_cursor("pointer");

        auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 16);
        row->set_valign(Gtk::Align::CENTER);

        auto* icon = Gtk::make_managed<Gtk::Label>(cfg.badge);
        icon->add_css_class("home-card-icon");
        icon->set_valign(Gtk::Align::CENTER);
        row->append(*icon);

        auto* textCol = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 5);
        textCol->set_hexpand(true);
        textCol->set_valign(Gtk::Align::CENTER);

        auto* cardTitle = Gtk::make_managed<Gtk::Label>(cfg.name);
        cardTitle->add_css_class("home-card-title");
        cardTitle->set_xalign(0.0f);
        textCol->append(*cardTitle);

        auto* cardDesc = Gtk::make_managed<Gtk::Label>(cfg.cardDescription);
        cardDesc->add_css_class("home-card-desc");
        cardDesc->set_wrap(true);
        cardDesc->set_xalign(0.0f);
        textCol->append(*cardDesc);
        row->append(*textCol);

        auto* action = Gtk::make_managed<Gtk::Label>("Abrir →");
        action->add_css_class("home-card-action");
        action->set_valign(Gtk::Align::CENTER);
        row->append(*action);

        cardBtn->set_child(*row);
        const std::string id = cfg.id;
        cardBtn->signal_clicked().connect([onOpen, id]() { onOpen(id); });

        grid->attach(*cardBtn, static_cast<int>(i % 2), static_cast<int>(i / 2), 1, 1);
    }
    outer->append(*grid);

    // Footer
    auto* footer = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);
    footer->add_css_class("footer-bar");
    footer->set_margin_top(24);

    auto* f1 = Gtk::make_managed<Gtk::Label>("Mais simuladores de loterias poderão ser adicionados aqui.");
    f1->add_css_class("footer-text");
    footer->append(*f1);

    auto* f2 = Gtk::make_managed<Gtk::Label>("Jogos de azar podem causar dependência. Jogue com responsabilidade.");
    f2->add_css_class("footer-text");
    footer->append(*f2);

    outer->append(*footer);
}

} // namespace loterias
