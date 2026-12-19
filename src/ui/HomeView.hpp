#pragma once

#include "data/LotteryConfigs.hpp"

#include <gtkmm/box.h>

#include <functional>
#include <string>
#include <vector>

namespace loterias {

class HomeView : public Gtk::Box {
public:
    using OpenCallback = std::function<void(const std::string& id)>;

    HomeView(const std::vector<LotteryConfig>& configs, OpenCallback onOpen);
};

} // namespace loterias
