#include <switch.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <curl/curl.h>

#include <arpa/inet.h>
#include <dirent.h>
#include <sys/stat.h>

#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#include "mongoose.h"
extern "C" {
#include "qrcodegen.h"
}
#include "web_ui.h"

// ============================================================================
// Constantes e Estruturas de Dados
// ============================================================================
static constexpr int SCREEN_W               = 1280;
static constexpr int SCREEN_H               = 720;
static constexpr int SERVER_PORT            = 8080;
static constexpr const char *APP_VERSION    = "1.0.0";
static constexpr const char *APP_AUTHOR     = "feliphexp (FNS)";
static constexpr const char *GH_LATEST_API  = "https://api.github.com/repos/feliphexp/FNS-Album/releases/latest";
static constexpr const char *DEFAULT_NRO    = "sdmc:/switch/FNSAlbum/FNSAlbum.nro";

enum class UpdateState : int {
    Idle = 0,
    Checking,
    UpToDate,
    Available,
    Downloading,
    Updated,
    Error
};

struct MediaItem {
    char     rel_path[128];
    char     filename[80];
    char     date_str[24];
    uint64_t sort_key;
    uint64_t file_size;
    uint8_t  root_idx;
    bool     is_video;
};

struct AppState {
    std::string              self_nro_path = DEFAULT_NRO;
    std::vector<std::string> album_roots;
    std::vector<MediaItem>   media;
    size_t                   total_photos = 0;
    size_t                   total_videos = 0;
    Mutex                    media_mutex;

    // Estado do Auto-Updater GitHub
    Mutex                    update_mutex;
    std::atomic<int>         update_state{(int) UpdateState::Idle};
    std::string              update_version;
    std::string              update_url;
    std::string              update_message = "Verificando atualizações...";
    std::atomic<bool>        update_busy{false};

    std::atomic<bool>        running{true};
    std::atomic<bool>        server_ready{false};
    std::atomic<uint64_t>    requests_served{0};
};

// ============================================================================
// Utilitarios
// ============================================================================
static bool ends_with_ci(const char *str, const char *suffix) {
    size_t slen = std::strlen(str);
    size_t flen = std::strlen(suffix);
    if (slen < flen) return false;
    const char *p = str + (slen - flen);
    for (size_t i = 0; i < flen; i++) {
        if (std::tolower((unsigned char) p[i]) != std::tolower((unsigned char) suffix[i])) {
            return false;
        }
    }
    return true;
}

static bool parse_switch_timestamp(const char *filename, time_t mtime_fallback,
                                   char date_out[24], uint64_t *sort_key_out) {
    bool valid_digits = true;
    for (int i = 0; i < 16; i++) {
        if (!std::isdigit((unsigned char) filename[i])) {
            valid_digits = false;
            break;
        }
    }

    if (valid_digits) {
        std::snprintf(date_out, 24, "%.4s-%.2s-%.2s %.2s:%.2s:%.2s",
                      filename, filename + 4, filename + 6,
                      filename + 8, filename + 10, filename + 12);
        uint64_t key = 0;
        for (int i = 0; i < 16; i++) {
            key = key * 10ULL + (uint64_t) (filename[i] - '0');
        }
        *sort_key_out = key;
        return true;
    }

    struct tm tm_buf{};
    localtime_r(&mtime_fallback, &tm_buf);
    int yr = tm_buf.tm_year + 1900;
    int mo = tm_buf.tm_mon + 1;
    if (yr < 1970 || yr > 9999) yr = 2000;
    if (mo < 1 || mo > 12) mo = 1;
    int dy = (tm_buf.tm_mday >= 1 && tm_buf.tm_mday <= 31) ? tm_buf.tm_mday : 1;
    int hr = (tm_buf.tm_hour >= 0 && tm_buf.tm_hour <= 23) ? tm_buf.tm_hour : 0;
    int mi = (tm_buf.tm_min  >= 0 && tm_buf.tm_min  <= 59) ? tm_buf.tm_min  : 0;
    int sc = (tm_buf.tm_sec  >= 0 && tm_buf.tm_sec  <= 59) ? tm_buf.tm_sec  : 0;

    std::snprintf(date_out, 24, "%04d-%02d-%02d %02d:%02d:%02d", yr, mo, dy, hr, mi, sc);
    *sort_key_out = (uint64_t) yr * 1000000000000ULL +
                    (uint64_t) mo * 10000000000ULL +
                    (uint64_t) dy * 100000000ULL +
                    (uint64_t) hr * 1000000ULL +
                    (uint64_t) mi * 10000ULL +
                    (uint64_t) sc * 100ULL;
    return false;
}

static void json_append_escaped(std::string &out, const char *s) {
    out.push_back('"');
    for (; *s; ++s) {
        unsigned char c = (unsigned char) *s;
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b";  break;
            case '\f': out += "\\f";  break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back((char) c);
                }
        }
    }
    out.push_back('"');
}

