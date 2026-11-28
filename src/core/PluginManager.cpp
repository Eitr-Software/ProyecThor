#include "PluginManager.h"
#include "AppPaths.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

#ifdef _WIN32
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#else
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace ProyecThor::Core {

namespace {

std::string PathToUtf8(const fs::path& p) {
#ifdef _WIN32
    return ProyecThor::WinWideToUtf8(p.wstring().c_str());
#else
    return p.string();
#endif
}

fs::path Utf8ToPath(const std::string& s) {
#ifdef _WIN32
    return ProyecThor::WinUtf8ToPath(s);
#else
    return fs::path(s);
#endif
}

std::string ToLowerAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

std::string GetExecutableDir() {
#ifdef _WIN32
    wchar_t buf[MAX_PATH] = {};
    DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        fs::path p(buf);
        return PathToUtf8(p.parent_path());
    }
#elif defined(__APPLE__)
    char buf[4096] = {};
    uint32_t size = sizeof(buf);
    if (_NSGetExecutablePath(buf, &size) == 0) {
        std::error_code ec;
        fs::path p = fs::weakly_canonical(fs::path(buf), ec);
        return PathToUtf8(p.parent_path());
    }
#else
    std::error_code ec;
    fs::path exe = fs::read_symlink("/proc/self/exe", ec);
    if (!ec && !exe.empty()) {
        return PathToUtf8(exe.parent_path());
    }
#endif
    return "";
}

std::string TrimWhitespace(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) ++start;
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) --end;
    return s.substr(start, end - start);
}

std::string HumanizeId(const std::string& raw) {
    std::string out;
    bool capNext = true;
    for (char c : raw) {
        if (c == '_' || c == '-') {
            out.push_back(' ');
            capNext = true;
        } else if (capNext) {
            out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
            capNext = false;
        } else {
            out.push_back(c);
        }
    }
    return out;
}

bool IsSupportedScriptExt(const std::string& extLower) {
    return extLower == ".py" || extLower == ".js" || extLower == ".mjs" ||
           extLower == ".sh" || extLower == ".bat" || extLower == ".cmd" ||
           extLower == ".ps1";
}

#ifdef _WIN32
std::string QuoteWinArg(const std::string& arg) {
    if (arg.empty()) return "\"\"";
    bool needsQuotes = arg.find_first_of(" \t\n\v\"") != std::string::npos;
    if (!needsQuotes) return arg;
    std::string out = "\"";
    size_t backslashes = 0;
    for (char c : arg) {
        if (c == '\\') {
            ++backslashes;
        } else if (c == '"') {
            out.append(backslashes * 2 + 1, '\\');
            out.push_back('"');
            backslashes = 0;
        } else {
            out.append(backslashes, '\\');
            backslashes = 0;
            out.push_back(c);
        }
    }
    out.append(backslashes * 2, '\\');
    out.push_back('"');
    return out;
}

std::wstring WinUtf8ToWideLocal(const std::string& u8) {
    if (u8.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, u8.data(), static_cast<int>(u8.size()), nullptr, 0);
    if (len <= 0) return {};
    std::wstring w(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, u8.data(), static_cast<int>(u8.size()), w.data(), len);
    return w;
}
#endif

