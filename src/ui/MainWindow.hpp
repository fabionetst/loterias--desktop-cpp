#pragma once

#include "ui/LotteryView.hpp"

#include <gtkmm/applicationwindow.h>
#include <gtkmm/stack.h>

#include <map>
#include <string>

namespace loterias {

class MainWindow : public Gtk::ApplicationWindow {
public:
    MainWindow();

private:
    void showHome();
    void showLottery(const std::string& id);

    Gtk::Stack stack_;
    std::map<std::string, LotteryView*> lotteryViews_;
};

} // namespace loterias