static bool has_path_traversal(const char *path) {
    if (!path || path[0] == '\0' || path[0] == '/' || path[0] == '\\') return true;
    if (std::strstr(path, "..") != nullptr) return true;
    if (std::strchr(path, '\\') != nullptr) return true;
    return false;
}

static int compare_media_desc(const void *a, const void *b) {
    const MediaItem *ma = static_cast<const MediaItem *>(a);
    const MediaItem *mb = static_cast<const MediaItem *>(b);
    if (ma->sort_key < mb->sort_key) return 1;
    if (ma->sort_key > mb->sort_key) return -1;
    return std::strcmp(mb->filename, ma->filename);
}

// ============================================================================
// Auto-Updater via GitHub Releases (libcurl)
// ============================================================================
static size_t curl_write_string(void *contents, size_t size, size_t nmemb, void *userp) {
    size_t total = size * nmemb;
    auto *str = static_cast<std::string *>(userp);
    if (str->size() + total < 512 * 1024) {
        str->append(static_cast<const char *>(contents), total);
    }
    return total;
}

static size_t curl_write_file(void *contents, size_t size, size_t nmemb, void *userp) {
    FILE *fp = static_cast<FILE *>(userp);
    return std::fwrite(contents, size, nmemb, fp);
}

static bool extract_json_string(const std::string &json, const char *key,
                                size_t search_from, std::string &out,
                                size_t *next_pos = nullptr) {
    std::string pattern = std::string("\"") + key + "\"";
    size_t pos = json.find(pattern, search_from);
    if (pos == std::string::npos) return false;
    pos = json.find(':', pos + pattern.size());
    if (pos == std::string::npos) return false;
    pos = json.find('"', pos + 1);
    if (pos == std::string::npos) return false;
    size_t end = json.find('"', pos + 1);
    if (end == std::string::npos) return false;
    out = json.substr(pos + 1, end - pos - 1);
    if (next_pos) *next_pos = end + 1;
    return true;
}

static void parse_semver(const std::string &ver, int out[3]) {
    out[0] = out[1] = out[2] = 0;
    const char *p = ver.c_str();
    if (*p == 'v' || *p == 'V') p++;
    std::sscanf(p, "%d.%d.%d", &out[0], &out[1], &out[2]);
}

static bool is_newer_version(const std::string &remote, const std::string &local) {
    int r[3], l[3];
    parse_semver(remote, r);
    parse_semver(local, l);
    for (int i = 0; i < 3; i++) {
        if (r[i] != l[i]) return r[i] > l[i];
    }
    return false;
}

static void set_update_ui(AppState *app, UpdateState st, const std::string &msg) {
    mutexLock(&app->update_mutex);
    app->update_message = msg;
    mutexUnlock(&app->update_mutex);
    app->update_state.store((int) st, std::memory_order_relaxed);
}

static void update_check_thread(void *arg) {
    AppState *app = static_cast<AppState *>(arg);
    set_update_ui(app, UpdateState::Checking, "Verificando GitHub Releases...");

    std::string body;
    CURL *curl = curl_easy_init();
    long http_code = 0;
    CURLcode res = CURLE_FAILED_INIT;

    if (curl) {
        curl_easy_setopt(curl, CURLOPT_URL, GH_LATEST_API);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "FNS-Album/1.0.0");
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 12L);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_write_string);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
        res = curl_easy_perform(curl);
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
        curl_easy_cleanup(curl);
    }

    if (res != CURLE_OK || http_code != 200 || body.empty()) {
        set_update_ui(app, UpdateState::Error, "GitHub indisponível (v" + std::string(APP_VERSION) + ")");
        app->update_busy.store(false);
        return;
    }

    std::string tag;
    if (!extract_json_string(body, "tag_name", 0, tag)) {
        set_update_ui(app, UpdateState::Error, "Release inválida no GitHub");
        app->update_busy.store(false);
        return;
    }

    std::string dl_url;
    size_t cursor = 0;
    while (extract_json_string(body, "browser_download_url", cursor, dl_url, &cursor)) {
        if (ends_with_ci(dl_url.c_str(), ".nro")) break;
        dl_url.clear();
    }

    if (is_newer_version(tag, APP_VERSION) && !dl_url.empty()) {
        mutexLock(&app->update_mutex);
        app->update_version = tag;
        app->update_url     = dl_url;
        app->update_message = "Nova versão " + tag + " disponível! Aperte [Y] para atualizar";
        mutexUnlock(&app->update_mutex);
        app->update_state.store((int) UpdateState::Available, std::memory_order_relaxed);
    } else {
        set_update_ui(app, UpdateState::UpToDate,
                      "Atualizado (v" + std::string(APP_VERSION) + " - GitHub OK)");
    }

    app->update_busy.store(false);
}