std::vector<std::string> BuildCommandVector(
    const PluginInfo& plugin,
    const PluginAction& action,
    const std::unordered_map<std::string, std::string>& argValues,
    std::string& outWorkingDir
) {
    fs::path epPath = Utf8ToPath(plugin.entrypoint);
    if (!epPath.is_absolute()) {
        epPath = Utf8ToPath(plugin.pluginDir) / epPath;
    }
    std::error_code absEc;
    fs::path epAbs = fs::absolute(epPath, absEc);
    if (!absEc) epPath = epAbs;
    fs::path wdAbs = fs::absolute(Utf8ToPath(plugin.pluginDir), absEc);
    outWorkingDir = absEc ? plugin.pluginDir : PathToUtf8(wdAbs);
    std::string epStr = PathToUtf8(epPath);
    std::string ext   = ToLowerAscii(PathToUtf8(epPath.extension()));

    std::vector<std::string> argv;
    if (!plugin.runtime.empty()) {
        argv.push_back(plugin.runtime);
        argv.push_back(epStr);
    } else if (ext == ".py") {
#ifdef _WIN32
        argv.push_back("python");
#else
        argv.push_back("python3");
#endif
        argv.push_back(epStr);
    } else if (ext == ".js" || ext == ".mjs") {
        argv.push_back("node");
        argv.push_back(epStr);
    } else if (ext == ".sh") {
        argv.push_back("bash");
        argv.push_back(epStr);
    } else if (ext == ".bat" || ext == ".cmd") {
#ifdef _WIN32
        argv.push_back("cmd.exe");
        argv.push_back("/d");
        argv.push_back("/c");
        argv.push_back(epStr);
#else
        argv.push_back(epStr);
#endif
    } else if (ext == ".ps1") {
#ifdef _WIN32
        argv.push_back("powershell.exe");
#else
        argv.push_back("pwsh");
#endif
        argv.push_back("-ExecutionPolicy");
        argv.push_back("Bypass");
        argv.push_back("-File");
        argv.push_back(epStr);
    } else {
        argv.push_back(epStr);
    }

    if (plugin.isStandaloneScript) {
        auto it = argValues.find("args");
        if (it != argValues.end() && !TrimWhitespace(it->second).empty()) {
            std::istringstream iss(it->second);
            std::string tok;
            while (iss >> tok) argv.push_back(tok);
        }
    } else {
        std::string cliAct = action.cliAction.empty() ? action.id : action.cliAction;
        if (!cliAct.empty()) {
            argv.push_back("--action");
            argv.push_back(cliAct);
        }
        for (const auto& spec : action.args) {
            std::string val = spec.defaultValue;
            auto it = argValues.find(spec.name);
            if (it != argValues.end()) val = it->second;
            argv.push_back("--" + spec.name);
            argv.push_back(val);
        }
    }
    return argv;
}

void ParseJsonHostProtocol(PluginExecResult& res) {
    std::string trimmed = TrimWhitespace(res.rawOutput);
    if (trimmed.empty()) return;

    // Allow scripts to emit log lines before a final JSON block, or pure JSON.
    nlohmann::json j;
    bool parsed = false;
    try {
        j = nlohmann::json::parse(trimmed);
        parsed = j.is_object();
    } catch (...) {
        size_t bracePos = trimmed.rfind('{');
        if (bracePos != std::string::npos) {
            try {
                j = nlohmann::json::parse(trimmed.substr(bracePos));
                parsed = j.is_object();
            } catch (...) {}
        }
    }

    if (!parsed) return;

    if (j.contains("success") && j["success"].is_boolean()) {
        res.success = j["success"].get<bool>();
    }
    if (j.contains("error") && j["error"].is_string()) {
        res.errorMessage = j["error"].get<std::string>();
    }

    // Human-readable output summary
    std::ostringstream disp;
    if (j.contains("message") && j["message"].is_string()) {
        disp << j["message"].get<std::string>() << "\n";
    }
    if (j.contains("output") && j["output"].is_string()) {
        disp << j["output"].get<std::string>() << "\n";
    }
    if (j.contains("version") && j["version"].is_string()) {
        disp << "Versión: " << j["version"].get<std::string>() << "\n";
    }
    if (j.contains("path") && j["path"].is_string()) {
        disp << "Ruta: " << j["path"].get<std::string>() << "\n";
    }
    if (!res.errorMessage.empty()) {
        disp << "Error: " << res.errorMessage << "\n";
    }

    // Host actions
    if (j.contains("project_text") && j["project_text"].is_string()) {
        std::string txt = j["project_text"].get<std::string>();
        if (!txt.empty()) {
            res.hasProjectText = true;
            res.projectText    = txt;
            res.projectRef     = j.value("project_ref", std::string(""));
            disp << "→ Proyectando texto en vivo.\n";
        }
    }
    if (j.contains("send_alert") && j["send_alert"].is_string()) {
        std::string alert = j["send_alert"].get<std::string>();
        if (!alert.empty()) {
            res.hasSendAlert = true;
            res.alertText    = alert;
            disp << "→ Alerta enviada a pantalla público.\n";
        }
    }
    if (j.contains("play_url") && j["play_url"].is_string()) {
        std::string u = j["play_url"].get<std::string>();
        if (!u.empty()) {
            res.hasPlayUrl = true;
            res.playUrl    = u;
            disp << "→ Stream listo para reproducir: " << u << "\n";
        }
    } else if (res.success && j.contains("url") && j["url"].is_string()) {
        std::string u = j["url"].get<std::string>();
        if (u.rfind("http://", 0) == 0 || u.rfind("https://", 0) == 0) {
            res.hasPlayUrl = true;
            res.playUrl    = u;
            disp << "→ Stream resuelto: " << u << "\n";
        }
    }
    if (j.contains("save_song") && j["save_song"].is_object()) {
        const auto& sObj = j["save_song"];
        std::string lyrics = sObj.value("lyrics", std::string(""));
        if (!lyrics.empty()) {
            res.hasSaveSong = true;
            res.songTitle   = sObj.value("title", std::string("Canción de Plugin"));
            res.songLyrics  = lyrics;
            disp << "→ Canción guardada en biblioteca: " << res.songTitle << "\n";
        }
    } else if (res.success && j.contains("lyrics") && j["lyrics"].is_string()) {
        std::string lyrics = j["lyrics"].get<std::string>();
        if (!lyrics.empty()) {
            res.hasSaveSong = true;
            res.songTitle   = j.value("title", std::string("Canción importada"));
            res.songLyrics  = lyrics;
            disp << "→ Letra extraída y guardada: " << res.songTitle << "\n";
        }
    }
    if (j.contains("clear_all") && j["clear_all"].is_boolean() && j["clear_all"].get<bool>()) {
        res.clearAll = true;
        disp << "→ Limpiando salida en vivo.\n";
    }

    std::string summary = TrimWhitespace(disp.str());
    if (!summary.empty()) {
        res.displayOutput = summary + "\n\n" + trimmed;
    } else {
        res.displayOutput = j.dump(2);
    }
}

} // namespace

