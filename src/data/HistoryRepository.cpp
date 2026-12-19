#include "data/HistoryRepository.hpp"

#include "data/AppPaths.hpp"

#include <curl/curl.h>

#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>

namespace loterias {

namespace {

constexpr const char* kHistoryApiBase = "https://loteriascaixa-api.herokuapp.com/api";

std::size_t writeToString(void* ptr, std::size_t size, std::size_t nmemb, void* userdata) {
    auto* out = static_cast<std::string*>(userdata);
    out->append(static_cast<const char*>(ptr), size * nmemb);
    return size * nmemb;
}

nlohmann::json readJsonFile(const std::filesystem::path& path, const std::string& label) {
    std::ifstream in(path);
    if (!in.is_open()) {
        throw std::runtime_error("Não foi possível abrir " + label + " (" + path.string() + ").");
    }
    nlohmann::json data;
    in >> data;
    return data;
}

} // namespace

HistoryRepository::HistoryRepository(LotteryConfig config)
    : config_(std::move(config)) {}

std::optional<int> HistoryRepository::findDrawnContest(const std::vector<int>& numbers) const {
    const auto it = drawnCombinations_.find(combinationKey(numbers));
    if (it == drawnCombinations_.end()) return std::nullopt;
    return it->second;
}

std::string HistoryRepository::describe() const {
    if (draws_.empty()) {
        return "Nenhum concurso foi carregado.";
    }
    const auto& latest = draws_.back();
    std::ostringstream out;
    out << draws_.size() << " concursos carregados; último: "
        << latest.concurso << " (" << latest.data << "); dezenas: ";
    for (std::size_t i = 0; i < latest.dezenas.size(); ++i) {
        if (i > 0) out << ", ";
        out << formatNumber(latest.dezenas[i]);
    }
    out << ".";
    return out.str();
}

std::string HistoryRepository::exportJson() const {
    nlohmann::json array = nlohmann::json::array();
    for (const auto& draw : draws_) {
        array.push_back({
            {"concurso", draw.concurso},
            {"data", draw.data},
            {"dezenas", draw.dezenas},
        });
    }
    return array.dump(2);
}

HistoryInitialization HistoryRepository::loadLocal() {
    std::vector<DrawRecord> seedRecords;
    std::string seedError;
    try {
        seedRecords = loadSeedHistory();
    } catch (const std::exception& e) {
        seedError = e.what();
    }

    std::vector<DrawRecord> cachedRecords;
    std::string cacheError;
    try {
        cachedRecords = loadCachedHistory();
    } catch (const std::exception& e) {
        cacheError = e.what();
    }

    replaceRecords(mergeRecords(seedRecords, cachedRecords));
    if (!isReady()) {
        std::string message = "Não foi possível carregar o histórico.";
        if (!seedError.empty()) message += " " + seedError;
        if (!cacheError.empty()) message += " " + cacheError;
        return {false, message};
    }

    const auto cacheWriteError = persistCache();
    std::ostringstream msg;
    msg << describe();
    if (!seedError.empty()) msg << " Arquivo local: " << seedError;
    if (!cacheError.empty()) msg << " Cache: " << cacheError;
    if (!cacheWriteError.empty()) {
        msg << " Não foi possível atualizar o cache local: " << cacheWriteError;
    }
    return {true, msg.str()};
}

HistoryInitialization HistoryRepository::synchronizeFromApi() {
    if (!isReady()) {
        auto local = loadLocal();
        if (!local.ready) return local;
    }

    std::string updateMessage;
    try {
        updateMessage = synchronize();
    } catch (const std::exception& e) {
        updateMessage = std::string("Não foi possível consultar a API pública (") +
                        e.what() + "); mantendo os resultados locais.";
    }

    const auto cacheWriteError = persistCache();
    std::ostringstream msg;
    msg << describe() << " " << updateMessage;
    if (!cacheWriteError.empty()) {
        msg << " Não foi possível atualizar o cache local: " << cacheWriteError;
    }
    return {isReady(), msg.str()};
}

std::vector<DrawRecord> HistoryRepository::loadSeedHistory() const {
    const auto path = resolveResourceFile(config_.dataPath);
    const auto json = readJsonFile(path, config_.dataPath);
    return parseHistory(json, "O arquivo de histórico", config_.drawSize, config_.maximumNumber, config_.minimumNumber);
}

std::vector<DrawRecord> HistoryRepository::loadCachedHistory() const {
    const auto path = userCacheFile(config_.historyStorageKey);
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) return {};
    const auto json = readJsonFile(path, "cache local");
    return parseHistory(json, "O cache local", config_.drawSize, config_.maximumNumber, config_.minimumNumber);
}