static void update_download_thread(void *arg) {
    AppState *app = static_cast<AppState *>(arg);

    mutexLock(&app->update_mutex);
    std::string url = app->update_url;
    std::string ver = app->update_version;
    mutexUnlock(&app->update_mutex);

    set_update_ui(app, UpdateState::Downloading, "Baixando atualização " + ver + "...");

    std::string tmp_path = app->self_nro_path + ".tmp";
    FILE *fp = std::fopen(tmp_path.c_str(), "wb");
    if (!fp) {
        set_update_ui(app, UpdateState::Error, "Erro ao criar arquivo temporário no SD");
        app->update_busy.store(false);
        return;
    }

    CURL *curl = curl_easy_init();
    long http_code = 0;
    CURLcode res = CURLE_FAILED_INIT;
    if (curl) {
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "FNS-Album/1.0.0");
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 60L);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_write_file);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, fp);
        res = curl_easy_perform(curl);
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
        curl_easy_cleanup(curl);
    }
    std::fclose(fp);

    // Valida cabeçalho NRO0 no offset 0x10 antes de substituir o binário atual
    bool valid_nro = false;
    if (res == CURLE_OK && http_code == 200) {
        struct stat st{};
        if (stat(tmp_path.c_str(), &st) == 0 && st.st_size > 100 * 1024) {
            FILE *chk = std::fopen(tmp_path.c_str(), "rb");
            if (chk) {
                char hdr[20] = {};
                if (std::fread(hdr, 1, 20, chk) == 20 &&
                    std::memcmp(hdr + 16, "NRO0", 4) == 0) {
                    valid_nro = true;
                }
                std::fclose(chk);
            }
        }
    }

    if (!valid_nro) {
        std::remove(tmp_path.c_str());
        set_update_ui(app, UpdateState::Error, "Falha no download da atualização");
        app->update_busy.store(false);
        return;
    }

    std::remove(app->self_nro_path.c_str());
    if (std::rename(tmp_path.c_str(), app->self_nro_path.c_str()) == 0) {
        set_update_ui(app, UpdateState::Updated,
                      "Atualizado para " + ver + "! Aperte [+] e reabra o app.");
    } else {
        set_update_ui(app, UpdateState::Error, "Erro ao substituir .nro no cartão SD");
    }

    app->update_busy.store(false);
}

// ============================================================================
// Descoberta e Indexacao de TODOS os Albuns (emuMMC + sysNAND)
// ============================================================================
static bool dir_exists(const char *path) {
    struct stat st{};
    return (stat(path, &st) == 0 && S_ISDIR(st.st_mode));
}

static void add_unique_root(std::vector<std::string> &roots, std::string path) {
    while (!path.empty() && path.back() == '/') path.pop_back();
    if (path.empty() || !dir_exists(path.c_str())) return;
    for (const auto &existing : roots) {
        if (existing == path) return;
    }
    roots.push_back(std::move(path));
}

static std::vector<std::string> discover_all_album_roots() {
    std::vector<std::string> roots;

    FILE *fp = std::fopen("sdmc:/emuMMC/emummc.ini", "r");
    if (fp) {
        char line[256];
        while (std::fgets(line, sizeof(line), fp)) {
            char *p = line;
            while (*p == ' ' || *p == '\t') p++;
            if (std::strncmp(p, "nintendo_path", 13) == 0) {
                char *eq = std::strchr(p, '=');
                if (eq) {
                    char *val = eq + 1;
                    while (*val == ' ' || *val == '\t' || *val == '/') val++;
                    size_t len = std::strlen(val);
                    while (len > 0 && (val[len - 1] == '\r' || val[len - 1] == '\n' ||
                                       val[len - 1] == ' '  || val[len - 1] == '\t' ||
                                       val[len - 1] == '/')) {
                        val[--len] = '\0';
                    }
                    if (len > 0) {
                        add_unique_root(roots, std::string("sdmc:/") + val + "/Album");
                    }
                }
            }
        }
        std::fclose(fp);
    }

    DIR *emu_dir = opendir("sdmc:/emuMMC");
    if (emu_dir) {
        struct dirent *ent = nullptr;
        while ((ent = readdir(emu_dir)) != nullptr) {
            if (ent->d_name[0] == '.') continue;
            std::string cand = std::string("sdmc:/emuMMC/") + ent->d_name + "/Nintendo/Album";
            add_unique_root(roots, cand);
        }
        closedir(emu_dir);
    }

    add_unique_root(roots, "sdmc:/Nintendo/Album");
    return roots;
}