bool PluginManager::ParseHexColor(const std::string& hex, uint8_t& r, uint8_t& g, uint8_t& b) {
    std::string s = TrimWhitespace(hex);
    if (!s.empty() && s[0] == '#') s.erase(s.begin());
    if (s.size() != 6) return false;
    try {
        r = static_cast<uint8_t>(std::stoul(s.substr(0, 2), nullptr, 16));
        g = static_cast<uint8_t>(std::stoul(s.substr(2, 2), nullptr, 16));
        b = static_cast<uint8_t>(std::stoul(s.substr(4, 2), nullptr, 16));
        return true;
    } catch (...) {
        return false;
    }
}

std::string PluginManager::GetUserPluginsDir() const {
    return ProyecThor::PluginsPath();
}

std::vector<std::string> PluginManager::GetSearchPaths() const {
    std::vector<std::string> dirs;
    std::set<std::string> seenCanon;

    auto addCandidate = [&](const std::string& raw) {
        if (raw.empty()) return;
        std::error_code ec;
        fs::path p = Utf8ToPath(raw);
        fs::path absP = fs::absolute(p, ec);
        if (!ec) p = absP;
        fs::path norm = fs::weakly_canonical(p, ec);
        std::string key = ec ? PathToUtf8(p) : PathToUtf8(norm);
        if (seenCanon.insert(key).second) {
            dirs.push_back(key);
        }
    };

    // 1. User writable directory (survives app updates — main folder for installing plugins)
    addCandidate(ProyecThor::PluginsPath());

    // 2. Executable-adjacent plugins/ folder (bundled/portable installs)
    std::string exeDir = GetExecutableDir();
    if (!exeDir.empty()) {
        addCandidate(PathToUtf8(Utf8ToPath(exeDir) / "plugins"));
        addCandidate(PathToUtf8(Utf8ToPath(exeDir).parent_path() / "plugins"));
    }

    // 3. Current working directory plugins/ (development / repo root)
    addCandidate("plugins");
    return dirs;
}