std::string HistoryRepository::persistCache() const {
    try {
        const auto path = userCacheFile(config_.historyStorageKey);
        std::ofstream out(path, std::ios::trunc);
        if (!out.is_open()) {
            return "falha ao abrir " + path.string();
        }
        out << exportJson();
        if (!out.good()) {
            return "falha ao gravar " + path.string();
        }
        return {};
    } catch (const std::exception& e) {
        return e.what();
    }
}

std::string HistoryRepository::synchronize() {
    const std::string historyApiUrl = std::string(kHistoryApiBase) + "/" + config_.apiSlug;
    const auto latestJson = fetchJson(historyApiUrl + "/latest");
    const auto latest = normalizeDraw(latestJson, config_.drawSize, config_.maximumNumber, config_.minimumNumber);
    if (!latest) {
        throw std::runtime_error("A API retornou um resultado mais recente inválido.");
    }

    if (draws_.empty()) {
        throw std::runtime_error("Não há resultados locais para comparar.");
    }
    const auto& currentLatest = draws_.back();
    if (latest->concurso < currentLatest.concurso) {
        return "A API está no concurso " + std::to_string(latest->concurso) +
               "; mantido o histórico local mais recente (" + std::to_string(currentLatest.concurso) + ").";
    }

    std::vector<DrawRecord> incoming;
    for (int contest = currentLatest.concurso + 1; contest < latest->concurso; ++contest) {
        const auto drawJson = fetchJson(historyApiUrl + "/" + std::to_string(contest));
        const auto draw = normalizeDraw(drawJson, config_.drawSize, config_.maximumNumber, config_.minimumNumber);
        if (!draw || draw->concurso != contest) {
            throw std::runtime_error(
                "A API não retornou corretamente o concurso " + std::to_string(contest) + ".");
        }
        incoming.push_back(*draw);
    }
    incoming.push_back(*latest);

    const bool updated = latest->concurso > currentLatest.concurso;
    replaceRecords(mergeRecords(draws_, incoming));

    return (updated ? "Histórico atualizado até o concurso " : "Histórico conferido até o concurso ") +
           std::to_string(latest->concurso) + " (" + latest->data + ").";
}

std::vector<DrawRecord> HistoryRepository::mergeRecords(
    const std::vector<DrawRecord>& current,
    const std::vector<DrawRecord>& incoming) {
    std::map<int, DrawRecord> byContest;
    for (const auto& draw : current) byContest[draw.concurso] = draw;
    for (const auto& draw : incoming) byContest[draw.concurso] = draw;

    std::vector<DrawRecord> merged;
    merged.reserve(byContest.size());
    for (auto& [_, draw] : byContest) {
        merged.push_back(std::move(draw));
    }
    return merged;
}

void HistoryRepository::replaceRecords(std::vector<DrawRecord> records) {
    draws_ = std::move(records);
    drawnCombinations_.clear();
    drawnCombinations_.reserve(draws_.size());
    for (const auto& draw : draws_) {
        const auto key = combinationKey(draw.dezenas);
        drawnCombinations_.emplace(key, draw.concurso);
    }
}

nlohmann::json HistoryRepository::fetchJson(const std::string& url) {
    CURL* curl = curl_easy_init();
    if (!curl) {
        throw std::runtime_error("Não foi possível inicializar o cliente HTTP.");
    }

    std::string response;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeToString);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "loterias-desktop-cpp/1.0");

    const CURLcode res = curl_easy_perform(curl);
    long httpCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        throw std::runtime_error(curl_easy_strerror(res));
    }
    if (httpCode < 200 || httpCode >= 300) {
        throw std::runtime_error("A API respondeu com HTTP " + std::to_string(httpCode) + ".");
    }

    return nlohmann::json::parse(response);
}

} // namespace loterias