static void scan_dir_recursive(const std::string &root,
                               uint8_t root_idx,
                               const std::string &rel_prefix,
                               std::vector<MediaItem> &out_list,
                               size_t &photos,
                               size_t &videos) {
    std::string full_dir = rel_prefix.empty() ? root : (root + "/" + rel_prefix);
    DIR *dir = opendir(full_dir.c_str());
    if (!dir) return;

    struct dirent *ent = nullptr;
    while ((ent = readdir(dir)) != nullptr) {
        const char *name = ent->d_name;
        if (name[0] == '.') continue;

        std::string rel  = rel_prefix.empty() ? std::string(name) : (rel_prefix + "/" + name);
        std::string full = root + "/" + rel;

        struct stat st{};
        if (stat(full.c_str(), &st) != 0) continue;

        if (S_ISDIR(st.st_mode)) {
            scan_dir_recursive(root, root_idx, rel, out_list, photos, videos);
        } else if (S_ISREG(st.st_mode)) {
            bool is_jpg = ends_with_ci(name, ".jpg") || ends_with_ci(name, ".jpeg");
            bool is_mp4 = ends_with_ci(name, ".mp4");
            if (!is_jpg && !is_mp4) continue;
            if (rel.size() >= sizeof(MediaItem::rel_path) ||
                std::strlen(name) >= sizeof(MediaItem::filename)) {
                continue;
            }

            MediaItem item{};
            std::snprintf(item.rel_path, sizeof(item.rel_path), "%s", rel.c_str());
            std::snprintf(item.filename, sizeof(item.filename), "%s", name);
            parse_switch_timestamp(name, st.st_mtime, item.date_str, &item.sort_key);
            item.file_size = (uint64_t) st.st_size;
            item.root_idx  = root_idx;
            item.is_video  = is_mp4;

            out_list.push_back(item);
            if (is_mp4) videos++;
            else photos++;
        }
    }
    closedir(dir);
}

static void index_album(AppState &app) {
    std::vector<std::string> roots = discover_all_album_roots();
    std::vector<MediaItem> scanned;
    scanned.reserve(2048);
    size_t photos = 0;
    size_t videos = 0;

    for (size_t i = 0; i < roots.size() && i < 255; i++) {
        scan_dir_recursive(roots[i], (uint8_t) i, "", scanned, photos, videos);
    }

    if (!scanned.empty()) {
        std::qsort(scanned.data(), scanned.size(), sizeof(MediaItem), compare_media_desc);
    }

    mutexLock(&app.media_mutex);
    app.album_roots  = std::move(roots);
    app.media        = std::move(scanned);
    app.total_photos = photos;
    app.total_videos = videos;
    mutexUnlock(&app.media_mutex);
}

// ============================================================================
// Backend HTTP (Mongoose)
// ============================================================================
static bool resolve_media_uri(struct mg_http_message *hm, size_t prefix_len,
                              AppState *app, std::string &full_path_out,
                              std::string &basename_out) {
    if (hm->uri.len <= prefix_len) return false;

    char decoded[256] = {};
    int dec_len = mg_url_decode(hm->uri.buf + prefix_len, hm->uri.len - prefix_len,
                                decoded, sizeof(decoded) - 1, 0);
    if (dec_len <= 0 || has_path_traversal(decoded)) return false;

    char *slash = std::strchr(decoded, '/');
    if (!slash || slash == decoded || slash[1] == '\0') return false;

    *slash = '\0';
    for (char *p = decoded; *p; p++) {
        if (!std::isdigit((unsigned char) *p)) return false;
    }
    size_t root_idx = (size_t) std::strtoul(decoded, nullptr, 10);
    const char *rel = slash + 1;
    if (has_path_traversal(rel)) return false;

    std::string root;
    mutexLock(&app->media_mutex);
    if (root_idx < app->album_roots.size()) {
        root = app->album_roots[root_idx];
    }
    mutexUnlock(&app->media_mutex);

    if (root.empty()) return false;

    full_path_out = root + "/" + rel;
    const char *base = std::strrchr(rel, '/');
    basename_out = base ? (base + 1) : rel;
    return true;
}