bool PluginManager::LoadManifestPlugin(const std::string& dirPath, const std::string& sourceTag, PluginInfo& out) const {
    fs::path dir = Utf8ToPath(dirPath);
    fs::path manifestPath = dir / "plugin.json";
    std::error_code ec;
    if (!fs::is_regular_file(manifestPath, ec)) return false;

    std::ifstream f(manifestPath);
    if (!f.is_open()) return false;

    nlohmann::json j;
    try {
        f >> j;
    } catch (...) {
        return false;
    }
    if (!j.is_object()) return false;

    std::string folderName = PathToUtf8(dir.filename());
    out = PluginInfo{};
    out.id                   = j.value("id", folderName);
    out.name                 = j.value("name", HumanizeId(out.id));
    out.version              = j.value("version", std::string("1.0.0"));
    out.author               = j.value("author", std::string("Comunidad ProyecThor"));
    out.description          = j.value("description", std::string(""));
    out.icon                 = ToLowerAscii(j.value("icon", std::string("puzzle")));
    out.accentHex            = j.value("accent", std::string("#06b6d4"));
    out.defaultShowInToolbar = j.value("show_in_toolbar", false);
    out.runtime              = j.value("runtime", std::string(""));
    out.entrypoint           = j.value("entrypoint", std::string(""));
    out.pluginDir            = PathToUtf8(dir);
    out.sourceTag            = sourceTag;
    out.isStandaloneScript   = false;

    if (!ParseHexColor(out.accentHex, out.accentR, out.accentG, out.accentB)) {
        out.accentHex = "#06b6d4";
        out.accentR = 6; out.accentG = 182; out.accentB = 212;
    }

    if (j.contains("actions") && j["actions"].is_array()) {
        for (const auto& ja : j["actions"]) {
            if (!ja.is_object()) continue;
            PluginAction act;
            act.id          = ja.value("id", std::string("run"));
            act.cliAction   = ja.value("cli_action", act.id);
            act.name        = ja.value("name", HumanizeId(act.id));
            act.description = ja.value("description", std::string(""));

            if (ja.contains("args") && ja["args"].is_array()) {
                for (const auto& argItem : ja["args"]) {
                    PluginArgSpec spec;
                    if (argItem.is_string()) {
                        spec.name        = argItem.get<std::string>();
                        spec.label       = HumanizeId(spec.name);
                        spec.placeholder = (ToLowerAscii(spec.name) == "url")
                            ? "https://..."
                            : ("Ingresa " + spec.label + "...");
                    } else if (argItem.is_object()) {
                        spec.name         = argItem.value("name", std::string("arg"));
                        spec.label        = argItem.value("label", HumanizeId(spec.name));
                        spec.placeholder  = argItem.value("placeholder", "Ingresa " + spec.label + "...");
                        spec.defaultValue = argItem.value("default", std::string(""));
                    }
                    if (!spec.name.empty()) {
                        act.args.push_back(std::move(spec));
                    }
                }
            }
            out.actions.push_back(std::move(act));
        }
    }

    // If manifest didn't define any actions, provide a default "Ejecutar" action
    if (out.actions.empty() && !out.entrypoint.empty()) {
        PluginAction defAct;
        defAct.id          = "run";
        defAct.cliAction   = "run";
        defAct.name        = "Ejecutar";
        defAct.description = "Ejecuta el punto de entrada del plugin";
        out.actions.push_back(std::move(defAct));
    }

    return !out.id.empty() && !out.entrypoint.empty();
}

bool PluginManager::LoadStandaloneScript(const std::string& filePath, const std::string& sourceTag, PluginInfo& out) const {
    fs::path p = Utf8ToPath(filePath);
    std::string ext = ToLowerAscii(PathToUtf8(p.extension()));
    if (!IsSupportedScriptExt(ext)) return false;

    std::string stem = PathToUtf8(p.stem());
    if (stem.empty() || stem[0] == '.') return false;

    out = PluginInfo{};
    out.id                   = "script_" + ToLowerAscii(stem);
    out.name                 = HumanizeId(stem);
    out.version              = "Script";
    out.author               = "Script local";
    out.description          = "Script detectado automáticamente (" + PathToUtf8(p.filename()) + "). Coloca un plugin.json en una subcarpeta para personalizar acciones e icono.";
    out.icon                 = "terminal";
    out.accentHex            = "#14b8a6";
    out.accentR              = 20;
    out.accentG              = 184;
    out.accentB              = 166;
    out.defaultShowInToolbar = false;
    out.entrypoint           = PathToUtf8(p.filename());
    out.pluginDir            = PathToUtf8(p.parent_path());
    out.sourceTag            = sourceTag;
    out.isStandaloneScript   = true;

    PluginAction act;
    act.id          = "run";
    act.cliAction   = "run";
    act.name        = "Ejecutar Script";
    act.description = "Ejecuta " + PathToUtf8(p.filename()) + " (puedes pasar argumentos opcionales)";
    PluginArgSpec argSpec;
    argSpec.name        = "args";
    argSpec.label       = "Argumentos (opcional)";
    argSpec.placeholder = "ej. --opcion valor";
    act.args.push_back(std::move(argSpec));
    out.actions.push_back(std::move(act));
    return true;
}

