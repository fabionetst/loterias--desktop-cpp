#include "data/AppPaths.hpp"
#include "ui/MainWindow.hpp"

#include <curl/curl.h>
#include <gdkmm/display.h>
#include <gtkmm/application.h>
#include <gtkmm/cssprovider.h>

#include <cstring>
#include <filesystem>
#include <vector>

#if defined(__unix__)
#include <fcntl.h>
#include <unistd.h>
#endif

namespace {

#if defined(__unix__)
void detachFromTerminalIfNeeded() {
    if (!isatty(STDIN_FILENO) && !isatty(STDOUT_FILENO) && !isatty(STDERR_FILENO)) {
        return;
    }

    const pid_t pid = fork();
    if (pid < 0) {
        return;
    }
    if (pid > 0) {
        _exit(0);
    }

    setsid();

    const int devNull = open("/dev/null", O_RDWR);
    if (devNull >= 0) {
        dup2(devNull, STDIN_FILENO);
        dup2(devNull, STDOUT_FILENO);
        dup2(devNull, STDERR_FILENO);
        if (devNull > STDERR_FILENO) {
            close(devNull);
        }
    }
}
#endif

} // namespace

int main(int argc, char* argv[]) {
    bool foreground = false;
    std::vector<char*> gtkArgv;
    gtkArgv.reserve(static_cast<std::size_t>(argc) + 1);
    gtkArgv.push_back(argv[0]);
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--foreground") == 0 || std::strcmp(argv[i], "-f") == 0) {
            foreground = true;
            continue;
        }
        gtkArgv.push_back(argv[i]);
    }
    gtkArgv.push_back(nullptr);
    int gtkArgc = static_cast<int>(gtkArgv.size()) - 1;

#if defined(__unix__)
    if (!foreground) {
        detachFromTerminalIfNeeded();
    }
#endif

    curl_global_init(CURL_GLOBAL_DEFAULT);

    auto app = Gtk::Application::create("br.com.loterias.desktop");

    app->signal_startup().connect([&]() {
        const auto cssPath = loterias::resolveResourceFile("resources/style.css");
        std::error_code ec;
        if (std::filesystem::exists(cssPath, ec)) {
            auto provider = Gtk::CssProvider::create();
            provider->load_from_path(cssPath.string());
            if (auto display = Gdk::Display::get_default()) {
                Gtk::StyleContext::add_provider_for_display(
                    display, provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
            }
        }
    });

    const int status = app->make_window_and_run<loterias::MainWindow>(gtkArgc, gtkArgv.data());

    curl_global_cleanup();
    return status;
}