static void handle_api_media(struct mg_connection *c, struct mg_http_message *hm, AppState *app) {
    char page_buf[16]   = "1";
    char limit_buf[16]  = "50";
    char filter_buf[16] = "all";

    mg_http_get_var(&hm->query, "page",   page_buf,   sizeof(page_buf));
    mg_http_get_var(&hm->query, "limit",  limit_buf,  sizeof(limit_buf));
    mg_http_get_var(&hm->query, "filter", filter_buf, sizeof(filter_buf));

    int page  = std::atoi(page_buf);
    int limit = std::atoi(limit_buf);
    if (page < 1) page = 1;
    if (limit < 1) limit = 50;
    if (limit > 200) limit = 200;

    int filter_mode = 0;
    if (std::strcmp(filter_buf, "photos") == 0) filter_mode = 1;
    else if (std::strcmp(filter_buf, "videos") == 0) filter_mode = 2;

    size_t start_idx = (size_t) (page - 1) * (size_t) limit;
    std::vector<MediaItem> slice;
    slice.reserve((size_t) limit);

    size_t total_filtered = 0;
    size_t total_all      = 0;
    size_t total_photos   = 0;
    size_t total_videos   = 0;

    mutexLock(&app->media_mutex);
    total_all    = app->media.size();
    total_photos = app->total_photos;
    total_videos = app->total_videos;

    for (const auto &it : app->media) {
        if (filter_mode == 1 && it.is_video)  continue;
        if (filter_mode == 2 && !it.is_video) continue;

        if (total_filtered >= start_idx && slice.size() < (size_t) limit) {
            slice.push_back(it);
        }
        total_filtered++;
    }
    mutexUnlock(&app->media_mutex);

    bool has_more = (start_idx + slice.size()) < total_filtered;

    std::string json;
    json.reserve(slice.size() * 210 + 160);
    char header_buf[256];
    std::snprintf(header_buf, sizeof(header_buf),
                  "{\"total\":%zu,\"total_all\":%zu,\"total_photos\":%zu,"
                  "\"total_videos\":%zu,\"page\":%d,\"limit\":%d,\"has_more\":%s,\"items\":[",
                  total_filtered, total_all, total_photos, total_videos,
                  page, limit, has_more ? "true" : "false");
    json += header_buf;

    for (size_t i = 0; i < slice.size(); i++) {
        if (i > 0) json.push_back(',');
        const auto &it = slice[i];
        char prefixed_path[144];
        std::snprintf(prefixed_path, sizeof(prefixed_path), "%u/%s",
                      (unsigned) it.root_idx, it.rel_path);

        json += "{\"path\":";
        json_append_escaped(json, prefixed_path);
        json += ",\"name\":";
        json_append_escaped(json, it.filename);
        json += ",\"date\":";
        json_append_escaped(json, it.date_str);
        char tail_buf[96];
        std::snprintf(tail_buf, sizeof(tail_buf),
                      ",\"size\":%llu,\"is_video\":%s}",
                      (unsigned long long) it.file_size,
                      it.is_video ? "true" : "false");
        json += tail_buf;
    }
    json += "]}";

    mg_http_reply(c, 200,
                  "Content-Type: application/json; charset=utf-8\r\n"
                  "Cache-Control: no-cache\r\n",
                  "%.*s", (int) json.size(), json.data());
}