void PluginManager::ScanPlugins() {
    m_Plugins.clear();
    std::set<std::string> seenIds;

    auto searchDirs = GetSearchPaths();
    for (size_t di = 0; di < searchDirs.size(); ++di) {
        const std::string& dirStr = searchDirs[di];
        fs::path dir = Utf8ToPath(dirStr);
        std::error_code ec;
        if (!fs::is_directory(dir, ec)) continue;

        const std::string sourceTag = (di == 0) ? "Usuario" : "Incluido";

        std::vector<fs::directory_entry> entries;
        for (const auto& entry : fs::directory_iterator(dir, ec)) {
            if (!ec) entries.push_back(entry);
        }
        std::sort(entries.begin(), entries.end(), [](const auto& a, const auto& b) {
            return a.path().filename() < b.path().filename();
        });

        for (const auto& entry : entries) {
            std::error_code e2;
            PluginInfo info;
            bool loaded = false;
            if (entry.is_directory(e2)) {
                loaded = LoadManifestPlugin(PathToUtf8(entry.path()), sourceTag, info);
            } else if (entry.is_regular_file(e2)) {
                loaded = LoadStandaloneScript(PathToUtf8(entry.path()), "Script", info);
            }
            if (loaded && seenIds.insert(info.id).second) {
                m_Plugins.push_back(std::move(info));
            }
        }
    }
}

const PluginInfo* PluginManager::FindById(const std::string& id) const {
    for (const auto& p : m_Plugins) {
        if (p.id == id) return &p;
    }
    return nullptr;
}