static void handle_media_serve(struct mg_connection *c, struct mg_http_message *hm,
                               AppState *app, bool as_download) {
    size_t prefix_len = as_download ? 10 : 7;
    std::string full_path;
    std::string basename;
    if (!resolve_media_uri(hm, prefix_len, app, full_path, basename)) {
        mg_http_reply(c, 403, "", "Forbidden\n");
        return;
    }

    struct stat st{};
    if (stat(full_path.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) {
        mg_http_reply(c, 404, "", "Not Found\n");
        return;
    }

    char extra_headers[320];
    if (as_download) {
        std::snprintf(extra_headers, sizeof(extra_headers),
                      "Content-Disposition: attachment; filename=\"%s\"\r\n"
                      "Cache-Control: no-cache\r\n"
                      "Accept-Ranges: bytes\r\n",
                      basename.c_str());
    } else {
        std::snprintf(extra_headers, sizeof(extra_headers),
                      "Cache-Control: public, max-age=86400\r\n"
                      "Accept-Ranges: bytes\r\n");
    }

    struct mg_http_serve_opts opts{};
    opts.extra_headers = extra_headers;
    mg_http_serve_file(c, hm, full_path.c_str(), &opts);
}

static void http_event_handler(struct mg_connection *c, int ev, void *ev_data) {
    if (ev != MG_EV_HTTP_MSG) return;

    AppState *app = static_cast<AppState *>(c->fn_data);
    struct mg_http_message *hm = static_cast<struct mg_http_message *>(ev_data);
    app->requests_served.fetch_add(1, std::memory_order_relaxed);

    if (mg_match(hm->uri, mg_str("/"), nullptr)) {
        size_t len = std::strlen(WEB_UI_HTML);
        mg_http_reply(c, 200,
                      "Content-Type: text/html; charset=utf-8\r\n"
                      "Cache-Control: no-cache\r\n",
                      "%.*s", (int) len, WEB_UI_HTML);
        return;
    }

    if (mg_match(hm->uri, mg_str("/api/media"), nullptr)) {
        handle_api_media(c, hm, app);
        return;
    }

    if (mg_match(hm->uri, mg_str("/media/#"), nullptr)) {
        handle_media_serve(c, hm, app, false);
        return;
    }

    if (mg_match(hm->uri, mg_str("/download/#"), nullptr)) {
        handle_media_serve(c, hm, app, true);
        return;
    }

    mg_http_reply(c, 404, "Content-Type: text/plain\r\n", "404 Not Found\n");
}

static void http_server_thread(void *arg) {
    AppState *app = static_cast<AppState *>(arg);

    struct mg_mgr mgr;
    mg_mgr_init(&mgr);

    char listen_addr[64];
    std::snprintf(listen_addr, sizeof(listen_addr), "http://0.0.0.0:%d", SERVER_PORT);

    struct mg_connection *lc = mg_http_listen(&mgr, listen_addr, http_event_handler, app);
    if (lc != nullptr) {
        app->server_ready.store(true);
        while (app->running.load(std::memory_order_relaxed)) {
            mg_mgr_poll(&mgr, 50);
        }
    }

    mg_mgr_free(&mgr);
}

// ============================================================================
// Rede, QR Code e Renderizacao SDL2
// ============================================================================
static bool get_local_ip(std::string &ip_out) {
    u32 ip_addr = 0;
    if (R_FAILED(nifmGetCurrentIpAddress(&ip_addr)) || ip_addr == 0) {
        return false;
    }
    struct in_addr in{};
    in.s_addr = ip_addr;
    char buf[INET_ADDRSTRLEN] = {};
    if (inet_ntop(AF_INET, &in, buf, sizeof(buf)) == nullptr) {
        return false;
    }
    ip_out = buf;
    return true;
}

static void draw_text(SDL_Renderer *ren, TTF_Font *font, const char *text,
                      int x, int y, SDL_Color color) {
    if (!font || !text || !text[0]) return;
    SDL_Surface *surf = TTF_RenderUTF8_Blended(font, text, color);
    if (!surf) return;
    SDL_Texture *tex = SDL_CreateTextureFromSurface(ren, surf);
    if (tex) {
        SDL_Rect dst{x, y, surf->w, surf->h};
        SDL_RenderCopy(ren, tex, nullptr, &dst);
        SDL_DestroyTexture(tex);
    }
    SDL_FreeSurface(surf);
}

static void draw_qr_code(SDL_Renderer *ren, const uint8_t *qrcode,
                         int center_x, int center_y, int box_size) {
    int qr_size = qrcodegen_getSize(qrcode);
    int border  = 4;
    int total   = qr_size + border * 2;
    int scale   = box_size / total;
    if (scale < 1) scale = 1;

    int actual_size = total * scale;
    int start_x = center_x - actual_size / 2;
    int start_y = center_y - actual_size / 2;

    SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
    SDL_Rect bg{start_x, start_y, actual_size, actual_size};
    SDL_RenderFillRect(ren, &bg);

    SDL_SetRenderDrawColor(ren, 12, 14, 18, 255);
    for (int y = 0; y < qr_size; y++) {
        for (int x = 0; x < qr_size; x++) {
            if (qrcodegen_getModule(qrcode, x, y)) {
                SDL_Rect mod{
                    start_x + (x + border) * scale,
                    start_y + (y + border) * scale,
                    scale, scale
                };
                SDL_RenderFillRect(ren, &mod);
            }
        }
    }
}

// ============================================================================
// Ponto de Entrada
// ============================================================================
int main(int argc, char *argv[]) {
    SocketInitConfig sock_cfg = *socketGetDefaultInitConfig();
    sock_cfg.tcp_tx_buf_size     = 512 * 1024;
    sock_cfg.tcp_rx_buf_size     = 256 * 1024;
    sock_cfg.tcp_tx_buf_max_size = 2 * 1024 * 1024;
    sock_cfg.tcp_rx_buf_max_size = 1 * 1024 * 1024;
    sock_cfg.sb_efficiency       = 8;

    socketInitialize(&sock_cfg);
    nifmInitialize(NifmServiceType_User);
    plInitialize(PlServiceType_User);
    curl_global_init(CURL_GLOBAL_DEFAULT);
    appletSetAutoSleepDisabled(true);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    SDL_Init(SDL_INIT_VIDEO);
    TTF_Init();

    SDL_Window *win = SDL_CreateWindow(
        "FNS Album",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        SCREEN_W, SCREEN_H, SDL_WINDOW_FULLSCREEN
    );
    SDL_Renderer *ren = SDL_CreateRenderer(
        win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC
    );

    PlFontData sys_font{};
    TTF_Font *font_title = nullptr;
    TTF_Font *font_large = nullptr;
    TTF_Font *font_body  = nullptr;
    TTF_Font *font_small = nullptr;

    if (R_SUCCEEDED(plGetSharedFontByType(&sys_font, PlSharedFontType_Standard))) {
        font_title = TTF_OpenFontRW(SDL_RWFromConstMem(sys_font.address, sys_font.size), 1, 40);
        font_large = TTF_OpenFontRW(SDL_RWFromConstMem(sys_font.address, sys_font.size), 1, 30);
        font_body  = TTF_OpenFontRW(SDL_RWFromConstMem(sys_font.address, sys_font.size), 1, 24);
        font_small = TTF_OpenFontRW(SDL_RWFromConstMem(sys_font.address, sys_font.size), 1, 18);
    }

    AppState app;
    if (argc > 0 && argv[0] && std::strstr(argv[0], ".nro") != nullptr) {
        app.self_nro_path = argv[0];
    }
    mutexInit(&app.media_mutex);
    mutexInit(&app.update_mutex);
    index_album(app);

    std::string ip_str;
    bool has_wifi = get_local_ip(ip_str);
    std::string url_str = has_wifi
        ? ("http://" + ip_str + ":" + std::to_string(SERVER_PORT))
        : "Sem conexão Wi-Fi";

    uint8_t qr_temp[qrcodegen_BUFFER_LEN_MAX];
    uint8_t qr_data[qrcodegen_BUFFER_LEN_MAX];
    bool qr_ok = false;
    if (has_wifi) {
        qr_ok = qrcodegen_encodeText(
            url_str.c_str(), qr_temp, qr_data,
            qrcodegen_Ecc_MEDIUM, qrcodegen_VERSION_MIN, qrcodegen_VERSION_MAX,
            qrcodegen_Mask_AUTO, true
        );
    }

    Thread http_thread{};
    bool http_started = false;
    if (has_wifi) {
        Result trc = threadCreate(&http_thread, http_server_thread, &app,
                                  nullptr, 0x20000, 0x2C, 1);
        if (R_SUCCEEDED(trc)) {
            threadStart(&http_thread);
            http_started = true;
        }
    }

    // Dispara checagem automática de atualização no GitHub em segundo plano
    Thread upd_thread{};
    bool upd_thread_active = false;
    auto start_update_thread = [&](ThreadFunc fn) {
        if (app.update_busy.load()) return;
        if (upd_thread_active) {
            threadWaitForExit(&upd_thread);
            threadClose(&upd_thread);
            upd_thread_active = false;
        }
        app.update_busy.store(true);
        if (R_SUCCEEDED(threadCreate(&upd_thread, fn, &app, nullptr, 0x20000, 0x2D, 2))) {
            threadStart(&upd_thread);
            upd_thread_active = true;
        } else {
            app.update_busy.store(false);
        }
    };

    if (has_wifi) {
        start_update_thread(update_check_thread);
    } else {
        set_update_ui(&app, UpdateState::Idle, "Conecte ao Wi-Fi para checar atualizações");
    }

    const SDL_Color col_white  {243, 245, 248, 255};
    const SDL_Color col_muted  {140, 152, 172, 255};
    const SDL_Color col_cyan   {10,  185, 230, 255};
    const SDL_Color col_green  {34,  197, 94,  255};
    const SDL_Color col_yellow {250, 204, 21,  255};
    const SDL_Color col_red    {230, 0,   18,  255};

    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 kDown = padGetButtonsDown(&pad);

        if (kDown & HidNpadButton_Plus) {
            break;
        }
        if (kDown & HidNpadButton_X) {
            index_album(app);
        }
        if ((kDown & HidNpadButton_Y) && has_wifi && !app.update_busy.load()) {
            UpdateState ust = (UpdateState) app.update_state.load(std::memory_order_relaxed);
            if (ust == UpdateState::Available) {
                start_update_thread(update_download_thread);
            } else if (ust != UpdateState::Updated) {
                start_update_thread(update_check_thread);
            }
        }

        SDL_SetRenderDrawColor(ren, 11, 13, 18, 255);
        SDL_RenderClear(ren);

        // Barra superior
        SDL_SetRenderDrawColor(ren, 21, 25, 34, 255);
        SDL_Rect top_bar{0, 0, SCREEN_W, 88};
        SDL_RenderFillRect(ren, &top_bar);

        SDL_SetRenderDrawColor(ren, 230, 0, 18, 255);
        SDL_Rect accent_strip{0, 88, SCREEN_W, 3};
        SDL_RenderFillRect(ren, &accent_strip);

        draw_text(ren, font_title, "FNS Album", 48, 18, col_white);
        char author_line[128];
        std::snprintf(author_line, sizeof(author_line),
                      "v%s  •  por %s  •  Galeria Wi-Fi Instantânea",
                      APP_VERSION, APP_AUTHOR);
        draw_text(ren, font_small, author_line, 290, 34, col_muted);

        // Cartão esquerdo: QR Code
        SDL_SetRenderDrawColor(ren, 21, 25, 34, 255);
        SDL_Rect qr_panel{64, 126, 460, 496};
        SDL_RenderFillRect(ren, &qr_panel);

        if (qr_ok) {
            draw_qr_code(ren, qr_data, 64 + 230, 126 + 220, 370);
            draw_text(ren, font_small, "Escaneie com a câmera do celular", 122, 566, col_muted);
        } else {
            draw_text(ren, font_body, "Conecte o Switch ao Wi-Fi", 120, 345, col_red);
            draw_text(ren, font_small, "e reabra o aplicativo.", 175, 385, col_muted);
        }

        // Cartão direito: Status, Estatísticas e Auto-Update
        SDL_SetRenderDrawColor(ren, 21, 25, 34, 255);
        SDL_Rect info_panel{564, 126, 652, 496};
        SDL_RenderFillRect(ren, &info_panel);

        bool online = has_wifi && app.server_ready.load(std::memory_order_relaxed);
        draw_text(ren, font_small, "STATUS DO SERVIDOR", 604, 152, col_muted);
        draw_text(ren, font_large,
                  online ? "● ONLINE E PRONTO" : (has_wifi ? "● INICIANDO..." : "● SEM REDE"),
                  604, 178, online ? col_green : col_red);

        draw_text(ren, font_small, "ENDEREÇO DE ACESSO (NA MESMA REDE WI-FI)", 604, 232, col_muted);
        draw_text(ren, font_large, url_str.c_str(), 604, 258, col_cyan);

        mutexLock(&app.media_mutex);
        size_t total_all    = app.media.size();
        size_t total_photos = app.total_photos;
        size_t total_videos = app.total_videos;
        std::vector<std::string> roots_cp = app.album_roots;
        mutexUnlock(&app.media_mutex);

        char stats_line1[128];
        char stats_line2[128];
        char stats_line3[160];
        std::snprintf(stats_line1, sizeof(stats_line1),
                      "Total indexado: %zu arquivos", total_all);
        std::snprintf(stats_line2, sizeof(stats_line2),
                      "Fotos: %zu   |   Vídeos: %zu", total_photos, total_videos);
        std::snprintf(stats_line3, sizeof(stats_line3),
                      "Requisições atendidas: %llu",
                      (unsigned long long) app.requests_served.load(std::memory_order_relaxed));

        draw_text(ren, font_small, "ÁLBUM INDEXADO", 604, 316, col_muted);
        draw_text(ren, font_body,  stats_line1, 604, 342, col_white);
        draw_text(ren, font_body,  stats_line2, 604, 374, col_white);
        draw_text(ren, font_small, stats_line3, 604, 412, col_muted);

        int root_y = 442;
        for (size_t i = 0; i < roots_cp.size() && i < 2; i++) {
            std::string label = "Pasta " + std::to_string(i + 1) + ": " + roots_cp[i];
            draw_text(ren, font_small, label.c_str(), 604, root_y, col_muted);
            root_y += 26;
        }

        // Caixa de Atualização GitHub
        UpdateState ust = (UpdateState) app.update_state.load(std::memory_order_relaxed);
        mutexLock(&app.update_mutex);
        std::string upd_msg = app.update_message;
        mutexUnlock(&app.update_mutex);

        SDL_SetRenderDrawColor(ren, 30, 36, 49, 255);
        SDL_Rect upd_box{600, 520, 580, 76};
        SDL_RenderFillRect(ren, &upd_box);

        SDL_Color upd_col = col_muted;
        if (ust == UpdateState::Available || ust == UpdateState::Downloading) upd_col = col_yellow;
        else if (ust == UpdateState::Updated || ust == UpdateState::UpToDate) upd_col = col_green;
        else if (ust == UpdateState::Error) upd_col = col_red;

        draw_text(ren, font_small, "ATUALIZAÇÃO AUTOMÁTICA (GITHUB RELEASES)", 618, 532, col_muted);
        draw_text(ren, font_small, upd_msg.c_str(), 618, 560, upd_col);

        // Rodapé com controles
        SDL_SetRenderDrawColor(ren, 21, 25, 34, 255);
        SDL_Rect bot_bar{0, SCREEN_H - 60, SCREEN_W, 60};
        SDL_RenderFillRect(ren, &bot_bar);

        draw_text(ren, font_small,
                  "[X] Reindexar Álbum      [Y] Verificar / Atualizar      [+] Sair",
                  48, SCREEN_H - 40, col_white);

        SDL_RenderPresent(ren);
    }

    app.running.store(false);
    if (http_started) {
        threadWaitForExit(&http_thread);
        threadClose(&http_thread);
    }
    if (upd_thread_active) {
        threadWaitForExit(&upd_thread);
        threadClose(&upd_thread);
    }

    if (font_title) TTF_CloseFont(font_title);
    if (font_large) TTF_CloseFont(font_large);
    if (font_body)  TTF_CloseFont(font_body);
    if (font_small) TTF_CloseFont(font_small);
    TTF_Quit();

    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();

    appletSetAutoSleepDisabled(false);
    curl_global_cleanup();
    plExit();
    nifmExit();
    socketExit();

    return 0;
}