PluginExecResult PluginManager::ExecuteAction(
    const PluginInfo& plugin,
    const PluginAction& action,
    const std::unordered_map<std::string, std::string>& argValues,
    const std::string& appVersion,
    int timeoutSec
) {
    PluginExecResult res;

    fs::path epPath = Utf8ToPath(plugin.entrypoint);
    if (!epPath.is_absolute()) {
        epPath = Utf8ToPath(plugin.pluginDir) / epPath;
    }
    std::error_code ec;
    if (!fs::exists(epPath, ec)) {
        res.success       = false;
        res.errorMessage  = "No se encontró el ejecutable del plugin: " + PathToUtf8(epPath);
        res.displayOutput = res.errorMessage;
        return res;
    }

    std::string workDir;
    std::vector<std::string> argv = BuildCommandVector(plugin, action, argValues, workDir);
    if (argv.empty()) {
        res.errorMessage  = "Comando vacío para el plugin.";
        res.displayOutput = res.errorMessage;
        return res;
    }

    // Prepare JSON representation of args for plugins that prefer reading PROYECTHOR_ARGS_JSON
    nlohmann::json argsJson = nlohmann::json::object();
    for (const auto& kv : argValues) {
        argsJson[kv.first] = kv.second;
    }
    std::string argsJsonStr = argsJson.dump();
    std::string cliAct      = action.cliAction.empty() ? action.id : action.cliAction;

#ifdef _WIN32
    // Set environment variables inherited by child (restored/overwritten per call)
    SetEnvironmentVariableW(L"PROYECTHOR_DATA_DIR",    WinUtf8ToWideLocal(ProyecThor::GetAppDataRoot()).c_str());
    SetEnvironmentVariableW(L"PROYECTHOR_ASSETS_DIR",  WinUtf8ToWideLocal(ProyecThor::GetAssetsPath()).c_str());
    SetEnvironmentVariableW(L"PROYECTHOR_SONGS_DIR",   WinUtf8ToWideLocal(ProyecThor::SongsPath()).c_str());
    SetEnvironmentVariableW(L"PROYECTHOR_PLUGINS_DIR", WinUtf8ToWideLocal(ProyecThor::PluginsPath()).c_str());
    SetEnvironmentVariableW(L"PROYECTHOR_PLUGIN_DIR",  WinUtf8ToWideLocal(plugin.pluginDir).c_str());
    SetEnvironmentVariableW(L"PROYECTHOR_VERSION",     WinUtf8ToWideLocal(appVersion).c_str());
    SetEnvironmentVariableW(L"PROYECTHOR_ACTION",      WinUtf8ToWideLocal(cliAct).c_str());
    SetEnvironmentVariableW(L"PROYECTHOR_ARGS_JSON",   WinUtf8ToWideLocal(argsJsonStr).c_str());
    SetEnvironmentVariableW(L"PYTHONIOENCODING",       L"utf-8");

    std::string cmdLine;
    for (size_t i = 0; i < argv.size(); ++i) {
        if (i > 0) cmdLine.push_back(' ');
        cmdLine += QuoteWinArg(argv[i]);
    }

    SECURITY_ATTRIBUTES sa = { sizeof(sa), nullptr, TRUE };
    HANDLE readPipe = nullptr, writePipe = nullptr;
    if (!CreatePipe(&readPipe, &writePipe, &sa, 0)) {
        res.errorMessage  = "No se pudo crear tubería de proceso en Windows.";
        res.displayOutput = res.errorMessage;
        return res;
    }
    SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si = {};
    si.cb          = sizeof(si);
    si.dwFlags     = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput  = writePipe;
    si.hStdError   = writePipe;
    si.hStdInput   = GetStdHandle(STD_INPUT_HANDLE);

    PROCESS_INFORMATION pi = {};
    std::wstring wCmd  = WinUtf8ToWideLocal(cmdLine);
    std::wstring wCwd  = WinUtf8ToWideLocal(workDir);
    BOOL ok = CreateProcessW(
        nullptr,
        wCmd.data(),
        nullptr,
        nullptr,
        TRUE,
        CREATE_NO_WINDOW,
        nullptr,
        wCwd.empty() ? nullptr : wCwd.c_str(),
        &si,
        &pi
    );
    CloseHandle(writePipe);
    if (!ok) {
        CloseHandle(readPipe);
        res.errorMessage  = "No se pudo iniciar el proceso: " + cmdLine;
        res.displayOutput = res.errorMessage;
        return res;
    }

    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeoutSec);
    bool timedOut = false;
    char buf[1024];
    for (;;) {
        DWORD avail = 0;
        if (PeekNamedPipe(readPipe, nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
            DWORD nRead = 0;
            if (ReadFile(readPipe, buf, sizeof(buf), &nRead, nullptr) && nRead > 0) {
                res.rawOutput.append(buf, nRead);
            }
            continue;
        }
        DWORD waitRes = WaitForSingleObject(pi.hProcess, 40);
        if (waitRes == WAIT_OBJECT_0) {
            // Drain remaining bytes
            DWORD nRead = 0;
            while (PeekNamedPipe(readPipe, nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
                if (ReadFile(readPipe, buf, sizeof(buf), &nRead, nullptr) && nRead > 0) {
                    res.rawOutput.append(buf, nRead);
                } else break;
            }
            break;
        }
        if (std::chrono::steady_clock::now() > deadline) {
            timedOut = true;
            TerminateProcess(pi.hProcess, 124);
            break;
        }
    }
    DWORD exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    CloseHandle(readPipe);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    res.exitCode = static_cast<int>(exitCode);
    if (timedOut) {
        res.success       = false;
        res.errorMessage  = "Tiempo de espera agotado (" + std::to_string(timeoutSec) + "s).";
        res.displayOutput = res.errorMessage + "\n" + res.rawOutput;
        return res;
    }
#else
    int pipeFd[2] = { -1, -1 };
    if (pipe(pipeFd) != 0) {
        res.errorMessage  = "No se pudo crear pipe() para ejecutar el plugin.";
        res.displayOutput = res.errorMessage;
        return res;
    }

    pid_t pid = fork();
    if (pid < 0) {
        close(pipeFd[0]);
        close(pipeFd[1]);
        res.errorMessage  = "Error en fork() al lanzar el plugin.";
        res.displayOutput = res.errorMessage;
        return res;
    }

    if (pid == 0) {
        // Child process
        close(pipeFd[0]);
        dup2(pipeFd[1], STDOUT_FILENO);
        dup2(pipeFd[1], STDERR_FILENO);
        close(pipeFd[1]);

        if (!workDir.empty()) {
            int rc = chdir(workDir.c_str());
            (void)rc;
        }

        setenv("PROYECTHOR_DATA_DIR",    ProyecThor::GetAppDataRoot().c_str(), 1);
        setenv("PROYECTHOR_ASSETS_DIR",  ProyecThor::GetAssetsPath().c_str(), 1);
        setenv("PROYECTHOR_SONGS_DIR",   ProyecThor::SongsPath().c_str(), 1);
        setenv("PROYECTHOR_PLUGINS_DIR", ProyecThor::PluginsPath().c_str(), 1);
        setenv("PROYECTHOR_PLUGIN_DIR",  plugin.pluginDir.c_str(), 1);
        setenv("PROYECTHOR_VERSION",     appVersion.c_str(), 1);
        setenv("PROYECTHOR_ACTION",      cliAct.c_str(), 1);
        setenv("PROYECTHOR_ARGS_JSON",   argsJsonStr.c_str(), 1);
        setenv("PYTHONIOENCODING",       "utf-8", 1);

        std::vector<char*> cArgs;
        cArgs.reserve(argv.size() + 1);
        for (auto& a : argv) cArgs.push_back(a.data());
        cArgs.push_back(nullptr);

        execvp(cArgs[0], cArgs.data());
        std::fprintf(stderr, "No se pudo ejecutar '%s'. Verifica que el intérprete o binario esté instalado.\n", cArgs[0]);
        _exit(127);
    }

    // Parent process: non-blocking read with poll + timeout
    close(pipeFd[1]);
    int flags = fcntl(pipeFd[0], F_GETFL, 0);
    if (flags >= 0) fcntl(pipeFd[0], F_SETFL, flags | O_NONBLOCK);

    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeoutSec);
    bool timedOut = false;
    bool eof      = false;
    char buf[1024];

    while (!eof) {
        auto now = std::chrono::steady_clock::now();
        if (now > deadline) {
            timedOut = true;
            kill(pid, SIGKILL);
            break;
        }
        int remainMs = static_cast<int>(
            std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count()
        );
        struct pollfd pfd;
        pfd.fd     = pipeFd[0];
        pfd.events = POLLIN | POLLHUP;
        int pr = poll(&pfd, 1, std::min(remainMs, 100));
        if (pr > 0) {
            ssize_t n = read(pipeFd[0], buf, sizeof(buf));
            if (n > 0) {
                res.rawOutput.append(buf, static_cast<size_t>(n));
            } else if (n == 0) {
                eof = true;
            }
        }
    }
    close(pipeFd[0]);

    int status = 0;
    waitpid(pid, &status, 0);
    if (WIFEXITED(status)) {
        res.exitCode = WEXITSTATUS(status);
    } else {
        res.exitCode = -1;
    }

    if (timedOut) {
        res.success       = false;
        res.errorMessage  = "Tiempo de espera agotado (" + std::to_string(timeoutSec) + "s).";
        res.displayOutput = res.errorMessage + "\n" + res.rawOutput;
        return res;
    }
#endif

    res.success       = (res.exitCode == 0);
    res.displayOutput = TrimWhitespace(res.rawOutput);
    ParseJsonHostProtocol(res);

    if (res.displayOutput.empty()) {
        res.displayOutput = res.success
            ? "Acción completada correctamente (sin salida de texto)."
            : ("El plugin terminó con código de error " + std::to_string(res.exitCode) + ".");
    }
    return res;
}

} // namespace ProyecThor::Core
